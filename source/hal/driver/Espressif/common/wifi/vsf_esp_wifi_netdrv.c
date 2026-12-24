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

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#define __VSF_NETDRV_CLASS_INHERIT_NETLINK__
#include "vsf.h"
#include "component/wifi/vsf_wifi_priv.h"
#include "./vsf_esp_wifi.h"
#include "./vsf_esp_wifi_ll.h"

#include <string.h>

/*============================ MACROS ========================================*/

#define __ESP_WIFI_RX_SLOTS             12u
#define __ESP_WIFI_FRAME_CAP            1536u

#define __ESP_PEND_STA_START            (1u << 0)
#define __ESP_PEND_STA_CONNECTED        (1u << 1)
#define __ESP_PEND_STA_DISCONNECTED     (1u << 2)
#define __ESP_PEND_RX_READY             (1u << 3)

/*============================ TYPES =========================================*/

typedef struct vsf_esp_wifi_rx_slot_t {
    uint16_t len;
    uint8_t  buf[__ESP_WIFI_FRAME_CAP];
} vsf_esp_wifi_rx_slot_t;

typedef struct vsf_hw_wifi_t {
    implement(vk_netdrv_t)
    vsf_wifi_t              wifi;
    vsf_eda_t               event_eda;
    SemaphoreHandle_t       evt_sem;
    vsf_arch_irq_thread_t   pump_thread;
#ifdef VSF_ARCH_STACK_ALIGN_BIT
    VSF_CAL_ALIGN(1 << VSF_ARCH_STACK_ALIGN_BIT)
#endif
    VSF_ARCH_RTOS_STACK_T   pump_stack[1024];
    vsf_esp_wifi_rx_slot_t  rx_slots[__ESP_WIFI_RX_SLOTS];
    uint8_t                 rx_head;
    uint8_t                 rx_tail;
    uint32_t                pending_events;
    vsf_wifi_done_t         init_done;
    vsf_wifi_done_t         connect_done;
    uint8_t                 sta_mac[6];
    uint8_t                 bssid[6];
    uint8_t                 channel;
    bool                    sta_connected;
    bool                    wifi_started;
    bool                    driver_armed;
    bool                    netdrv_inited;
} vsf_hw_wifi_t;

/*============================ PROTOTYPES ====================================*/

static vsf_err_t __esp_netlink_init(vk_netdrv_t *netdrv);
static vsf_err_t __esp_netlink_fini(vk_netdrv_t *netdrv);
static void * __esp_netlink_can_output(vk_netdrv_t *netdrv);
static vsf_err_t __esp_netlink_output(vk_netdrv_t *netdrv, void *slot, void *netbuf);

static vsf_err_t __esp_wifi_chip_init(vsf_wifi_t *wifi, vsf_wifi_done_t done);
static void __esp_wifi_chip_fini(vsf_wifi_t *wifi);
static vsf_err_t __esp_wifi_fullmac_connect(vsf_wifi_t *wifi,
        const uint8_t bssid[6], const uint8_t *ssid, uint8_t ssid_len,
        uint8_t channel, vsf_wifi_done_t done);
static vsf_err_t __esp_wifi_fullmac_disconnect(vsf_wifi_t *wifi, vsf_wifi_done_t done);
static vsf_err_t __esp_wifi_fullmac_get_link_info(vsf_wifi_t *wifi, vsf_wifi_link_info_t *info);
static vsf_err_t __esp_wifi_chip_tx(vsf_wifi_t *wifi, const uint8_t *frame, uint16_t len);

/*============================ LOCAL VARIABLES ===============================*/

// vsf-qa: allow-hal-mutable-static (singleton ESP-IDF Wi-Fi RX/event spinlock)
static portMUX_TYPE __s_wifi_mux = portMUX_INITIALIZER_UNLOCKED;
static vsf_hw_wifi_t __s_esp_wifi;

static const struct vk_netlink_op_t __s_esp_netlink_op = {
    .init       = __esp_netlink_init,
    .fini       = __esp_netlink_fini,
    .can_output = __esp_netlink_can_output,
    .output     = __esp_netlink_output,
};

