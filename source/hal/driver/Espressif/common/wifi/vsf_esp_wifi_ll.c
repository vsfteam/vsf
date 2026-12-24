/*****************************************************************************
 *   Copyright(C)2009-2026 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
 *  You may obtain a copy of the License at                                  *
 *                                                                           *
 *     http://www.apache.org/licenses/LICENSE-2.0                            *
 *                                                                           *
 *  Unless required by applicable law or agreed to in writing, software      *
 *  distributed under the License is distributed on an "AS IS" BASIS,        *
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. *
 *  See the License for the specific language governing permissions and      *
 *  limitations under the License.                                           *
 *                                                                           *
 ****************************************************************************/

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"
#include "soc/soc_caps.h"

#if SOC_WIFI_SUPPORTED && VSF_USE_WIFI == ENABLED && VSF_USE_TCPIP == ENABLED

#include "./vsf_esp_wifi_ll.h"

#include <string.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_private/wifi.h"
#include "esp_wifi.h"
#include "nvs_flash.h"
#include "sdkconfig.h"

/*============================ LOCAL VARIABLES ===============================*/

static const char *TAG = "vsf_esp_wifi_ll";
// vsf-qa: allow-hal-mutable-static (singleton ESP-IDF Wi-Fi LL callback table)
static vsf_esp_wifi_ll_cbs_t __s_cbs;

/*============================ IMPLEMENTATION ================================*/

static esp_err_t __ll_rx_cb(void *buffer, uint16_t len, void *eb)
{
    if ((__s_cbs.on_rx != NULL) && (buffer != NULL) && (len > 0u)) {
        __s_cbs.on_rx(__s_cbs.param, (const uint8_t *)buffer, len);
    }
    if (eb != NULL) {
        esp_wifi_internal_free_rx_buffer(eb);
    }
    return ESP_OK;
}

static void __ll_event_handler(void *arg, esp_event_base_t event_base,
                               int32_t event_id, void *event_data)
{
    (void)arg;
    if (event_base != WIFI_EVENT) {
        return;
    }

    switch (event_id) {
    case WIFI_EVENT_STA_START:
        if (__s_cbs.on_sta_start != NULL) {
            __s_cbs.on_sta_start(__s_cbs.param);
        }
        break;
    case WIFI_EVENT_STA_CONNECTED: {
        const wifi_event_sta_connected_t *conn = event_data;
        uint8_t bssid[6] = { 0 };
        uint8_t ch = 0u;
        if (conn != NULL) {
            memcpy(bssid, conn->bssid, sizeof(bssid));
            ch = conn->channel;
        }
        (void)esp_wifi_internal_reg_rxcb(WIFI_IF_STA, __ll_rx_cb);
        if (__s_cbs.on_sta_connected != NULL) {
            __s_cbs.on_sta_connected(__s_cbs.param, bssid, ch);
        }
        break;
    }
    case WIFI_EVENT_STA_DISCONNECTED:
        (void)esp_wifi_internal_reg_rxcb(WIFI_IF_STA, NULL);
        if (__s_cbs.on_sta_disconnected != NULL) {
            __s_cbs.on_sta_disconnected(__s_cbs.param);
        }
        break;
    default:
        break;
    }
}

bool vsf_esp_wifi_ll_init(const uint8_t *preferred_mac,
                          const vsf_esp_wifi_ll_cbs_t *cbs,
                          uint8_t out_mac[6])
{
    if ((NULL == cbs) || (NULL == out_mac)) {
        return false;
    }
    __s_cbs = *cbs;

    esp_err_t ret = nvs_flash_init();
    if ((ret == ESP_ERR_NVS_NO_FREE_PAGES) || (ret == ESP_ERR_NVS_NEW_VERSION_FOUND)) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_ERROR_CHECK(esp_event_loop_create_default());

    wifi_init_config_t init_cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init_cfg));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                               __ll_event_handler, NULL));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));

    if (preferred_mac != NULL) {
        memcpy(out_mac, preferred_mac, 6u);
        if (esp_wifi_set_mac(WIFI_IF_STA, out_mac) != ESP_OK) {
            ESP_ERROR_CHECK(esp_read_mac(out_mac, ESP_MAC_WIFI_STA));
        }
    } else {
        ESP_ERROR_CHECK(esp_read_mac(out_mac, ESP_MAC_WIFI_STA));
    }

    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "STA MAC: %02x:%02x:%02x:%02x:%02x:%02x",
             out_mac[0], out_mac[1], out_mac[2],
             out_mac[3], out_mac[4], out_mac[5]);
    return true;
}

void vsf_esp_wifi_ll_fini(void)
{
    (void)esp_wifi_internal_reg_rxcb(WIFI_IF_STA, NULL);
    (void)esp_wifi_stop();
    (void)esp_wifi_deinit();
    memset(&__s_cbs, 0, sizeof(__s_cbs));
}

bool vsf_esp_wifi_ll_connect(const uint8_t *ssid, uint8_t ssid_len,
                             const uint8_t *pass, uint8_t pass_len)
{
    wifi_config_t sta_cfg = { 0 };
    if ((ssid != NULL) && (ssid_len > 0u)) {
        uint8_t copy_len = (ssid_len < sizeof(sta_cfg.sta.ssid) - 1u)
            ? ssid_len : (uint8_t)(sizeof(sta_cfg.sta.ssid) - 1u);
        memcpy(sta_cfg.sta.ssid, ssid, copy_len);
    }

    if ((pass != NULL) && (pass_len > 0u)) {
        uint8_t copy_len = (pass_len < sizeof(sta_cfg.sta.password) - 1u)
            ? pass_len : (uint8_t)(sizeof(sta_cfg.sta.password) - 1u);
        memcpy(sta_cfg.sta.password, pass, copy_len);
        sta_cfg.sta.password[copy_len] = '\0';
        sta_cfg.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    } else {
#if defined(APP_CFG_WIFI_PASSWORD)
        const char *cfg_pass = APP_CFG_WIFI_PASSWORD;
#else
        const char *cfg_pass = "";
#endif
        strlcpy((char *)sta_cfg.sta.password, cfg_pass, sizeof(sta_cfg.sta.password));
        sta_cfg.sta.threshold.authmode =
            (strlen(cfg_pass) > 0u) ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
    }

    if (esp_wifi_set_config(WIFI_IF_STA, &sta_cfg) != ESP_OK) {
        return false;
    }
    return esp_wifi_connect() == ESP_OK;
}

void vsf_esp_wifi_ll_disconnect(void)
{
    (void)esp_wifi_disconnect();
}

bool vsf_esp_wifi_ll_reconnect(void)
{
    return esp_wifi_connect() == ESP_OK;
}

bool vsf_esp_wifi_ll_tx(const uint8_t *frame, uint16_t len)
{
    return esp_wifi_internal_tx(WIFI_IF_STA, (void *)frame, len) == ESP_OK;
}

#endif /* SOC_WIFI_SUPPORTED && VSF_USE_WIFI == ENABLED && VSF_USE_TCPIP == ENABLED */
