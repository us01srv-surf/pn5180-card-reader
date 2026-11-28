/*
 * The network of the reader: the access point and the web server.
 */
#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "network.h"
#include "network_ap.h"
#include "storage.h"

static const char *TAG = "network";

static settings_t *s_settings = NULL;

bool network_http_start(settings_t *settings);
void network_http_stop(void);

bool network_start(settings_t *settings)
{
    if (settings == NULL) {
        return false;
    }

    s_settings = settings;

    if (!network_ap_start(settings)) {
        return false;
    }

    if (!network_http_start(settings)) {
        return false;
    }

    ESP_LOGI(TAG, "the reader is reachable in the network '%s'", settings->ap_ssid);

    return true;
}

void network_stop(void)
{
    network_http_stop();
    network_ap_stop();
}

bool network_apply_access_point(const settings_t *settings)
{
    return network_ap_apply(settings);
}

void network_get_status(network_status_t *status)
{
    if (status == NULL) {
        return;
    }

    memset(status, 0, sizeof(*status));

    network_ap_address(status->ip_address, sizeof(status->ip_address));

    status->clients = network_ap_clients();

    status->uptime_s = (uint32_t)(esp_timer_get_time() / 1000000);

    status->storage_mounted = storage_is_mounted();

    storage_count(&status->records);

    if (s_settings != NULL && settings_lock(100)) {
        snprintf(status->ap_ssid, sizeof(status->ap_ssid), "%s", s_settings->ap_ssid);
        snprintf(status->ap_password, sizeof(status->ap_password), "%s", s_settings->ap_password);

        status->capture_enabled     = s_settings->capture_enabled;
        status->capture_interval_ms = s_settings->capture_interval_ms;

        settings_unlock();
    }
}