static const vsf_wifi_chip_drv_t __s_esp_wifi_drv = {
    .name  = "esp-wifi",
    .flags = VSF_WIFI_CHIP_FLAG_FULLMAC,
    .init  = __esp_wifi_chip_init,
    .fini  = __esp_wifi_chip_fini,
    .fullmac = {
        .connect       = __esp_wifi_fullmac_connect,
        .disconnect    = __esp_wifi_fullmac_disconnect,
        .get_link_info = __esp_wifi_fullmac_get_link_info,
    },
    .tx    = __esp_wifi_chip_tx,
};

/*============================ IMPLEMENTATION ================================*/

static void __signal_event(vsf_hw_wifi_t *ctx, uint32_t event_mask)
{
    portENTER_CRITICAL(&__s_wifi_mux);
    ctx->pending_events |= event_mask;
    portEXIT_CRITICAL(&__s_wifi_mux);
    xSemaphoreGive(ctx->evt_sem);
}

#ifdef APP_CFG_USBD_MAC_STR
static void __parse_cfg_mac(uint8_t out_mac[6])
{
    const usb_unicode_t *str = APP_CFG_USBD_MAC_STR;
    for (uint_fast8_t i = 0; i < 6; i++) {
        out_mac[i] = (uint8_t)((vsf_usb_hex_to_bin(str[(i << 1) + 0]) << 4) |
                               (vsf_usb_hex_to_bin(str[(i << 1) + 1]) << 0));
    }
}
#endif

static void __ll_on_sta_start(void *param)
{
    vsf_hw_wifi_t *ctx = param;
    ctx->wifi_started = true;
    __signal_event(ctx, __ESP_PEND_STA_START);
}

static void __ll_on_sta_connected(void *param, const uint8_t bssid[6], uint8_t channel)
{
    vsf_hw_wifi_t *ctx = param;
    if (bssid != NULL) {
        memcpy(ctx->bssid, bssid, sizeof(ctx->bssid));
    }
    ctx->channel = channel;
    ctx->sta_connected = true;
    __signal_event(ctx, __ESP_PEND_STA_CONNECTED);
}

static void __ll_on_sta_disconnected(void *param)
{
    vsf_hw_wifi_t *ctx = param;
    ctx->sta_connected = false;
    __signal_event(ctx, __ESP_PEND_STA_DISCONNECTED);
}

static void __ll_on_rx(void *param, const uint8_t *frame, uint16_t len)
{
    vsf_hw_wifi_t *ctx = param;
    if ((NULL == frame) || (0u == len) || (len > __ESP_WIFI_FRAME_CAP)) {
        return;
    }

    portENTER_CRITICAL(&__s_wifi_mux);
    uint8_t next = (uint8_t)((ctx->rx_tail + 1u) % __ESP_WIFI_RX_SLOTS);
    if (next != ctx->rx_head) {
        vsf_esp_wifi_rx_slot_t *slot = &ctx->rx_slots[ctx->rx_tail];
        slot->len = len;
        memcpy(slot->buf, frame, len);
        ctx->rx_tail = next;
        ctx->pending_events |= __ESP_PEND_RX_READY;
    }
    portEXIT_CRITICAL(&__s_wifi_mux);
    xSemaphoreGive(ctx->evt_sem);
}

/* Bridges ESP-IDF Wi-Fi task notifications onto VSF EDA context. */
static void __pump_thread_entry(void *arg)
{
    VSF_UNUSED_PARAM(arg);
    vsf_hw_wifi_t *ctx = &__s_esp_wifi;

    while (ctx->evt_sem != NULL) {
        if (xSemaphoreTake(ctx->evt_sem, portMAX_DELAY) == pdTRUE) {
            (void)vsf_eda_post_evt(&ctx->event_eda, VSF_EVT_USER);
        }
    }
}

