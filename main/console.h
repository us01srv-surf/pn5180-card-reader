/*
 * The line based console of the reader.
 *
 * The input comes from the same port as the output: the USB port of the ESP32-S3
 * or the serial port of the board.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CONSOLE_MAX_LINE 256
#define CONSOLE_MAX_ARGS 8

typedef void (*console_handler_t)(int argc, char **argv);

/* Starts the console, the task that reads the lines is started with it. */
void console_start(console_handler_t handler);

/* Writes a line to the console. */
void console_print(const char *text);

/* Writes a line and the arguments to the console. */
void console_printf(const char *format, ...);

#ifdef __cplusplus
}
#endif
