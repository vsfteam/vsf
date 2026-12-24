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

#ifndef __VSF_ESP_WIFI_LL_H__
#define __VSF_ESP_WIFI_LL_H__

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"
#include "soc/soc_caps.h"

#if SOC_WIFI_SUPPORTED && VSF_USE_WIFI == ENABLED && VSF_USE_TCPIP == ENABLED

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*============================ TYPES =========================================*/

typedef struct vsf_esp_wifi_ll_cbs_t {
    void (*on_sta_start)(void *param);
    void (*on_sta_connected)(void *param, const uint8_t bssid[6], uint8_t channel);
    void (*on_sta_disconnected)(void *param);
    void (*on_rx)(void *param, const uint8_t *frame, uint16_t len);
    void *param;
} vsf_esp_wifi_ll_cbs_t;

/*============================ PROTOTYPES ====================================*/

bool vsf_esp_wifi_ll_init(const uint8_t *preferred_mac,
                          const vsf_esp_wifi_ll_cbs_t *cbs,
                          uint8_t out_mac[6]);
void vsf_esp_wifi_ll_fini(void);
bool vsf_esp_wifi_ll_connect(const uint8_t *ssid, uint8_t ssid_len,
                             const uint8_t *pass, uint8_t pass_len);
void vsf_esp_wifi_ll_disconnect(void);
bool vsf_esp_wifi_ll_reconnect(void);
bool vsf_esp_wifi_ll_tx(const uint8_t *frame, uint16_t len);

#ifdef __cplusplus
}
#endif

#endif /* SOC_WIFI_SUPPORTED && VSF_USE_WIFI == ENABLED && VSF_USE_TCPIP == ENABLED */
#endif /* __VSF_ESP_WIFI_LL_H__ */
