/*
 * The commands of the console of the reader.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cardreader.h"
#include "console.h"
#include "emv.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "reader.h"
#include "reader_config.h"

static cardreader_options_t s_options;

static void command_help(void)
{
    console_print("commands:\r\n"
                  "  help              this list\r\n"
                  "  status            the state of the reader\r\n"
                  "  scan              the cards in the field of the reader\r\n"
                  "  read [-j]         read the card, -j prints the result as JSON\r\n"
                  "  loop [seconds]    read the card again and again\r\n"
                  "  raw <hex>         send a command to the card, for example 00A4040007A0000000031010\r\n"
                  "  pan show|hide     print the card number without or with the mask\r\n"
                  "  selftest          check the reader and the radio\r\n");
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
}

static void command_scan(void)
{
    pn5180_proto_t *protocol = reader_protocol();

    if (protocol == NULL) {
        console_print("the reader is not ready\r\n");
        return;
    }

    pn5180_uids_array_t *uids = protocol->get_all_uids(protocol);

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

    static cardreader_report_t report;

    const bool found = cardreader_read(device, protocol, &s_options, &report);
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

    uint8_t  response[512];
    size_t   response_len = 0;
    uint16_t status       = 0;

    if (!cardreader_send_raw(device, protocol, apdu, len / 2u, response, sizeof(response), &response_len, &status)) {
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

    if (!pn5180_set_rf_on(device)) {
        console_print("  the field could not be switched on, check the wiring and the power of the module\r\n");
        return;
    }

    console_print("  the field is on\r\n");

    pn5180_set_rf_off(device);

    console_print("  the field is off\r\n");

    pn5180_uids_array_t *uids = protocol->get_all_uids(protocol);

    if (uids == NULL || uids->uids_count < 1) {
        free(uids);
        console_print("  no card answers, hold a card on the reader\r\n");
        return;
    }

    console_printf("  %d card(s) answer\r\n", uids->uids_count);

    free(uids);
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
    } else {
        console_printf("unknown command '%s', type help\r\n", command);
    }
}

void commands_start(void)
{
    cardreader_options_default(&s_options);

    console_start(command_handler);
}
