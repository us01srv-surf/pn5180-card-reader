/*
 * The reader of payment cards: a PN5180 that is connected to an ESP32-S3.
 */
#include <stdio.h>

#include "app.h"
#include "capture.h"
#include "download.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_system.h"
#include "esp_wifi_default.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "network.h"
#include "nvs_flash.h"
#include "reader.h"
#include "settings.h"
#include "storage.h"

void commands_start(void);

static const char *TAG = "main";

settings_t g_settings;

void app_main(void)
{
    ESP_LOGI(TAG, "the reader starts");

    /* A request for the download mode from the last run is taken away. */
    download_clear();

    esp_err_t result = nvs_flash_init();

    if (result == ESP_ERR_NVS_NO_FREE_PAGES || result == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        result = nvs_flash_init();
    }

    if (result != ESP_OK) {
        ESP_LOGE(TAG, "the settings in the flash could not be opened (%s)", esp_err_to_name(result));
    }

    if (!settings_init()) {
        ESP_LOGE(TAG, "the lock of the settings could not be made");
    }

    settings_load(&g_settings);

    ESP_LOGI(TAG, "the access point is '%s'", g_settings.ap_ssid);

    if (!reader_init()) {
        ESP_LOGE(TAG, "the reader could not be set up");
    }

    if (!storage_mount()) {
        ESP_LOGW(TAG, "without the SD card the records are only sent to the browser");
    }

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_ap();

    if (!network_start(&g_settings)) {
        ESP_LOGE(TAG, "the network of the reader could not be started");
    }

    capture_start();

    commands_start();
}
