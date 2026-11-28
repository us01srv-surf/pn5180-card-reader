/*
 * The wiring of the reader.
 *
 * The pins are those of the common PN5180 modules with an ESP32-S3. They can be
 * changed here, the firmware of the reader and the installer of the firmware of
 * the chip use the same numbers.
 */
#pragma once

#include "driver/spi_master.h"

#define READER_SPI_HOST   SPI3_HOST
#define READER_SPI_SCK    8
#define READER_SPI_MISO   7
#define READER_SPI_MOSI   6
#define READER_PIN_NSS    5
#define READER_PIN_RST    4
#define READER_PIN_BUSY   9
#define READER_PIN_IRQ    10 /* optional, the driver polls the chip instead */
#define READER_PIN_REQ    11 /* optional, only needed to install the firmware of the chip */

#define READER_SPI_CLOCK_HZ 1000000

/* The chip is polled in this interval when the reader reads in a loop. */
#define READER_LOOP_INTERVAL_MS 750
