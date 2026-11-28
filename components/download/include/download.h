/*
 * The download mode of the chip.
 *
 * The chip is flashed over the USB port of the board. With the buttons of the
 * board the chip has to be put into the download mode by hand: the button BOOT
 * holds the pin GPIO0 low while the button RESET restarts the chip.
 *
 * The command "download" of the console and the button in the web interface do
 * this without the buttons: the pin GPIO0 is pulled low and the bit in the
 * register RTC_CNTL_OPTION1_REG tells the chip to start the loader of the
 * serial interface after the restart. The loader waits there until the new
 * firmware is written.
 */
#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Puts the chip into the download mode and restarts it.
 *
 * The function does not come back, the chip starts the loader of the serial
 * interface.
 */
void download_enter(void);

/*
 * Takes the download mode out of the request of the chip.
 *
 * The bit survives a restart, so it is taken away at the start of the firmware.
 * Without this the chip would start the loader again and again.
 */
void download_clear(void);

/* True when the chip was asked to start the loader of the serial interface. */
bool download_is_requested(void);

#ifdef __cplusplus
}
#endif
