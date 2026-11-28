#include "pn5180_fwu.h"

#include <string.h>

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "pn5180_fwu_protocol.h"

static const char *TAG = "pn5180_fwu";

#define PN5180_FWU_MAX_TRANSFER 512
#define PN5180_FWU_BUSY_TIMEOUT_MS 2000
#define PN5180_FWU_WRITE_RESPONSE 9u  /* direction, two header bytes, four payload bytes, two checksum bytes */
#define PN5180_FWU_VERSION_RESPONSE 15u

typedef struct {
    spi_device_handle_t device;
    bool                bus_ready;
    spi_host_device_t   host_id;
    int                 nss;
    int                 busy;
    int                 rst;
    int                 req;
} pn5180_fwu_context_t;

void pn5180_fwu_config_default(pn5180_fwu_config_t *config)
{
    config->host_id        = SPI3_HOST;
    config->sck            = 8;
    config->miso           = 7;
    config->mosi           = 6;
    config->nss            = 5;
    config->rst            = 4;
    config->busy           = 9;
    config->req            = 10;
    config->clock_speed_hz = 1000000;
}

static bool pn5180_fwu_wait_busy(pn5180_fwu_context_t *context, int level, uint32_t timeout_ms)
{
    const int64_t deadline = esp_timer_get_time() + (int64_t)timeout_ms * 1000;

    while (gpio_get_level(context->busy) != level) {
        if (esp_timer_get_time() > deadline) {
            ESP_LOGE(TAG, "timeout while waiting for the busy pin to reach %d", level);
            return false;
        }

        esp_rom_delay_us(10);
    }

    return true;
}

static bool pn5180_fwu_transfer(pn5180_fwu_context_t *context, const uint8_t *tx, size_t tx_len, uint8_t *rx,
                                size_t rx_len)
{
    if (!pn5180_fwu_wait_busy(context, 0, PN5180_FWU_BUSY_TIMEOUT_MS)) {
        ESP_LOGW(TAG, "the chip did not signal that it is ready, the command is sent anyway");
    }

    gpio_set_level(context->nss, 0);
    esp_rom_delay_us(10);

    spi_transaction_t transaction;

    memset(&transaction, 0, sizeof(transaction));
    transaction.length    = tx_len * 8;
    transaction.tx_buffer = tx;

    const esp_err_t written = spi_device_polling_transmit(context->device, &transaction);

    gpio_set_level(context->nss, 1);

    if (written != ESP_OK) {
        ESP_LOGE(TAG, "the transfer of the command failed");
        return false;
    }

    if (rx == NULL || rx_len == 0) {
        return true;
    }

    /* The chip raises the busy pin while it works on the command. */
    if (!pn5180_fwu_wait_busy(context, 1, 100)) {
        ESP_LOGW(TAG, "the chip did not raise the busy pin, the answer is read anyway");
    }

    if (!pn5180_fwu_wait_busy(context, 0, PN5180_FWU_BUSY_TIMEOUT_MS)) {
        ESP_LOGW(TAG, "the chip did not signal that it is done, the answer is read anyway");
    }

    memset(rx, 0xFF, rx_len);

    memset(&transaction, 0, sizeof(transaction));
    transaction.length    = rx_len * 8;
    transaction.rx_buffer = rx;

    gpio_set_level(context->nss, 0);
    esp_rom_delay_us(10);

    const esp_err_t read = spi_device_polling_transmit(context->device, &transaction);

    gpio_set_level(context->nss, 1);

    return read == ESP_OK;
}

static bool pn5180_fwu_command(pn5180_fwu_context_t *context, const uint8_t *payload, size_t payload_len,
                               uint8_t *response, size_t response_len)
{
    uint8_t frame[PN5180_FWU_MAX_TRANSFER];

    const size_t frame_len = pn5180_fwu_build_frame(frame, sizeof(frame), payload, payload_len, false);

    if (frame_len == 0) {
        return false;
    }

    if (!pn5180_fwu_transfer(context, frame, frame_len, response, response_len)) {
        return false;
    }

    if (response == NULL || response_len == 0) {
        return true;
    }

    uint8_t status = 0;

    if (!pn5180_fwu_check_response(response, response_len, &status)) {
        ESP_LOGE(TAG, "the answer of the chip has a wrong checksum");
        return false;
    }

    if (status != PN5180_FWU_STATUS_OK && status != PN5180_FWU_STATUS_FIRST_CHUNK &&
        status != PN5180_FWU_STATUS_NEXT_CHUNK) {
        ESP_LOGE(TAG, "the chip answered with the status %02X", status);
        return false;
    }

    return true;
}

