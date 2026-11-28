/*
 * The reader of payment cards: a PN5180 that is connected to an ESP32-S3.
 */
#include <stdio.h>

#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "reader.h"

void commands_start(void);

static const char *TAG = "main";

void app_main(void)
{
    ESP_LOGI(TAG, "the reader starts");

    if (!reader_init()) {
        ESP_LOGE(TAG, "the reader could not be set up");
    }

    commands_start();
}