static void __drain_rx_slots(vsf_hw_wifi_t *ctx)
{
    bool draining = true;
    while (draining) {
        uint8_t idx;
        portENTER_CRITICAL(&__s_wifi_mux);
        if (ctx->rx_head == ctx->rx_tail) {
            portEXIT_CRITICAL(&__s_wifi_mux);
            draining = false;
            continue;
        }
        idx = ctx->rx_head;
        portEXIT_CRITICAL(&__s_wifi_mux);

        vsf_esp_wifi_rx_slot_t *slot = &ctx->rx_slots[idx];
        void *netbuf = vk_netdrv_alloc_buf(&ctx->use_as__vk_netdrv_t);
        if (netbuf != NULL) {
            vsf_mem_t mem;
            void *netbuf_cur = netbuf;
            uint16_t cur_off = 0u;
            do {
                netbuf_cur = vk_netdrv_read_buf(&ctx->use_as__vk_netdrv_t, netbuf_cur, &mem);
                uint16_t copy_len = (uint16_t)vsf_min(mem.size, slot->len - cur_off);
                memcpy(mem.buffer, &slot->buf[cur_off], copy_len);
                cur_off = (uint16_t)(cur_off + copy_len);
            } while ((netbuf_cur != NULL) && (cur_off < slot->len));

            vk_netdrv_on_inputted(&ctx->use_as__vk_netdrv_t, netbuf, slot->len);
        }

        portENTER_CRITICAL(&__s_wifi_mux);
        ctx->rx_head = (uint8_t)((idx + 1u) % __ESP_WIFI_RX_SLOTS);
        portEXIT_CRITICAL(&__s_wifi_mux);
    }
}

static void __wifi_event_eda_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    vsf_hw_wifi_t *ctx = vsf_container_of(eda, vsf_hw_wifi_t, event_eda);
    if (evt != VSF_EVT_USER) {
        return;
    }

    uint32_t events;
    portENTER_CRITICAL(&__s_wifi_mux);
    events = ctx->pending_events;
    ctx->pending_events = 0u;
    portEXIT_CRITICAL(&__s_wifi_mux);

    if ((events & __ESP_PEND_STA_START) && (ctx->init_done != NULL)) {
        vsf_wifi_done_t done = ctx->init_done;
        ctx->init_done = NULL;
        done(&ctx->wifi, VSF_ERR_NONE);
    }

    if (events & __ESP_PEND_STA_CONNECTED) {
        if (ctx->connect_done != NULL) {
            vsf_wifi_done_t done = ctx->connect_done;
            ctx->connect_done = NULL;
            done(&ctx->wifi, VSF_ERR_NONE);
        }
        (void)vk_netdrv_connect(&ctx->use_as__vk_netdrv_t);
    }

    if (events & __ESP_PEND_RX_READY) {
        __drain_rx_slots(ctx);
    }

    if (events & __ESP_PEND_STA_DISCONNECTED) {
        vk_netdrv_disconnect(&ctx->use_as__vk_netdrv_t);
        if (ctx->wifi_started) {
            (void)vsf_esp_wifi_ll_reconnect();
        }
    }
}

static vsf_err_t __esp_netlink_init(vk_netdrv_t *netdrv)
{
    vsf_hw_wifi_t *ctx = vsf_container_of(netdrv, vsf_hw_wifi_t, use_as__vk_netdrv_t);
    netdrv->macaddr.size = TCPIP_ETH_ADDRLEN;
    memcpy(netdrv->macaddr.addr_buf, ctx->sta_mac, TCPIP_ETH_ADDRLEN);
    netdrv->mac_header_size = TCPIP_ETH_HEADSIZE;
    netdrv->hwtype          = TCPIP_ETH_HWTYPE;
    netdrv->mtu             = 1500u + TCPIP_ETH_HEADSIZE;
    return VSF_ERR_NONE;
}

static vsf_err_t __esp_netlink_fini(vk_netdrv_t *netdrv)
{
    VSF_UNUSED_PARAM(netdrv);
    return VSF_ERR_NONE;
}

