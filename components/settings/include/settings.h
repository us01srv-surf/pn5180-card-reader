/*
 * The settings of the reader. They are kept in the flash of the board and are
 * changed through the web interface or through the serial console.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SETTINGS_SSID_LEN     33
#define SETTINGS_PASSWORD_LEN 65

#define SETTINGS_DEFAULT_SSID     "FreeNet"
#define SETTINGS_DEFAULT_PASSWORD "123456"

#define SETTINGS_DEFAULT_CAPTURE_INTERVAL_MS 1000
#define SETTINGS_CAPTURE_INTERVAL_MIN_MS      250
#define SETTINGS_CAPTURE_INTERVAL_MAX_MS      60000

typedef struct {
    char     ap_ssid[SETTINGS_SSID_LEN];
    char     ap_password[SETTINGS_PASSWORD_LEN];
    bool     capture_enabled;
    uint32_t capture_interval_ms;
} settings_t;

/* The settings the reader starts with when nothing is stored yet. */
void settings_defaults(settings_t *settings);

/* Prepares the lock that keeps the settings together, it is called once at the start. */
bool settings_init(void);

/* Takes the lock of the settings, the timeout is in milliseconds. */
bool settings_lock(uint32_t timeout_ms);

/* Gives the lock of the settings back. */
void settings_unlock(void);

/* Reads the settings from the flash, the defaults are used for what is missing. */
bool settings_load(settings_t *settings);

/* Writes the settings into the flash. */
bool settings_save(const settings_t *settings);

/* Checks the settings and corrects what is not allowed. */
void settings_check(settings_t *settings);

#ifdef __cplusplus
}
#endif
