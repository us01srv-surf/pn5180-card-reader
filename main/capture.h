/*
 * The capture of the cards.
 *
 * The task looks for a card in the field of the reader. Every card that is
 * found is read, written into the file on the SD card and sent to the browsers
 * that are connected to the access point.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Starts the task that captures the cards. */
void capture_start(void);

/* The number of the cards that were captured since the reader started. */
uint32_t capture_count(void);

#ifdef __cplusplus
}
#endif
