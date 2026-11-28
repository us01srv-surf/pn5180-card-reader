/*
 * The web server of the reader: the interface in the browser, the commands that
 * the browser sends and the channel that pushes the captured cards to it.
 */
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

#include "cJSON.h"
#include "download.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/task.h"
#include "network.h"
#include "network_ap.h"
#include "readerdata.h"
#include "storage.h"

static const char *TAG = "network_http";

extern const char index_html_start[] asm("_binary_index_html_start");
extern const char index_html_end[] asm("_binary_index_html_end");

static httpd_handle_t s_server = NULL;
static settings_t    *s_settings = NULL;

static int    s_clients[NETWORK_CLIENTS_MAX];
static uint8_t s_client_count = 0;

static volatile bool s_read_requested = false;

#define NETWORK_RECORDS_BUFFER (48u * 1024u)

static char s_records_buffer[NETWORK_RECORDS_BUFFER];

static esp_err_t send_json(httpd_req_t *request, const char *json)
{
    httpd_resp_set_type(request, "application/json");
    httpd_resp_set_hdr(request, "Access-Control-Allow-Origin", "*");

    return httpd_resp_sendstr(request, json);
}

static char *read_body(httpd_req_t *request, size_t *length)
{
    *length = 0;

    if (request->content_len <= 0 || request->content_len > 8192) {
        return NULL;
    }

    char *body = malloc(request->content_len + 1u);

    if (body == NULL) {
        return NULL;
    }

    size_t received = 0;

    while (received < request->content_len) {
        const int result = httpd_req_recv(request, &body[received], request->content_len - received);

        if (result <= 0) {
            free(body);
            return NULL;
        }

        received += (size_t)result;
    }

    body[received] = '\0';
    *length        = received;

    return body;
}

static esp_err_t handle_index(httpd_req_t *request)
{
    httpd_resp_set_type(request, "text/html; charset=utf-8");
    httpd_resp_set_hdr(request, "Access-Control-Allow-Origin", "*");

    return httpd_resp_send(request, (const char *)index_html_start, index_html_end - index_html_start);
}

static esp_err_t handle_status(httpd_req_t *request)
{
    network_status_t status;

    network_get_status(&status);

    cJSON *root = cJSON_CreateObject();

    cJSON_AddStringToObject(root, "ssid", status.ap_ssid);
    cJSON_AddStringToObject(root, "ip", status.ip_address);
    cJSON_AddNumberToObject(root, "clients", status.clients);
    cJSON_AddBoolToObject(root, "capture", status.capture_enabled);
    cJSON_AddNumberToObject(root, "interval", status.capture_interval_ms);
    cJSON_AddBoolToObject(root, "storage", status.storage_mounted);
    cJSON_AddNumberToObject(root, "records", (double)status.records);
    cJSON_AddNumberToObject(root, "uptime", status.uptime_s);
    cJSON_AddNumberToObject(root, "heap", (double)esp_get_free_heap_size());
    cJSON_AddBoolToObject(root, "ap", status.ip_address[0] != '\0');

    char *json = cJSON_PrintUnformatted(root);

    cJSON_Delete(root);

    if (json == NULL) {
        return send_json(request, "{\"error\":\"the state could not be read\"}");
    }

    const esp_err_t result = send_json(request, json);

    cJSON_free(json);

    return result;
}

static esp_err_t handle_settings_get(httpd_req_t *request)
{
    cJSON *root = cJSON_CreateObject();

    if (!settings_lock(1000)) {
        cJSON_Delete(root);
        return send_json(request, "{\"error\":\"the settings are busy\"}");
    }

    cJSON_AddStringToObject(root, "ssid", s_settings->ap_ssid);
    cJSON_AddStringToObject(root, "password", s_settings->ap_password);
    cJSON_AddBoolToObject(root, "capture", s_settings->capture_enabled);
    cJSON_AddNumberToObject(root, "interval", s_settings->capture_interval_ms);

    settings_unlock();

    char *json = cJSON_PrintUnformatted(root);

    cJSON_Delete(root);

    if (json == NULL) {
        return send_json(request, "{\"error\":\"the settings could not be read\"}");
    }

    const esp_err_t result = send_json(request, json);

    cJSON_free(json);

    return result;
}