static void * __esp_netlink_can_output(vk_netdrv_t *netdrv)
{
    vsf_hw_wifi_t *ctx = vsf_container_of(netdrv, vsf_hw_wifi_t, use_as__vk_netdrv_t);
    return ctx->sta_connected ? (void *)1 : NULL;
}

static vsf_err_t __esp_netlink_output(vk_netdrv_t *netdrv, void *slot, void *netbuf)
{
    VSF_UNUSED_PARAM(slot);
    vsf_hw_wifi_t *ctx = vsf_container_of(netdrv, vsf_hw_wifi_t, use_as__vk_netdrv_t);
    uint8_t eth[__ESP_WIFI_FRAME_CAP];
    void *cur = netbuf;
    uint16_t eth_len = 0u;
    vsf_mem_t mem;

    do {
        cur = vk_netdrv_read_buf(netdrv, cur, &mem);
        if ((uint32_t)eth_len + mem.size > sizeof(eth)) {
            vk_netdrv_on_outputted(netdrv, netbuf, VSF_ERR_FAIL);
            return VSF_ERR_NONE;
        }
        memcpy(&eth[eth_len], mem.buffer, mem.size);
        eth_len = (uint16_t)(eth_len + mem.size);
    } while (cur != NULL);

    vsf_err_t err = ctx->wifi.drv->tx(&ctx->wifi, eth, eth_len);
    vk_netdrv_on_outputted(netdrv, netbuf, err);
    return VSF_ERR_NONE;
}

static vsf_err_t __esp_wifi_chip_init(vsf_wifi_t *wifi, vsf_wifi_done_t done)
{
    vsf_hw_wifi_t *ctx = vsf_container_of(wifi, vsf_hw_wifi_t, wifi);
    ctx->init_done = done;

    const uint8_t *mac_ptr = NULL;
#ifdef APP_CFG_USBD_MAC_STR
    uint8_t preferred_mac[6];
    __parse_cfg_mac(preferred_mac);
    mac_ptr = preferred_mac;
#endif

    const vsf_esp_wifi_ll_cbs_t cbs = {
        .on_sta_start        = __ll_on_sta_start,
        .on_sta_connected    = __ll_on_sta_connected,
        .on_sta_disconnected = __ll_on_sta_disconnected,
        .on_rx               = __ll_on_rx,
        .param               = ctx,
    };
    if (!vsf_esp_wifi_ll_init(mac_ptr, &cbs, ctx->sta_mac)) {
        ctx->init_done = NULL;
        return VSF_ERR_FAIL;
    }

    memcpy(wifi->mac, ctx->sta_mac, sizeof(wifi->mac));
    return VSF_ERR_NONE;
}

static void __esp_wifi_chip_fini(vsf_wifi_t *wifi)
{
    vsf_hw_wifi_t *ctx = vsf_container_of(wifi, vsf_hw_wifi_t, wifi);
    ctx->wifi_started  = false;
    ctx->sta_connected = false;
    vsf_esp_wifi_ll_fini();
}

static vsf_err_t __esp_wifi_fullmac_connect(vsf_wifi_t *wifi,
        const uint8_t bssid[6], const uint8_t *ssid, uint8_t ssid_len,
        uint8_t channel, vsf_wifi_done_t done)
{
    VSF_UNUSED_PARAM(bssid);
    VSF_UNUSED_PARAM(channel);
    vsf_hw_wifi_t *ctx = vsf_container_of(wifi, vsf_hw_wifi_t, wifi);

    const uint8_t *pass = NULL;
    uint8_t pass_len = 0u;
#if VSF_WIFI_USE_WPA == ENABLED
    if ((wifi->wpa_auth.auth_mode != WIFI_AUTH_OPEN) && (wifi->wpa_auth.psk_len > 0u)) {
        pass = wifi->wpa_auth.psk;
        pass_len = wifi->wpa_auth.psk_len;
    }
#endif

    ctx->connect_done = done;
    if (!vsf_esp_wifi_ll_connect(ssid, ssid_len, pass, pass_len)) {
        ctx->connect_done = NULL;
        return VSF_ERR_FAIL;
    }
    return VSF_ERR_NONE;
}