static bool pn5180_fwu_bus_setup(const pn5180_fwu_config_t *config, pn5180_fwu_context_t *context)
{
    const gpio_config_t output_config = {
        .pin_bit_mask = 1ULL << config->nss,
        .mode         = GPIO_MODE_OUTPUT,
        .pull_up_en   = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };

    if (gpio_config(&output_config) != ESP_OK) {
        return false;
    }

    gpio_set_level(config->nss, 1);

    const gpio_config_t reset_config = {
        .pin_bit_mask = 1ULL << config->rst,
        .mode         = GPIO_MODE_OUTPUT,
        .pull_up_en   = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };

    if (gpio_config(&reset_config) != ESP_OK) {
        return false;
    }

    gpio_set_level(config->rst, 1);

    const gpio_config_t busy_config = {
        .pin_bit_mask = 1ULL << config->busy,
        .mode         = GPIO_MODE_INPUT,
        .pull_up_en   = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };

    if (gpio_config(&busy_config) != ESP_OK) {
        return false;
    }

    if (config->req >= 0) {
        const gpio_config_t req_config = {
            .pin_bit_mask = 1ULL << config->req,
            .mode         = GPIO_MODE_OUTPUT,
            .pull_up_en   = GPIO_PULLUP_DISABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type    = GPIO_INTR_DISABLE,
        };

        if (gpio_config(&req_config) != ESP_OK) {
            return false;
        }

        gpio_set_level(config->req, 0);
    }

    const spi_bus_config_t bus_config = {
        .mosi_io_num     = config->mosi,
        .miso_io_num     = config->miso,
        .sclk_io_num     = config->sck,
        .quadwp_io_num   = -1,
        .quadhd_io_num   = -1,
        .max_transfer_sz = PN5180_FWU_MAX_TRANSFER,
    };

    if (spi_bus_initialize(config->host_id, &bus_config, SPI_DMA_CH_AUTO) != ESP_OK) {
        ESP_LOGE(TAG, "the SPI bus could not be initialized");
        return false;
    }

    context->bus_ready = true;

    const spi_device_interface_config_t device_config = {
        .clock_speed_hz = config->clock_speed_hz,
        .mode           = 0,
        .spics_io_num   = GPIO_NUM_NC, /* the chip select is driven by the program */
        .queue_size     = 2,
    };

    if (spi_bus_add_device(config->host_id, &device_config, &context->device) != ESP_OK) {
        ESP_LOGE(TAG, "the PN5180 could not be added to the SPI bus");
        return false;
    }

    context->host_id = config->host_id;
    context->nss     = config->nss;
    context->busy    = config->busy;
    context->rst     = config->rst;
    context->req     = config->req;

    return true;
}

static void pn5180_fwu_bus_teardown(pn5180_fwu_context_t *context)
{
    if (context->device != NULL) {
        spi_bus_remove_device(context->device);
        context->device = NULL;
    }

    if (context->bus_ready) {
        spi_bus_free(context->host_id);
        context->bus_ready = false;
    }
}

static void pn5180_fwu_reset(pn5180_fwu_context_t *context)
{
    gpio_set_level(context->rst, 0);
    esp_rom_delay_us(1000);
    gpio_set_level(context->rst, 1);
    esp_rom_delay_us(10000);
}

static bool pn5180_fwu_enter_download_mode(pn5180_fwu_context_t *context)
{
    if (context->req < 0) {
        ESP_LOGE(TAG, "the pin REQ is not connected, the chip can not be put into the download mode");
        return false;
    }

    gpio_set_level(context->req, 1);
    esp_rom_delay_us(100);
    pn5180_fwu_reset(context);

    return true;
}

static void pn5180_fwu_leave_download_mode(pn5180_fwu_context_t *context)
{
    if (context->req >= 0) {
        gpio_set_level(context->req, 0);
    }

    pn5180_fwu_reset(context);
}

bool pn5180_fwu_read_version(const pn5180_fwu_config_t *config, uint8_t *major, uint8_t *minor)
{
    pn5180_fwu_context_t context;

    memset(&context, 0, sizeof(context));

    if (!pn5180_fwu_bus_setup(config, &context)) {
        pn5180_fwu_bus_teardown(&context);
        return false;
    }

    bool ok = false;

    if (!pn5180_fwu_enter_download_mode(&context)) {
        goto done;
    }

    {
        static const uint8_t command[] = { PN5180_FWU_OPCODE_GET_VERSION, 0x00, 0x00, 0x00 };

        uint8_t response[PN5180_FWU_VERSION_RESPONSE];

        if (!pn5180_fwu_command(&context, command, sizeof(command), response, sizeof(response))) {
            goto done;
        }

        if (major != NULL) {
            /* The payload of the frame starts after the direction byte and the two header bytes. */
            *major = response[3 + 9];
        }

        if (minor != NULL) {
            *minor = response[3 + 8];
        }

        ok = true;
    }

done:
    pn5180_fwu_leave_download_mode(&context);
    pn5180_fwu_bus_teardown(&context);

    return ok;
}

