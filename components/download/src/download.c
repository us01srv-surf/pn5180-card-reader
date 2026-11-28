#include "download.h"

#include <string.h>

#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "soc/rtc_cntl_reg.h"

static const char *TAG = "download";

/* The pin that tells the chip to start the loader of the serial interface. */
#define DOWNLOAD_BOOT_PIN GPIO_NUM_0

void download_clear(void)
{
    const uint32_t value = REG_READ(RTC_CNTL_OPTION1_REG);

    if ((value & RTC_CNTL_FORCE_DOWNLOAD_BOOT) != 0u) {
        REG_WRITE(RTC_CNTL_OPTION1_REG, value & ~RTC_CNTL_FORCE_DOWNLOAD_BOOT);

        ESP_LOGI(TAG, "the request for the download mode is taken away");
    }
}

bool download_is_requested(void)
{
    return (REG_READ(RTC_CNTL_OPTION1_REG) & RTC_CNTL_FORCE_DOWNLOAD_BOOT) != 0u;
}

void download_enter(void)
{
    ESP_LOGW(TAG, "the chip starts the loader of the serial interface");

    /* The pin GPIO0 low is the way into the download mode, it is kept low. */
    const gpio_config_t boot_config = {
        .pin_bit_mask = 1ULL << DOWNLOAD_BOOT_PIN,
        .mode         = GPIO_MODE_OUTPUT,
        .pull_up_en   = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };

    if (gpio_config(&boot_config) != ESP_OK) {
        ESP_LOGE(TAG, "the pin GPIO0 could not be prepared");
    } else {
        gpio_set_level(DOWNLOAD_BOOT_PIN, 0);
    }

    /* The bit tells the chip to start the loader after the restart. */
    REG_WRITE(RTC_CNTL_OPTION1_REG, REG_READ(RTC_CNTL_OPTION1_REG) | RTC_CNTL_FORCE_DOWNLOAD_BOOT);

    vTaskDelay(pdMS_TO_TICKS(100));

    esp_restart();
}
