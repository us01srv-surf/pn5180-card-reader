#include "settings.h"

#include <string.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "nvs.h"
#include "nvs_flash.h"

static const char *TAG = "settings";

#define SETTINGS_NAMESPACE "freenet"
#define SETTINGS_KEY_SSID     "ssid"
#define SETTINGS_KEY_PASSWORD "pass"
#define SETTINGS_KEY_CAPTURE  "capture"
#define SETTINGS_KEY_INTERVAL "interval"

static SemaphoreHandle_t s_lock = NULL;

bool settings_init(void)
{
    if (s_lock != NULL) {
        return true;
    }

    s_lock = xSemaphoreCreateRecursiveMutex();

    return s_lock != NULL;
}

bool settings_lock(uint32_t timeout_ms)
{
    if (s_lock == NULL && !settings_init()) {
        return false;
    }

    return xSemaphoreTake(s_lock, pdMS_TO_TICKS(timeout_ms)) == pdTRUE;
}

void settings_unlock(void)
{
    if (s_lock != NULL) {
        xSemaphoreGive(s_lock);
    }
}

void settings_defaults(settings_t *settings)
{
    memset(settings, 0, sizeof(*settings));

    snprintf(settings->ap_ssid, sizeof(settings->ap_ssid), "%s", SETTINGS_DEFAULT_SSID);
    snprintf(settings->ap_password, sizeof(settings->ap_password), "%s", SETTINGS_DEFAULT_PASSWORD);

    settings->capture_enabled     = true;
    settings->capture_interval_ms = SETTINGS_DEFAULT_CAPTURE_INTERVAL_MS;
}

void settings_check(settings_t *settings)
{
    if (settings->ap_ssid[0] == '\0') {
        snprintf(settings->ap_ssid, sizeof(settings->ap_ssid), "%s", SETTINGS_DEFAULT_SSID);
    }

    if (settings->ap_ssid[sizeof(settings->ap_ssid) - 1u] != '\0') {
        settings->ap_ssid[sizeof(settings->ap_ssid) - 1u] = '\0';
    }

    if (settings->ap_password[sizeof(settings->ap_password) - 1u] != '\0') {
        settings->ap_password[sizeof(settings->ap_password) - 1u] = '\0';
    }

    if (settings->capture_interval_ms < SETTINGS_CAPTURE_INTERVAL_MIN_MS) {
        settings->capture_interval_ms = SETTINGS_CAPTURE_INTERVAL_MIN_MS;
    }

    if (settings->capture_interval_ms > SETTINGS_CAPTURE_INTERVAL_MAX_MS) {
        settings->capture_interval_ms = SETTINGS_CAPTURE_INTERVAL_MAX_MS;
    }
}

bool settings_load(settings_t *settings)
{
    settings_defaults(settings);

    if (!settings_lock(1000)) {
        return false;
    }

    nvs_handle_t handle;

    esp_err_t result = nvs_open(SETTINGS_NAMESPACE, NVS_READONLY, &handle);

    if (result != ESP_OK) {
        ESP_LOGW(TAG, "no settings in the flash, the defaults are used");
        return false;
    }

    size_t length = sizeof(settings->ap_ssid);

    result = nvs_get_str(handle, SETTINGS_KEY_SSID, settings->ap_ssid, &length);

    if (result != ESP_OK) {
        snprintf(settings->ap_ssid, sizeof(settings->ap_ssid), "%s", SETTINGS_DEFAULT_SSID);
    }

    length = sizeof(settings->ap_password);

    result = nvs_get_str(handle, SETTINGS_KEY_PASSWORD, settings->ap_password, &length);

    if (result != ESP_OK) {
        snprintf(settings->ap_password, sizeof(settings->ap_password), "%s", SETTINGS_DEFAULT_PASSWORD);
    }

    uint8_t capture = 1;

    if (nvs_get_u8(handle, SETTINGS_KEY_CAPTURE, &capture) != ESP_OK) {
        capture = 1;
    }

    settings->capture_enabled = capture != 0;

    uint32_t interval = SETTINGS_DEFAULT_CAPTURE_INTERVAL_MS;

    if (nvs_get_u32(handle, SETTINGS_KEY_INTERVAL, &interval) != ESP_OK) {
        interval = SETTINGS_DEFAULT_CAPTURE_INTERVAL_MS;
    }

    settings->capture_interval_ms = interval;

    nvs_close(handle);

    settings_check(settings);

    settings_unlock();

    return true;
}

bool settings_save(const settings_t *settings)
{
    if (!settings_lock(1000)) {
        return false;
    }

    nvs_handle_t handle;

    esp_err_t result = nvs_open(SETTINGS_NAMESPACE, NVS_READWRITE, &handle);

    if (result != ESP_OK) {
        ESP_LOGE(TAG, "the settings could not be opened in the flash (%s)", esp_err_to_name(result));
        return false;
    }

    result = nvs_set_str(handle, SETTINGS_KEY_SSID, settings->ap_ssid);

    if (result == ESP_OK) {
        result = nvs_set_str(handle, SETTINGS_KEY_PASSWORD, settings->ap_password);
    }

    if (result == ESP_OK) {
        result = nvs_set_u8(handle, SETTINGS_KEY_CAPTURE, settings->capture_enabled ? 1 : 0);
    }

    if (result == ESP_OK) {
        result = nvs_set_u32(handle, SETTINGS_KEY_INTERVAL, settings->capture_interval_ms);
    }

    if (result == ESP_OK) {
        result = nvs_commit(handle);
    }

    nvs_close(handle);

    settings_unlock();

    if (result != ESP_OK) {
        ESP_LOGE(TAG, "the settings could not be written into the flash (%s)", esp_err_to_name(result));
        return false;
    }

    return true;
}
