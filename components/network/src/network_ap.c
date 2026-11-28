/*
 * The access point of the reader.
 *
 * The name and the password of the access point can be changed while it runs,
 * the browser of the user is then asked for the new password.
 */
#include <stdio.h>
#include <string.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "network.h"
#include "network_ap.h"
#include "settings.h"

static const char *TAG = "network_ap";

static bool s_started = false;

bool network_ap_start(const settings_t *settings)
{
    if (s_started) {
        return true;
    }

    wifi_init_config_t init_config = WIFI_INIT_CONFIG_DEFAULT();

    esp_err_t result = esp_wifi_init(&init_config);

    if (result != ESP_OK) {
        ESP_LOGE(TAG, "the wifi could not be set up (%s)", esp_err_to_name(result));
        return false;
    }

    result = esp_wifi_set_mode(WIFI_MODE_AP);

    if (result != ESP_OK) {
        ESP_LOGE(TAG, "the access point could not be prepared (%s)", esp_err_to_name(result));
        return false;
    }

    esp_wifi_set_storage(WIFI_STORAGE_RAM);

    s_started = true;

    return network_ap_apply(settings);
}

bool network_ap_apply(const settings_t *settings)
{
    if (!s_started) {
        return false;
    }

    wifi_config_t config;

    memset(&config, 0, sizeof(config));

    config.ap.ssid_len = (uint16_t)strlen(settings->ap_ssid);

    memcpy(config.ap.ssid, settings->ap_ssid, config.ap.ssid_len);

    config.ap.channel       = 1;
    config.ap.max_connection = NETWORK_CLIENTS_MAX;
    config.ap.beacon_interval = 100;

    if (settings->ap_password[0] != '\0') {
        memcpy(config.ap.password, settings->ap_password, strlen(settings->ap_password));
        config.ap.authmode = WIFI_AUTH_WPA2_PSK;
    } else {
        config.ap.authmode = WIFI_AUTH_OPEN;
    }

    esp_err_t result = esp_wifi_set_config(WIFI_IF_AP, &config);

    if (result != ESP_OK) {
        ESP_LOGE(TAG, "the access point could not be configured (%s)", esp_err_to_name(result));
        return false;
    }

    result = esp_wifi_start();

    if (result != ESP_OK && result != ESP_ERR_WIFI_NOT_STARTED) {
        ESP_LOGE(TAG, "the access point could not be started (%s)", esp_err_to_name(result));
        return false;
    }

    ESP_LOGI(TAG, "the access point '%s' is running", settings->ap_ssid);

    return true;
}

bool network_ap_stop(void)
{
    if (!s_started) {
        return false;
    }

    esp_wifi_stop();
    esp_wifi_deinit();

    s_started = false;

    return true;
}

bool network_ap_address(char *out, size_t out_size)
{
    if (out == NULL || out_size == 0) {
        return false;
    }

    out[0] = '\0';

    esp_netif_t *netif = esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");

    if (netif == NULL) {
        return false;
    }

    esp_netif_ip_info_t info;

    if (esp_netif_get_ip_info(netif, &info) != ESP_OK) {
        return false;
    }

    snprintf(out, out_size, IPSTR, IP2STR(&info.ip));

    return true;
}

uint8_t network_ap_clients(void)
{
    if (!s_started) {
        return 0;
    }

    wifi_sta_list_t stations;

    memset(&stations, 0, sizeof(stations));

    if (esp_wifi_ap_get_sta_list(&stations) != ESP_OK) {
        return 0;
    }

    return (uint8_t)stations.num;
}