static vsf_err_t __esp_wifi_fullmac_disconnect(vsf_wifi_t *wifi, vsf_wifi_done_t done)
{
    vsf_hw_wifi_t *ctx = vsf_container_of(wifi, vsf_hw_wifi_t, wifi);
    ctx->sta_connected = false;
    vsf_esp_wifi_ll_disconnect();
    vk_netdrv_disconnect(&ctx->use_as__vk_netdrv_t);
    if (done != NULL) {
        done(wifi, VSF_ERR_NONE);
    }
    return VSF_ERR_NONE;
}

static vsf_err_t __esp_wifi_fullmac_get_link_info(vsf_wifi_t *wifi, vsf_wifi_link_info_t *info)
{
    vsf_hw_wifi_t *ctx = vsf_container_of(wifi, vsf_hw_wifi_t, wifi);
    if (NULL == info) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    memset(info, 0, sizeof(*info));
    memcpy(info->bssid, ctx->bssid, sizeof(info->bssid));
    info->channel = ctx->channel;
    if (ctx->sta_connected) {
        info->flags = WIFI_LINK_FLAG_CONNECTED | WIFI_LINK_FLAG_AUTHORIZED;
    }
    return VSF_ERR_NONE;
}

static vsf_err_t __esp_wifi_chip_tx(vsf_wifi_t *wifi, const uint8_t *frame, uint16_t len)
{
    vsf_hw_wifi_t *ctx = vsf_container_of(wifi, vsf_hw_wifi_t, wifi);
    if (!ctx->sta_connected || (NULL == frame) || (0u == len)) {
        return VSF_ERR_NOT_READY;
    }
    return vsf_esp_wifi_ll_tx(frame, len) ? VSF_ERR_NONE : VSF_ERR_FAIL;
}

void vsf_esp_wifi_driver_prepare(void)
{
    vsf_hw_wifi_t *ctx = &__s_esp_wifi;
    if (!ctx->netdrv_inited) {
        ctx->driver_armed = true;
    }
}

bool vsf_esp_wifi_need_poll(void)
{
    return __s_esp_wifi.driver_armed;
}

void vsf_esp_wifi_poll(void)
{
    if (__s_esp_wifi.driver_armed) {
        __s_esp_wifi.driver_armed = false;
        vsf_esp_wifi_netdrv_init();
    }
}

void vsf_esp_wifi_netdrv_init(void)
{
    vsf_hw_wifi_t *ctx = &__s_esp_wifi;
    if (ctx->netdrv_inited) {
        return;
    }
    memset(ctx, 0, sizeof(*ctx));
    ctx->netdrv_inited = true;

    ctx->evt_sem = xSemaphoreCreateBinary();
    VSF_ASSERT(ctx->evt_sem != NULL);

    const vsf_eda_cfg_t cfg = {
        .fn.evthandler = __wifi_event_eda_handler,
        .priority      = vsf_prio_0,
    };
    vsf_err_t err = vsf_eda_start(&ctx->event_eda, (vsf_eda_cfg_t *)&cfg);
    VSF_ASSERT(VSF_ERR_NONE == err);

    __vsf_arch_irq_init(&ctx->pump_thread, "wifi_netdrv_pump",
                        __pump_thread_entry, vsf_arch_prio_0,
                        ctx->pump_stack, dimof(ctx->pump_stack));

    vsf_wifi_init(&ctx->wifi, &__s_esp_wifi_drv, NULL, &ctx->event_eda);
    vsf_wifi_on_new(&ctx->wifi);

    vk_netdrv_set_netlink_op(&ctx->use_as__vk_netdrv_t, &__s_esp_netlink_op, ctx);
    vsf_pnp_on_netdrv_new(&ctx->use_as__vk_netdrv_t);
    vk_netdrv_prepare(&ctx->use_as__vk_netdrv_t);

    vsf_wifi_start(&ctx->wifi);
}

#endif /* SOC_WIFI_SUPPORTED && VSF_USE_WIFI == ENABLED && VSF_USE_TCPIP == ENABLED */
