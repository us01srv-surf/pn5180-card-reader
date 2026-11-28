#include "capture.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "app.h"
#include "cardreader.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "network.h"
#include "reader.h"
#include "readerdata.h"
#include "storage.h"

static const char *TAG = "capture";

/* The same card is not captured again before this time has passed. */
#define CAPTURE_COOLDOWN_MS 10000

static uint32_t s_captured = 0;

uint32_t capture_count(void)
{
    return s_captured;
}

static void capture_uid(char *out, size_t out_size, const uint8_t *uid, size_t uid_len)
{
    size_t written = 0;

    out[0] = '\0';

    for (size_t index = 0; index < uid_len; index++) {
        if (written + 3u > out_size) {
            break;
        }

        written += (size_t)snprintf(&out[written], out_size - written, "%02X", uid[index]);
    }
}

static void capture_time(char *out, size_t out_size, uint32_t uptime_s)
{
    const time_t now = time(NULL);

    struct tm local;

    if (now > 1600000000 && localtime_r(&now, &local) != NULL) {
        strftime(out, out_size, "%Y-%m-%dT%H:%M:%S", &local);
        return;
    }

    /* Without a clock the time since the start of the reader is shown. */
    snprintf(out, out_size, "+%lus", (unsigned long)uptime_s);
}

static void capture_report(const cardreader_report_t *report)
{
    readerdata_record_t record;

    memset(&record, 0, sizeof(record));

    const uint32_t uptime_s = (uint32_t)(esp_timer_get_time() / 1000000);

    capture_time(record.time, sizeof(record.time), uptime_s);

    record.uptime_s = uptime_s;

    capture_uid(record.uid, sizeof(record.uid), report->uid, report->uid_len);

    snprintf(record.brand, sizeof(record.brand), "%s", report->app.brand);
    snprintf(record.label, sizeof(record.label), "%s", report->app.label);
    snprintf(record.cardholder, sizeof(record.cardholder), "%s", report->cardholder);
    snprintf(record.expiry, sizeof(record.expiry), "%s", report->expiry);
    snprintf(record.issuer_country, sizeof(record.issuer_country), "%s", report->issuer_country);
    snprintf(record.pan, sizeof(record.pan), "%s", report->pan_masked);

    record.status = report->status;

    char json[1024];

    if (readerdata_record_to_json(&record, json, sizeof(json)) == 0) {
        return;
    }

    if (storage_is_mounted()) {
        storage_append(&record);
    }

    char message[1200];

    snprintf(message, sizeof(message), "{\"type\":\"record\",\"record\":%s}", json);

    network_broadcast(message);

    s_captured++;

    ESP_LOGI(TAG, "a card was captured: %s %s", record.brand, record.uid);
}

static void capture_task(void *argument)
{
    static char last_uid[READERDATA_UID_LEN];
    static uint32_t last_capture_ms = 0;

    cardreader_options_t options;

    cardreader_options_default(&options);

    while (true) {
        bool capture_enabled = false;
        uint32_t interval = SETTINGS_DEFAULT_CAPTURE_INTERVAL_MS;

        if (settings_lock(100)) {
            capture_enabled = g_settings.capture_enabled;
            interval         = g_settings.capture_interval_ms;

            settings_unlock();
        }

        const bool asked = network_take_read_request();

        if (capture_enabled || asked) {
            pn5180_t       *device   = reader_device();
            pn5180_proto_t *protocol = reader_protocol();

            if (device != NULL && protocol != NULL && reader_lock(5000)) {
                cardreader_report_t report;

                const bool found = cardreader_read(device, protocol, &options, &report);

                reader_unlock();

                if (found) {
                    char uid[READERDATA_UID_LEN];

                    capture_uid(uid, sizeof(uid), report.uid, report.uid_len);

                    const uint32_t now = (uint32_t)(esp_timer_get_time() / 1000);

                    const bool same_card = strcmp(uid, last_uid) == 0;

                    if (!same_card || (now - last_capture_ms) > CAPTURE_COOLDOWN_MS) {
                        snprintf(last_uid, sizeof(last_uid), "%s", uid);

                        last_capture_ms = now;

                        capture_report(&report);
                    }
                }
            }
        }

        vTaskDelay(pdMS_TO_TICKS(interval));
    }
}

void capture_start(void)
{
    xTaskCreate(capture_task, "capture", 8192, NULL, 4, NULL);
}
