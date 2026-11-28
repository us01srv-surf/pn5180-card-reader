/*
 * The access point of the reader.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "settings.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Starts the access point with the name and the password of the settings. */
bool network_ap_start(const settings_t *settings);

/* Takes a new name and a new password into use. */
bool network_ap_apply(const settings_t *settings);

/* Stops the access point. */
bool network_ap_stop(void);

/* The address of the access point, for example 192.168.4.1. */
bool network_ap_address(char *out, size_t out_size);

/* The number of the devices that are connected to the access point. */
uint8_t network_ap_clients(void);

#ifdef __cplusplus
}
#endif
