/*
 * The pins of the SD card. They are on their own SPI bus, the PN5180 has the
 * other one.
 */
#pragma once

#define STORAGE_SPI_HOST SPI2_HOST
#define STORAGE_PIN_CS   12
#define STORAGE_PIN_MOSI 11
#define STORAGE_PIN_MISO 13
#define STORAGE_PIN_SCK  14
