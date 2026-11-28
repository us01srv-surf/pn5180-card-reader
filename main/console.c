#include "console.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "esp_err.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#if defined(CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG) || defined(CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG_ENABLED)
#define CONSOLE_USB_SERIAL_JTAG 1
#include "driver/usb_serial_jtag.h"
#else
#include "driver/uart.h"
#endif

static const char *TAG = "console";

static console_handler_t s_handler = NULL;

void console_print(const char *text)
{
    if (text == NULL) {
        return;
    }

    fputs(text, stdout);
    fflush(stdout);
}

void console_printf(const char *format, ...)
{
    va_list arguments;

    va_start(arguments, format);
    vprintf(format, arguments);
    va_end(arguments);

    fflush(stdout);
}

static int console_read(uint8_t *buffer, size_t size, uint32_t timeout_ms)
{
#if defined(CONSOLE_USB_SERIAL_JTAG)
    return usb_serial_jtag_read_bytes(buffer, size, pdMS_TO_TICKS(timeout_ms));
#else
    return uart_read_bytes(UART_NUM_0, buffer, size, pdMS_TO_TICKS(timeout_ms));
#endif
}

static void console_split(char *line, char **argv, int max_args)
{
    int count = 0;

    char *cursor = line;

    while (*cursor != '\0' && count < max_args) {
        while (*cursor == ' ' || *cursor == '\t') {
            cursor++;
        }

        if (*cursor == '\0') {
            break;
        }

        argv[count++] = cursor;

        while (*cursor != '\0' && *cursor != ' ' && *cursor != '\t') {
            cursor++;
        }

        if (*cursor != '\0') {
            *cursor++ = '\0';
        }
    }

    for (int index = count; index < max_args; index++) {
        argv[index] = NULL;
    }
}

static void console_execute(char *line)
{
    char *argv[CONSOLE_MAX_ARGS];

    console_split(line, argv, CONSOLE_MAX_ARGS);

    if (argv[0] == NULL) {
        return;
    }

    if (s_handler != NULL) {
        s_handler(CONSOLE_MAX_ARGS, argv);
    }
}

static void console_task(void *argument)
{
    uint8_t  buffer[64];
    char     line[CONSOLE_MAX_LINE];
    size_t   length = 0;

    console_print("\r\n"
                  "pn5180 card reader, type help for the commands\r\n");

    while (true) {
        const int received = console_read(buffer, sizeof(buffer), 100);

        if (received <= 0) {
            continue;
        }

        for (int index = 0; index < received; index++) {
            const uint8_t character = buffer[index];

            if (character == '\r' || character == '\n') {
                console_print("\r\n");

                line[length] = '\0';

                console_execute(line);

                length = 0;
                continue;
            }

            if (character == 8 || character == 127) {
                if (length > 0) {
                    length--;
                    console_print("\b \b");
                }
                continue;
            }

            if (character < 32 || character > 126) {
                continue;
            }

            if (length + 1u >= sizeof(line)) {
                continue;
            }

            line[length++] = (char)character;

            char echo[2] = { (char)character, '\0' };

            console_print(echo);
        }
    }
}

void console_start(console_handler_t handler)
{
    s_handler = handler;

#if defined(CONSOLE_USB_SERIAL_JTAG)
    usb_serial_jtag_driver_config_t usb_config = {
        .rx_buffer_size = 256,
        .tx_buffer_size = 256,
    };

    const esp_err_t installed = usb_serial_jtag_driver_install(&usb_config);

    if (installed != ESP_OK && installed != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "the USB serial driver could not be installed (%s)", esp_err_to_name(installed));
        return;
    }
#else
    const uart_config_t uart_config = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity    = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    const esp_err_t installed = uart_driver_install(UART_NUM_0, 1024, 0, 0, NULL, 0);

    if (installed != ESP_OK && installed != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "the serial driver could not be installed (%s)", esp_err_to_name(installed));
        return;
    }

    ESP_ERROR_CHECK(uart_param_config(UART_NUM_0, &uart_config));
#endif

    xTaskCreate(console_task, "console", 8192, NULL, 5, NULL);
}