static esp_err_t handle_settings_post(httpd_req_t *request)
{
    size_t length = 0;

    char *body = read_body(request, &length);

    if (body == NULL) {
        return send_json(request, "{\"error\":\"the request was not understood\"}");
    }

    cJSON *root = cJSON_Parse(body);

    free(body);

    if (root == NULL) {
        return send_json(request, "{\"error\":\"the request was not understood\"}");
    }

    settings_t settings = *s_settings;

    const cJSON *ssid = cJSON_GetObjectItem(root, "ssid");

    if (cJSON_IsString(ssid) && ssid->valuestring != NULL) {
        snprintf(settings.ap_ssid, sizeof(settings.ap_ssid), "%s", ssid->valuestring);
    }

    const cJSON *password = cJSON_GetObjectItem(root, "password");

    if (cJSON_IsString(password) && password->valuestring != NULL) {
        snprintf(settings.ap_password, sizeof(settings.ap_password), "%s", password->valuestring);
    }

    const cJSON *capture = cJSON_GetObjectItem(root, "capture");

    if (cJSON_IsBool(capture)) {
        settings.capture_enabled = cJSON_IsTrue(capture);
    }

    const cJSON *interval = cJSON_GetObjectItem(root, "interval");

    if (cJSON_IsNumber(interval)) {
        settings.capture_interval_ms = (uint32_t)interval->valuedouble;
    }

    cJSON_Delete(root);

    settings_check(&settings);

    const bool saved = settings_save(&settings);

    if (!saved) {
        return send_json(request, "{\"ok\":false,\"error\":\"the settings could not be written\"}");
    }

    if (!settings_lock(1000)) {
        return send_json(request, "{\"ok\":false,\"error\":\"the settings are busy\"}");
    }

    *s_settings = settings;

    settings_unlock();

    const bool applied = network_apply_access_point(s_settings);

    ESP_LOGI(TAG, "the access point is now '%s'", s_settings->ap_ssid);

    return send_json(request, applied ? "{\"ok\":true}" : "{\"ok\":true,\"warning\":\"the access point keeps the old name\"}");
}

static esp_err_t handle_records(httpd_req_t *request)
{
    const size_t length = storage_read_last(s_records_buffer, sizeof(s_records_buffer) - 2u, 500);

    s_records_buffer[length] = '\0';

    httpd_resp_set_type(request, "application/json");
    httpd_resp_set_hdr(request, "Access-Control-Allow-Origin", "*");

    if (length == 0) {
        return httpd_resp_sendstr(request, "{\"records\":[]}");
    }

    char *answer = malloc(length + 32u);

    if (answer == NULL) {
        return send_json(request, "{\"error\":\"the records do not fit into the memory\"}");
    }

    /* The records are lines of JSON, they become the entries of the list. */
    snprintf(answer, length + 32u, "{\"records\":[%.*s]}", (int)length, s_records_buffer);

    const esp_err_t result = httpd_resp_sendstr(request, answer);

    free(answer);

    return result;
}

static esp_err_t handle_records_clear(httpd_req_t *request)
{
    const bool cleared = storage_clear();

    return send_json(request, cleared ? "{\"ok\":true}" : "{\"ok\":false,\"error\":\"the records could not be removed\"}");
}

static esp_err_t handle_read(httpd_req_t *request)
{
    network_request_read();

    return send_json(request, "{\"ok\":true}");
}

static esp_err_t handle_reboot(httpd_req_t *request)
{
    send_json(request, "{\"ok\":true}");

    vTaskDelay(pdMS_TO_TICKS(100));

    esp_restart();

    return ESP_OK;
}

static esp_err_t handle_download(httpd_req_t *request)
{
    send_json(request, "{\"ok\":true}");

    vTaskDelay(pdMS_TO_TICKS(200));

    /* The chip starts the loader of the serial interface and waits there. */
    download_enter();

    return ESP_OK;
}

static esp_err_t handle_time(httpd_req_t *request)
{
    size_t length = 0;

    char *body = read_body(request, &length);

    if (body == NULL) {
        return send_json(request, "{\"error\":\"the request was not understood\"}");
    }

    cJSON *root = cJSON_Parse(body);

    free(body);

    if (root == NULL) {
        return send_json(request, "{\"error\":\"the request was not understood\"}");
    }

    const cJSON *epoch = cJSON_GetObjectItem(root, "epoch");

    const bool ok = cJSON_IsNumber(epoch);

    if (ok) {
        struct timeval time;

        time.tv_sec  = (time_t)epoch->valuedouble;
        time.tv_usec = 0;

        settimeofday(&time, NULL);
    }

    cJSON_Delete(root);

    return send_json(request, ok ? "{\"ok\":true}" : "{\"ok\":false}");
}

static void send_history(httpd_req_t *request)
{
    const size_t length = storage_read_last(s_records_buffer, sizeof(s_records_buffer) - 2u, 200);

    s_records_buffer[length] = '\0';

    char *answer = malloc(length + 64u);

    if (answer == NULL) {
        return;
    }

    snprintf(answer, length + 64u, "{\"type\":\"history\",\"records\":[%.*s]}", (int)length, s_records_buffer);

    httpd_ws_frame_t frame = {
        .type    = HTTPD_WS_TYPE_TEXT,
        .payload = (uint8_t *)answer,
        .len     = strlen(answer),
    };

    httpd_ws_send_frame(request, &frame);

    free(answer);
}