bool pn5180_fwu_install(const pn5180_fwu_config_t *config, const uint8_t *firmware, size_t firmware_size)
{
    if (firmware == NULL || firmware_size == 0) {
        return false;
    }

    pn5180_fwu_context_t context;

    memset(&context, 0, sizeof(context));

    if (!pn5180_fwu_bus_setup(config, &context)) {
        pn5180_fwu_bus_teardown(&context);
        return false;
    }

    bool ok = false;

    if (!pn5180_fwu_enter_download_mode(&context)) {
        goto done;
    }

    {
        static const uint8_t version_command[] = { PN5180_FWU_OPCODE_GET_VERSION, 0x00, 0x00, 0x00 };

        uint8_t version_response[PN5180_FWU_VERSION_RESPONSE];

        if (!pn5180_fwu_command(&context, version_command, sizeof(version_command), version_response,
                                sizeof(version_response))) {
            goto done;
        }

        uint8_t current_major = version_response[3 + 9];
        uint8_t current_minor = version_response[3 + 8];

        uint8_t image_major = 0;
        uint8_t image_minor = 0;

        pn5180_fwu_image_version(firmware, firmware_size, &image_major, &image_minor);

        ESP_LOGI(TAG, "the firmware of the chip is %u.%u, the image holds %u.%u", current_major, current_minor, image_major,
                 image_minor);

        if (current_major == image_major && current_minor == image_minor) {
            ESP_LOGI(TAG, "the chip already has this firmware");
            ok = true;
            goto done;
        }

        pn5180_fwu_image_t image;

        pn5180_fwu_image_init(&image, firmware, firmware_size);

        const uint8_t *payload = NULL;
        size_t         payload_len = 0;
        size_t         blocks      = 0;

        while (pn5180_fwu_image_next_block(&image, &payload, &payload_len)) {
            blocks++;

            size_t offset = 0;

            while (offset < payload_len) {
                const size_t chunk_len = (payload_len - offset) > PN5180_FWU_MAX_CHUNK
                                             ? PN5180_FWU_MAX_CHUNK
                                             : (payload_len - offset);
                const bool more_chunks = (offset + chunk_len) < payload_len;

                uint8_t frame[PN5180_FWU_MAX_TRANSFER];

                const size_t frame_len =
                    pn5180_fwu_build_frame(frame, sizeof(frame), &payload[offset], chunk_len, more_chunks);

                if (frame_len == 0) {
                    goto done;
                }

                uint8_t response[PN5180_FWU_WRITE_RESPONSE];

                if (!pn5180_fwu_transfer(&context, frame, frame_len, response, sizeof(response))) {
                    goto done;
                }

                uint8_t status = 0;

                if (!pn5180_fwu_check_response(response, sizeof(response), &status)) {
                    ESP_LOGE(TAG, "the answer of the chip has a wrong checksum");
                    goto done;
                }

                if (status != PN5180_FWU_STATUS_OK && status != PN5180_FWU_STATUS_FIRST_CHUNK &&
                    status != PN5180_FWU_STATUS_NEXT_CHUNK) {
                    ESP_LOGE(TAG, "the chip answered with the status %02X", status);
                    goto done;
                }

                offset += chunk_len;
            }
        }

        ESP_LOGI(TAG, "%u blocks of the firmware were written", (unsigned)blocks);

        /* The reset starts the firmware that was just written. */
        static const uint8_t reset_command[] = { PN5180_FWU_OPCODE_RESET, 0x00, 0x00, 0x00 };

        uint8_t frame[PN5180_FWU_MAX_TRANSFER];

        const size_t frame_len = pn5180_fwu_build_frame(frame, sizeof(frame), reset_command, sizeof(reset_command), false);

        if (frame_len == 0 || !pn5180_fwu_transfer(&context, frame, frame_len, NULL, 0)) {
            goto done;
        }

        ok = true;
    }

done:
    pn5180_fwu_leave_download_mode(&context);
    pn5180_fwu_bus_teardown(&context);

    return ok;
}
