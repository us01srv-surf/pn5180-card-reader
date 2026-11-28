#include "reader.h"

#include <string.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "pn5180_fw_image.h"
#include "pn5180_fwu.h"
#include "reader_config.h"

static const char *TAG = "reader";

static pn5180_t       *s_device   = NULL;
static pn5180_proto_t *s_protocol = NULL;

static SemaphoreHandle_t s_lock = NULL;

bool reader_lock(uint32_t timeout_ms)
{
    if (s_lock == NULL) {
        s_lock = xSemaphoreCreateRecursiveMutex();

        if (s_lock == NULL) {
            return false;
        }
    }

    return xSemaphoreTake(s_lock, pdMS_TO_TICKS(timeout_ms)) == pdTRUE;
}

void reader_unlock(void)
{
    if (s_lock != NULL) {
        xSemaphoreGive(s_lock);
    }
}

pn5180_t *reader_device(void)
{
    return s_device;
}

pn5180_proto_t *reader_protocol(void)
{
    return s_protocol;
}

#if defined(CONFIG_PN5180_FIRMWARE_IMAGE_AVAILABLE)
static void reader_firmware_config(pn5180_fwu_config_t *config)
{
    pn5180_fwu_config_default(config);

    config->host_id = READER_SPI_HOST;
    config->sck     = READER_SPI_SCK;
    config->miso    = READER_SPI_MISO;
    config->mosi    = READER_SPI_MOSI;
    config->nss     = READER_PIN_NSS;
    config->rst     = READER_PIN_RST;
    config->busy    = READER_PIN_BUSY;
    config->req     = READER_PIN_REQ;
}
#endif

/*
 * The chip comes without the firmware that does the radio work. When the image of the
 * firmware is part of the build, the version of the chip is checked and the firmware is
 * written when it is missing or too old.
 */
static void reader_check_firmware(void)
{
#if defined(CONFIG_PN5180_FIRMWARE_IMAGE_AVAILABLE)
    if (READER_PIN_REQ < 0) {
        ESP_LOGW(TAG, "the pin REQ is not wired, the firmware of the chip can not be checked");
        return;
    }

    pn5180_fwu_config_t config;

    reader_firmware_config(&config);

    uint8_t major = 0;
    uint8_t minor = 0;

    if (pn5180_fwu_read_version(&config, &major, &minor)) {
        ESP_LOGI(TAG, "the firmware of the chip is %u.%u", major, minor);

        if (major > 3u || (major == 3u && minor >= 4u)) {
            return;
        }

        ESP_LOGW(TAG, "the firmware of the chip is too old, the image is written");
    } else {
        ESP_LOGW(TAG, "the version of the firmware of the chip could not be read, the image is written");
    }

    if (!pn5180_fwu_install(&config, pn5180_firmware_image, pn5180_firmware_image_size)) {
        ESP_LOGE(TAG, "the firmware of the chip could not be written");
    }
#else
    ESP_LOGW(TAG, "no firmware image in this build, the chip has to bring its own firmware");
#endif
}

bool reader_init(void)
{
    reader_check_firmware();

    pn5180_spi_t *spi = pn5180_spi_init(READER_SPI_HOST, READER_SPI_SCK, READER_SPI_MISO, READER_SPI_MOSI,
                                        READER_SPI_CLOCK_HZ);

    if (spi == NULL) {
        ESP_LOGE(TAG, "the SPI bus of the reader could not be set up");
        return false;
    }

    s_device = pn5180_init(spi, READER_PIN_NSS, READER_PIN_BUSY, READER_PIN_RST);

    if (s_device == NULL) {
        ESP_LOGE(TAG, "the PN5180 does not answer, check the wiring and the power of the module");
        pn5180_spi_deinit(spi, true);
        return false;
    }

    ESP_LOGI(TAG, "the firmware of the PN5180 is %u.%u", (unsigned)(s_device->firmware_version >> 8),
             (unsigned)(s_device->firmware_version & 0xFFu));

#if defined(READER_PIN_IRQ) && READER_PIN_IRQ >= 0
    if (!pn5180_irq_attach(s_device, READER_PIN_IRQ)) {
        ESP_LOGW(TAG, "the interrupt pin of the PN5180 does not work, the chip is polled");
    }
#endif

    s_protocol = pn5180_14443_init(s_device, 0);

    if (s_protocol == NULL) {
        ESP_LOGE(TAG, "the protocol of the reader could not be set up");
        pn5180_deinit(s_device, true);
        s_device = NULL;
        return false;
    }

    ESP_LOGI(TAG, "the reader is ready");

    return true;
}
