/*
 * The network of the reader: the access point, the web server and the channel
 * that pushes the captured cards to the browser.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "settings.h"

#ifdef __cplusplus
extern "C" {
#endif

#define NETWORK_CLIENTS_MAX 4

typedef struct {
    char     ap_ssid[SETTINGS_SSID_LEN];
    char     ap_password[SETTINGS_PASSWORD_LEN];
    char     ip_address[16];
    uint8_t  clients;
    bool     capture_enabled;
    uint32_t capture_interval_ms;
    bool     storage_mounted;
    size_t   records;
    uint32_t uptime_s;
} network_status_t;

/*
 * Starts the access point and the web server.
 *
 * The settings are not copied, the web interface changes them in place and the
 * reader reads them while it captures the cards.
 */
bool network_start(settings_t *settings);

/* Stops the access point and the web server. */
void network_stop(void);

/* Takes the new name and the new password of the access point into use. */
bool network_apply_access_point(const settings_t *settings);

/* The state of the network and of the reader. */
void network_get_status(network_status_t *status);

/* Sends a message to the browsers that are connected. */
void network_broadcast(const char *payload);

/* Asks the reader to read the card in the field right now. */
void network_request_read(void);

/* True when a read was asked for and the request was taken. */
bool network_take_read_request(void);

#ifdef __cplusplus
}
#endif