static esp_err_t handle_websocket(httpd_req_t *request)
{
    if (request->method == HTTP_GET) {
        const int fd = httpd_req_to_sockfd(request);

        if (s_client_count < NETWORK_CLIENTS_MAX) {
            s_clients[s_client_count++] = fd;
            ESP_LOGI(TAG, "a browser is connected, %u in total", s_client_count);
        }

        char hello[160];

        network_status_t status;

        network_get_status(&status);

        snprintf(hello, sizeof(hello), "{\"type\":\"hello\",\"ssid\":\"%s\",\"ip\":\"%s\"}", status.ap_ssid, status.ip_address);

        httpd_ws_frame_t frame = {
            .type    = HTTPD_WS_TYPE_TEXT,
            .payload = (uint8_t *)hello,
            .len     = strlen(hello),
        };

        httpd_ws_send_frame(request, &frame);

        send_history(request);

        return ESP_OK;
    }

    httpd_ws_frame_t packet;

    uint8_t buffer[1024];

    memset(&packet, 0, sizeof(packet));

    packet.type    = HTTPD_WS_TYPE_TEXT;
    packet.payload = buffer;
    packet.len     = sizeof(buffer);

    if (request->method != HTTP_POST) {
        return ESP_ERR_NOT_SUPPORTED;
    }

    const esp_err_t result = httpd_ws_recv_frame(request, &packet, 0);

    if (result != ESP_OK || packet.type != HTTPD_WS_TYPE_TEXT || packet.len == 0) {
        return result;
    }

    buffer[packet.len < sizeof(buffer) ? packet.len : sizeof(buffer) - 1u] = '\0';

    if (strstr((const char *)buffer, "ping") != NULL) {
        httpd_ws_frame_t answer = {
            .type    = HTTPD_WS_TYPE_TEXT,
            .payload = (uint8_t *)"{\"type\":\"pong\"}",
            .len     = strlen("{\"type\":\"pong\"}"),
        };

        httpd_ws_send_frame(request, &answer);
    }

    return ESP_OK;
}

bool network_http_start(settings_t *settings)
{
    s_settings = settings;

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();

    config.max_uri_handlers = 12;
    config.stack_size       = 8192;
    config.lru_purge_enable  = true;

    esp_err_t result = httpd_start(&s_server, &config);

    if (result != ESP_OK) {
        ESP_LOGE(TAG, "the web server could not be started (%s)", esp_err_to_name(result));
        return false;
    }

    static const httpd_uri_t handlers[] = {
        { .uri = "/", .method = HTTP_GET, .handler = handle_index },
        { .uri = "/index.html", .method = HTTP_GET, .handler = handle_index },
        { .uri = "/api/status", .method = HTTP_GET, .handler = handle_status },
        { .uri = "/api/settings", .method = HTTP_GET, .handler = handle_settings_get },
        { .uri = "/api/settings", .method = HTTP_POST, .handler = handle_settings_post },
        { .uri = "/api/records", .method = HTTP_GET, .handler = handle_records },
        { .uri = "/api/records/clear", .method = HTTP_POST, .handler = handle_records_clear },
        { .uri = "/api/read", .method = HTTP_POST, .handler = handle_read },
        { .uri = "/api/reboot", .method = HTTP_POST, .handler = handle_reboot },
        { .uri = "/api/download", .method = HTTP_POST, .handler = handle_download },
        { .uri = "/api/time", .method = HTTP_POST, .handler = handle_time },
        { .uri = "/ws", .method = HTTP_GET, .handler = handle_websocket },
    };

    for (size_t index = 0; index < sizeof(handlers) / sizeof(handlers[0]); index++) {
        result = httpd_register_uri_handler(s_server, &handlers[index]);

        if (result != ESP_OK) {
            ESP_LOGE(TAG, "the handler for %s could not be registered (%s)", handlers[index].uri, esp_err_to_name(result));
        }
    }

    ESP_LOGI(TAG, "the web server is running");

    return true;
}

void network_http_stop(void)
{
    if (s_server != NULL) {
        httpd_stop(s_server);
        s_server = NULL;
    }

    s_client_count = 0;
}

void network_broadcast(const char *payload)
{
    if (s_server == NULL || payload == NULL || s_client_count == 0) {
        return;
    }

    httpd_ws_frame_t frame = {
        .type    = HTTPD_WS_TYPE_TEXT,
        .payload = (uint8_t *)payload,
        .len     = strlen(payload),
    };

    for (uint8_t index = 0; index < s_client_count;) {
        if (httpd_ws_send_frame_async(s_server, s_clients[index], &frame) != ESP_OK) {
            s_clients[index] = s_clients[s_client_count - 1u];
            s_client_count--;
            continue;
        }

        index++;
    }
}

void network_request_read(void)
{
    s_read_requested = true;
}

bool network_take_read_request(void)
{
    if (!s_read_requested) {
        return false;
    }

    s_read_requested = false;

    return true;
}
