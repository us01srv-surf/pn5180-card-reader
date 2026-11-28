/*
 * The commands of the console of the reader.
 *
 * The console is the serial connection of the board, it is used to look at the
 * reader and to change the settings that the web interface also shows.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "cardreader.h"
#include "capture.h"
#include "cJSON.h"
#include "console.h"
#include "download.h"
#include "emv.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "network.h"
#include "reader.h"
#include "reader_config.h"
#include "storage.h"

static cardreader_options_t s_options;

static void command_help(void)
{
    console_print("commands:\r\n"
                  "  help                 this list\r\n"
                  "  status               the state of the reader\r\n"
                  "  scan                 the cards in the field of the reader\r\n"
                  "  read [-j]            read the card, -j prints the result as JSON\r\n"
                  "  loop [seconds]       read the card again and again\r\n"
                  "  raw <hex>            send a command to the card\r\n"
                  "  pan show|hide        print the card number without or with the mask\r\n"
                  "  selftest             check the reader and the radio\r\n"
                  "  wifi [show|ssid <name>|pass <password>]\r\n"
                  "                       the access point of the reader\r\n"
                  "  capture [on|off|interval <ms>]\r\n"
                  "                       the capture of the cards\r\n"
                  "  records [number]     the cards that were captured\r\n"
                  "  download             put the chip into the download mode to flash it\r\n"
                  "  reboot               restart the reader\r\n");
}

static void command_status(void)
{
    pn5180_t *device = reader_device();

    if (device == NULL) {
        console_print("the reader is not ready\r\n");
        return;
    }

    console_printf("PN5180 firmware : %u.%u\r\n", (unsigned)(device->firmware_version >> 8),
                   (unsigned)(device->firmware_version & 0xFFu));
    console_printf("uptime          : %llu s\r\n", (unsigned long long)(esp_timer_get_time() / 1000000));
    console_printf("free memory     : %u bytes\r\n", (unsigned)esp_get_free_heap_size());
    console_printf("pins            : sck %d, miso %d, mosi %d, nss %d, rst %d, busy %d, irq %d, req %d\r\n",
                   READER_SPI_SCK, READER_SPI_MISO, READER_SPI_MOSI, READER_PIN_NSS, READER_PIN_RST, READER_PIN_BUSY,
                   READER_PIN_IRQ, READER_PIN_REQ);
    console_printf("card number     : %s\r\n", s_options.reveal_pan ? "shown" : "masked");

    network_status_t status;

    network_get_status(&status);

    console_printf("access point    : %s (%s)\r\n", status.ap_ssid, status.ip_address);
    console_printf("clients         : %u\r\n", status.clients);
    console_printf("capture         : %s every %u ms\r\n", status.capture_enabled ? "on" : "off",
                   status.capture_interval_ms);
    console_printf("SD card         : %s\r\n", status.storage_mounted ? "mounted" : "not found");
    console_printf("records         : %u on the card, %u since the start\r\n", (unsigned)status.records,
                   (unsigned)capture_count());
}

static void command_scan(void)
{
    pn5180_proto_t *protocol = reader_protocol();

    if (protocol == NULL) {
        console_print("the reader is not ready\r\n");
        return;
    }

    if (!reader_lock(5000)) {
        console_print("the reader is busy\r\n");
        return;
    }

    pn5180_uids_array_t *uids = protocol->get_all_uids(protocol);

    reader_unlock();

    if (uids == NULL || uids->uids_count < 1) {
        free(uids);
        console_print("no card in the field\r\n");
        return;
    }

    console_printf("%d card(s) in the field:\r\n", uids->uids_count);

    for (int index = 0; index < uids->uids_count; index++) {
        const pn5180_uid_t *uid = &uids->uids[index];

        console_printf("  uid ");

        for (int byte = 0; byte < uid->uid_length; byte++) {
            console_printf("%02X%s", uid->uid[byte], byte + 1 == uid->uid_length ? "" : " ");
        }

        console_printf("  atqa %02X %02X  sak %02X\r\n", uid->atqa[0], uid->atqa[1], uid->sak);
    }

    free(uids);
}

static bool command_json(int argc, char **argv)
{
    for (int index = 1; index < argc; index++) {
        if (argv[index] == NULL) {
            continue;
        }

        if (strcmp(argv[index], "-j") == 0 || strcmp(argv[index], "--json") == 0) {
            return true;
        }
    }

    return false;
}

static void command_read_once(bool as_json)
{
    pn5180_t       *device   = reader_device();
    pn5180_proto_t *protocol = reader_protocol();

    if (device == NULL || protocol == NULL) {
        console_print("the reader is not ready\r\n");
        return;
    }

    if (!reader_lock(10000)) {
        console_print("the reader is busy\r\n");
        return;
    }

    static cardreader_report_t report;

    const bool found = cardreader_read(device, protocol, &s_options, &report);

    reader_unlock();

    static char text[8192];

    if (as_json) {
        cardreader_format_json(&report, text, sizeof(text));
    } else {
        cardreader_format_text(&report, text, sizeof(text));
    }

    console_printf("%s\r\n", text);

    if (!found) {
        console_printf("the card could not be read: %s\r\n", report.error);
    }
}

static void command_read(int argc, char **argv)
{
    command_read_once(command_json(argc, argv));
}

static void command_loop(int argc, char **argv)
{
    unsigned seconds = 10;

    if (argc > 1 && argv[1] != NULL) {
        seconds = (unsigned)atoi(argv[1]);
    }

    if (seconds == 0) {
        seconds = 1;
    }

    const bool as_json = command_json(argc, argv);

    const int64_t end = esp_timer_get_time() + (int64_t)seconds * 1000000;

    while (esp_timer_get_time() < end) {
        command_read_once(as_json);
        vTaskDelay(pdMS_TO_TICKS(READER_LOOP_INTERVAL_MS));
    }
}

static int hex_value(char character)
{
    if (character >= '0' && character <= '9') {
        return character - '0';
    }

    if (character >= 'a' && character <= 'f') {
        return character - 'a' + 10;
    }

    if (character >= 'A' && character <= 'F') {
        return character - 'A' + 10;
    }

    return -1;
}

static void command_raw(int argc, char **argv)
{
    if (argc < 2 || argv[1] == NULL) {
        console_print("usage: raw <hex>\r\n");
        return;
    }

    const char *text = argv[1];
    const size_t len = strlen(text);

    uint8_t apdu[256];

    if (len == 0 || len % 2u != 0u || len / 2u > sizeof(apdu)) {
        console_print("the command has to be an even number of hex digits\r\n");
        return;
    }

    for (size_t index = 0; index < len / 2u; index++) {
        const int high = hex_value(text[index * 2u]);
        const int low  = hex_value(text[index * 2u + 1u]);

        if (high < 0 || low < 0) {
            console_print("the command holds a character that is not a hex digit\r\n");
            return;
        }

        apdu[index] = (uint8_t)((high << 4) | low);
    }

    pn5180_t       *device   = reader_device();
    pn5180_proto_t *protocol = reader_protocol();

    if (device == NULL || protocol == NULL) {
        console_print("the reader is not ready\r\n");
        return;
    }

    if (!reader_lock(10000)) {
        console_print("the reader is busy\r\n");
        return;
    }

    uint8_t  response[512];
    size_t   response_len = 0;
    uint16_t status       = 0;

    const bool answered = cardreader_send_raw(device, protocol, apdu, len / 2u, response, sizeof(response),
                                               &response_len, &status);

    reader_unlock();

    if (!answered) {
        console_print("the card did not answer\r\n");
        return;
    }

    console_print("answer: ");

    for (size_t index = 0; index < response_len; index++) {
        console_printf("%02X", response[index]);
    }

    console_printf("  (status %04X %s)\r\n", status, emv_status_text(status));
}

static void command_pan(int argc, char **argv)
{
    if (argc < 2 || argv[1] == NULL) {
        console_printf("the card number is %s\r\n", s_options.reveal_pan ? "shown" : "masked");
        return;
    }

    if (strcmp(argv[1], "show") == 0) {
        s_options.reveal_pan = true;
        console_print("the card number is shown\r\n");
        return;
    }

    if (strcmp(argv[1], "hide") == 0) {
        s_options.reveal_pan = false;
        console_print("the card number is masked\r\n");
        return;
    }

    console_print("usage: pan show|hide\r\n");
}

static void command_selftest(void)
{
    pn5180_t       *device   = reader_device();
    pn5180_proto_t *protocol = reader_protocol();

    if (device == NULL || protocol == NULL) {
        console_print("the reader is not ready\r\n");
        return;
    }

    console_print("the radio of the reader:\r\n");

    if (!reader_lock(5000)) {
        console_print("  the reader is busy\r\n");
        return;
    }

    const bool field = pn5180_set_rf_on(device);

    if (field) {
        pn5180_set_rf_off(device);
    }

    pn5180_uids_array_t *uids = protocol->get_all_uids(protocol);

    reader_unlock();

    if (!field) {
        console_print("  the field could not be switched on, check the wiring and the power of the module\r\n");
        free(uids);
        return;
    }

    console_print("  the field is on and off\r\n");

    if (uids == NULL || uids->uids_count < 1) {
        free(uids);
        console_print("  no card answers, hold a card on the reader\r\n");
        return;
    }

    console_printf("  %d card(s) answer\r\n", uids->uids_count);

    free(uids);
}

static void command_wifi(int argc, char **argv)
{
    if (argc < 2 || argv[1] == NULL) {
        network_status_t status;

        network_get_status(&status);

        console_printf("access point : %s\r\n", status.ap_ssid);
        console_printf("password     : %s\r\n", status.ap_password);
        console_printf("address      : %s\r\n", status.ip_address);
        console_printf("clients      : %u\r\n", status.clients);
        return;
    }

    if (strcmp(argv[1], "show") == 0) {
        command_wifi(1, argv);
        return;
    }

    if (strcmp(argv[1], "ssid") == 0 && argc > 2 && argv[2] != NULL) {
        if (!settings_lock(1000)) {
            console_print("the settings are busy\r\n");
            return;
        }

        snprintf(g_settings.ap_ssid, sizeof(g_settings.ap_ssid), "%s", argv[2]);

        settings_check(&g_settings);

        const bool saved = settings_save(&g_settings);

        settings_unlock();

        network_apply_access_point(&g_settings);

        console_printf("the access point is now '%s'%s\r\n", g_settings.ap_ssid, saved ? "" : ", the name was not saved");
        return;
    }

    if (strcmp(argv[1], "pass") == 0 && argc > 2 && argv[2] != NULL) {
        if (!settings_lock(1000)) {
            console_print("the settings are busy\r\n");
            return;
        }

        snprintf(g_settings.ap_password, sizeof(g_settings.ap_password), "%s", argv[2]);

        settings_check(&g_settings);

        const bool saved = settings_save(&g_settings);

        settings_unlock();

        network_apply_access_point(&g_settings);

        console_printf("the password of the access point is changed%s\r\n", saved ? "" : ", it was not saved");
        return;
    }

    console_print("usage: wifi [show|ssid <name>|pass <password>]\r\n");
}

static void command_capture(int argc, char **argv)
{
    if (argc < 2 || argv[1] == NULL) {
        network_status_t status;

        network_get_status(&status);

        console_printf("capture : %s every %u ms\r\n", status.capture_enabled ? "on" : "off",
                       status.capture_interval_ms);
        return;
    }

    if (!settings_lock(1000)) {
        console_print("the settings are busy\r\n");
        return;
    }

    bool changed = true;

    if (strcmp(argv[1], "on") == 0) {
        g_settings.capture_enabled = true;
    } else if (strcmp(argv[1], "off") == 0) {
        g_settings.capture_enabled = false;
    } else if (strcmp(argv[1], "interval") == 0 && argc > 2 && argv[2] != NULL) {
        g_settings.capture_interval_ms = (uint32_t)atoi(argv[2]);
    } else {
        changed = false;
    }

    if (changed) {
        settings_check(&g_settings);
        settings_save(&g_settings);
    }

    const bool enabled = g_settings.capture_enabled;
    const uint32_t interval = g_settings.capture_interval_ms;

    settings_unlock();

    if (!changed) {
        console_print("usage: capture [on|off|interval <ms>]\r\n");
        return;
    }

    console_printf("the capture is %s every %u ms\r\n", enabled ? "on" : "off", interval);
}

static void command_records(int argc, char **argv)
{
    size_t max_records = 20;

    if (argc > 1 && argv[1] != NULL) {
        max_records = (size_t)atoi(argv[1]);
    }

    if (max_records == 0) {
        max_records = 20;
    }

    static char buffer[32 * 1024];

    const size_t length = storage_read_last(buffer, sizeof(buffer) - 1u, max_records);

    if (length == 0) {
        console_print("no card has been captured\r\n");
        return;
    }

    char *line = buffer;

    while (line != NULL && *line != '\0') {
        char *end = strchr(line, '\n');

        if (end != NULL) {
            *end = '\0';
        }

        cJSON *record = cJSON_Parse(line);

        if (record != NULL) {
            const cJSON *time   = cJSON_GetObjectItem(record, "time");
            const cJSON *uid    = cJSON_GetObjectItem(record, "uid");
            const cJSON *brand  = cJSON_GetObjectItem(record, "brand");
            const cJSON *label  = cJSON_GetObjectItem(record, "label");
            const cJSON *expiry = cJSON_GetObjectItem(record, "expiry");
            const cJSON *pan    = cJSON_GetObjectItem(record, "pan");
            const cJSON *status = cJSON_GetObjectItem(record, "status");

            console_printf("%-22s %-22s %-14s %-20s %-8s %-18s %s\r\n",
                           cJSON_IsString(time) ? time->valuestring : "-",
                           cJSON_IsString(uid) ? uid->valuestring : "-",
                           cJSON_IsString(brand) ? brand->valuestring : "-",
                           cJSON_IsString(label) ? label->valuestring : "-",
                           cJSON_IsString(expiry) ? expiry->valuestring : "-",
                           cJSON_IsString(pan) ? pan->valuestring : "-",
                           cJSON_IsString(status) ? status->valuestring : "-");

            cJSON_Delete(record);
        }

        line = end != NULL ? end + 1 : NULL;
    }
}

static void command_download(void)
{
    console_print("the chip goes into the download mode, it waits for the new firmware\r\n");
    console_print("  python -m esptool --chip esp32s3 --port /dev/ttyACM0 --before usb_reset --after hard_reset"
                  " write_flash -z build/flash_args\r\n");
    console_print("  tools/flash.sh does the same\r\n");

    vTaskDelay(pdMS_TO_TICKS(300));

    download_enter();
}

static void command_reboot(void)
{
    console_print("the reader reboots\r\n");

    vTaskDelay(pdMS_TO_TICKS(200));

    esp_restart();
}

static void command_handler(int argc, char **argv)
{
    if (argc < 1 || argv[0] == NULL) {
        return;
    }

    const char *command = argv[0];

    if (strcmp(command, "help") == 0) {
        command_help();
    } else if (strcmp(command, "status") == 0) {
        command_status();
    } else if (strcmp(command, "scan") == 0) {
        command_scan();
    } else if (strcmp(command, "read") == 0) {
        command_read(argc, argv);
    } else if (strcmp(command, "loop") == 0) {
        command_loop(argc, argv);
    } else if (strcmp(command, "raw") == 0) {
        command_raw(argc, argv);
    } else if (strcmp(command, "pan") == 0) {
        command_pan(argc, argv);
    } else if (strcmp(command, "selftest") == 0) {
        command_selftest();
    } else if (strcmp(command, "wifi") == 0) {
        command_wifi(argc, argv);
    } else if (strcmp(command, "capture") == 0) {
        command_capture(argc, argv);
    } else if (strcmp(command, "records") == 0) {
        command_records(argc, argv);
    } else if (strcmp(command, "download") == 0) {
        command_download();
    } else if (strcmp(command, "reboot") == 0) {
        command_reboot();
    } else {
        console_printf("unknown command '%s', type help\r\n", command);
    }
}

void commands_start(void)
{
    cardreader_options_default(&s_options);

    console_start(command_handler);
}
