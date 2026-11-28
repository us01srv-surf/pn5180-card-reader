#include "storage.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "driver/sdspi_host.h"
#include "driver/spi_common.h"
#include "esp_log.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "storage_config.h"

static const char *TAG = "storage";

#define STORAGE_READ_BYTES (64u * 1024u)

static bool s_mounted = false;

bool storage_is_mounted(void)
{
    return s_mounted;
}

bool storage_mount(void)
{
    if (s_mounted) {
        return true;
    }

    const spi_bus_config_t bus_config = {
        .mosi_io_num     = STORAGE_PIN_MOSI,
        .miso_io_num     = STORAGE_PIN_MISO,
        .sclk_io_num     = STORAGE_PIN_SCK,
        .quadwp_io_num   = -1,
        .quadhd_io_num   = -1,
        .max_transfer_sz = 4000,
    };

    const esp_err_t bus_result = spi_bus_initialize(STORAGE_SPI_HOST, &bus_config, SPI_DMA_CH_AUTO);

    if (bus_result != ESP_OK && bus_result != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "the SPI bus of the SD card could not be set up (%s)", esp_err_to_name(bus_result));
        return false;
    }

    const sdmmc_host_t host = SDSPI_HOST_DEFAULT();

    sdspi_device_config_t slot_config = SDSPI_DEVICE_CONFIG_DEFAULT();

    slot_config.gpio_cs = STORAGE_PIN_CS;
    slot_config.host_id = STORAGE_SPI_HOST;

    const esp_vfs_fat_sdmmc_mount_config_t mount_config = {
        .format_if_mount_failed = false,
        .max_files              = 5,
        .allocation_unit_size   = 16 * 1024,
    };

    sdmmc_card_t *card = NULL;

    const esp_err_t result = esp_vfs_fat_sdspi_mount(STORAGE_MOUNT_POINT, host, &slot_config, &mount_config, &card);

    if (result != ESP_OK) {
        ESP_LOGW(TAG, "the SD card could not be mounted (%s), the records are not written", esp_err_to_name(result));
        return false;
    }

    s_mounted = true;

    ESP_LOGI(TAG, "the SD card is mounted at %s", STORAGE_MOUNT_POINT);

    return true;
}

bool storage_append(const readerdata_record_t *record)
{
    if (!s_mounted) {
        return false;
    }

    char line[1024];

    const size_t length = readerdata_record_to_json(record, line, sizeof(line));

    if (length == 0) {
        return false;
    }

    FILE *file = fopen(STORAGE_FILE_PATH, "ab");

    if (file == NULL) {
        ESP_LOGE(TAG, "the file with the records could not be opened");
        return false;
    }

    fwrite(line, 1, length, file);
    fwrite("\n", 1, 1, file);
    fclose(file);

    return true;
}

size_t storage_read_last(char *out, size_t out_size, size_t max_records)
{
    if (out == NULL || out_size == 0) {
        return 0;
    }

    out[0] = '\0';

    if (!s_mounted) {
        return 0;
    }

    FILE *file = fopen(STORAGE_FILE_PATH, "rb");

    if (file == NULL) {
        return 0;
    }

    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return 0;
    }

    const long size = ftell(file);

    if (size <= 0) {
        fclose(file);
        return 0;
    }

    size_t read_size = (size_t)size;

    if (read_size > STORAGE_READ_BYTES) {
        read_size = STORAGE_READ_BYTES;
    }

    if (fseek(file, size - (long)read_size, SEEK_SET) != 0) {
        fclose(file);
        return 0;
    }

    char *buffer = malloc(read_size + 1u);

    if (buffer == NULL) {
        fclose(file);
        return 0;
    }

    const size_t read = fread(buffer, 1, read_size, file);

    fclose(file);

    buffer[read] = '\0';

    /* The first line can be cut off when only the end of the file was read. */
    char *start = buffer;

    if (read_size < (size_t)size) {
        const char *break_position = strchr(buffer, '\n');

        if (break_position != NULL) {
            start = (char *)break_position + 1;
        }
    }

    /* The lines are counted from the end, the newest record comes last. */
    size_t lines = 0;

    for (const char *index = start; *index != '\0'; index++) {
        if (*index == '\n') {
            lines++;
        }
    }

    if (*start != '\0') {
        lines++;
    }

    size_t skip = 0;

    if (max_records > 0 && lines > max_records) {
        skip = lines - max_records;

        for (size_t index = 0; index < skip; index++) {
            while (*start != '\0' && *start != '\n') {
                start++;
            }

            if (*start == '\n') {
                start++;
            }
        }
    }

    const size_t length = strlen(start);

    if (length + 1u > out_size) {
        free(buffer);
        return 0;
    }

    memcpy(out, start, length + 1u);

    free(buffer);

    return length;
}

bool storage_count(size_t *count)
{
    if (count != NULL) {
        *count = 0;
    }

    if (!s_mounted) {
        return false;
    }

    FILE *file = fopen(STORAGE_FILE_PATH, "rb");

    if (file == NULL) {
        return false;
    }

    size_t lines   = 0;
    size_t records = 0;
    int    character;

    while ((character = fgetc(file)) != EOF) {
        if (character == '\n') {
            lines++;
        }

        if (character != '\n') {
            records++;
        }
    }

    fclose(file);

    if (records > 0) {
        lines++;
    }

    if (count != NULL) {
        *count = lines;
    }

    return true;
}

bool storage_clear(void)
{
    if (!s_mounted) {
        return false;
    }

    FILE *file = fopen(STORAGE_FILE_PATH, "wb");

    if (file == NULL) {
        ESP_LOGE(TAG, "the file with the records could not be opened");
        return false;
    }

    fclose(file);

    return true;
}
