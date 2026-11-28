/*
 * The installation of the inner reader firmware of the PN5180.
 *
 * The chip comes without the firmware that does the radio work. The firmware is
 * loaded over the same SPI bus with the secure firmware update of NXP. The pin
 * REQ has to be connected to put the chip into the download mode, without it the
 * firmware can not be installed.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "driver/spi_master.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    spi_host_device_t host_id;
    int               sck;
    int               miso;
    int               mosi;
    int               nss;
    int               rst;
    int               busy;
    int               req;            /* the pin that switches the chip into the download mode, -1 when it is not wired */
    int               clock_speed_hz;
} pn5180_fwu_config_t;

/* Fills the configuration with the pins of the reader. */
void pn5180_fwu_config_default(pn5180_fwu_config_t *config);

/*
 * Loads the firmware into the chip.
 *
 * The image is the file of the inner reader firmware of NXP. The chip has to be
 * in the download mode, the pin REQ is pulled high for the time of the update.
 *
 * Returns true when the firmware was written, also when the chip already had
 * this version.
 */
bool pn5180_fwu_install(const pn5180_fwu_config_t *config, const uint8_t *firmware, size_t firmware_size);

/*
 * Reads the version of the firmware of the chip in the download mode.
 *
 * Returns true when the chip answered.
 */
bool pn5180_fwu_read_version(const pn5180_fwu_config_t *config, uint8_t *major, uint8_t *minor);

#ifdef __cplusplus
}
#endif
