/*****************************************************************************
 *   Copyright(C)2009-2022 by VSF Team                                       *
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

#include "component/vsf_component_cfg.h"

#if VSF_USE_BTSTACK == ENABLED && (defined(__ESP32__) || defined(__ESP32S3__))

#define __VSF_EDA_CLASS_INHERIT__

#include "hal/vsf_hal.h"
#include "kernel/vsf_kernel.h"
#include "service/vsf_service.h"

#include "btstack_config.h"
#include "btstack_debug.h"
#include "hci.h"
#include "hci_transport.h"
#include "hci_transport_esp32_vhci.h"
#include "esp_bt.h"

/*============================ MACROS ========================================*/

#ifndef VSF_BTSTACK_ESP32_VHCI_CFG_RX_RING_SIZE
#define VSF_BTSTACK_ESP32_VHCI_CFG_RX_RING_SIZE 4096
#endif
#ifndef VSF_BTSTACK_ESP32_VHCI_CFG_TX_BUF_SIZE
#define VSF_BTSTACK_ESP32_VHCI_CFG_TX_BUF_SIZE (1 + HCI_ACL_PAYLOAD_SIZE + 16)
#endif
#ifndef VSF_BTSTACK_CFG_PRIORITY
#define VSF_BTSTACK_CFG_PRIORITY vsf_prio_inherit
#endif

#ifndef HCI_INCOMING_PRE_BUFFER_SIZE
#define HCI_INCOMING_PRE_BUFFER_SIZE 0
#endif

#define __VSF_BTSTACK_ESP32_VHCI_RX_MAX_SIZE  (1U + HCI_INCOMING_PACKET_BUFFER_SIZE)
#define __VSF_BTSTACK_ESP32_VHCI_EVT_RX       (VSF_EVT_USER + 0)
#define __VSF_BTSTACK_ESP32_VHCI_EVT_TX_CHECK (VSF_EVT_USER + 1)

/*============================ TYPES =========================================*/

typedef struct __esp32_vhci_ring_t {
    uint32_t head;
    uint32_t tail;
    uint32_t count;
} __esp32_vhci_ring_t;

typedef struct hci_transport_esp32_vhci_t {
    vsf_eda_t eda;
    void (*packet_handler)(uint8_t packet_type, uint8_t *packet, uint16_t size);

    bool eda_started;
    bool opened;
    volatile bool tx_sending;
    volatile bool rx_evt_posted;
    volatile bool tx_evt_posted;

    struct {
        uint8_t buf[VSF_BTSTACK_ESP32_VHCI_CFG_RX_RING_SIZE];
        __esp32_vhci_ring_t state;
    } rx_ring;

    uint8_t rx_pkt_buf[HCI_INCOMING_PRE_BUFFER_SIZE + __VSF_BTSTACK_ESP32_VHCI_RX_MAX_SIZE];
    uint8_t tx_pkt[VSF_BTSTACK_ESP32_VHCI_CFG_TX_BUF_SIZE];
} hci_transport_esp32_vhci_t;

/*============================ LOCAL VARIABLES ===============================*/

static hci_transport_esp32_vhci_t __vhci;

/*============================ IMPLEMENTATION ================================*/

static void __vhci_ring_write(__esp32_vhci_ring_t *ring, uint8_t *buf, uint32_t cap, const uint8_t *src, uint32_t len)
{
    for (uint32_t i = 0; i < len; i++) {
        buf[ring->head] = src[i];
        ring->head = (ring->head + 1U) % cap;
    }
    ring->count += len;
}

static void __vhci_ring_read(__esp32_vhci_ring_t *ring, const uint8_t *buf, uint32_t cap, uint8_t *dst, uint32_t len)
{
    for (uint32_t i = 0; i < len; i++) {
        dst[i] = buf[ring->tail];
        ring->tail = (ring->tail + 1U) % cap;
    }
    ring->count -= len;
}

static bool __vhci_ring_push_pkt(__esp32_vhci_ring_t *ring, uint8_t *buf, uint32_t cap, const uint8_t *data,
                                 uint16_t len)
{
    if ((cap - ring->count) < (uint32_t)(2U + len)) {
        return false;
    }
    uint8_t hdr[2] = { (uint8_t)(len & 0xFFU), (uint8_t)(len >> 8) };
    __vhci_ring_write(ring, buf, cap, hdr, 2U);
    __vhci_ring_write(ring, buf, cap, data, len);
    return true;
}

static uint16_t __vhci_ring_pop_pkt(__esp32_vhci_ring_t *ring, const uint8_t *buf, uint32_t cap, uint8_t *dst,
                                    uint16_t min_len, uint16_t max_len, bool *empty_out)
{
    if (ring->count < 2U) {
        if (empty_out != NULL) {
            *empty_out = true;
        }
        return 0U;
    }
    if (empty_out != NULL) {
        *empty_out = false;
    }
    uint8_t hdr[2];
    __vhci_ring_read(ring, buf, cap, hdr, 2U);
    uint16_t pkt_len = (uint16_t)hdr[0] | ((uint16_t)hdr[1] << 8);
    if ((pkt_len >= min_len) && (pkt_len <= max_len) && (ring->count >= pkt_len)) {
        __vhci_ring_read(ring, buf, cap, dst, pkt_len);
        return pkt_len;
    }
    return 0U;
}

static esp_err_t __vhci_ensure_controller_enabled(void)
{
#if defined(__ESP32S3__)
    const esp_bt_mode_t bt_mode = ESP_BT_MODE_BLE;
#elif defined(CONFIG_BTDM_CTRL_MODE_BTDM)
    const esp_bt_mode_t bt_mode = ESP_BT_MODE_BTDM;
#elif defined(CONFIG_BTDM_CTRL_MODE_BLE_ONLY)
    const esp_bt_mode_t bt_mode = ESP_BT_MODE_BLE;
#else
    const esp_bt_mode_t bt_mode = ESP_BT_MODE_CLASSIC_BT;
#endif

    esp_bt_controller_status_t st = esp_bt_controller_get_status();
    if (st == ESP_BT_CONTROLLER_STATUS_IDLE) {
#if defined(CONFIG_BTDM_CTRL_MODE_BR_EDR_ONLY)
        (void)esp_bt_controller_mem_release(ESP_BT_MODE_BLE);
#elif defined(CONFIG_BTDM_CTRL_MODE_BLE_ONLY)
        (void)esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT);
#endif
        esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
        esp_err_t err = esp_bt_controller_init(&bt_cfg);
        if (err != ESP_OK) {
            return err;
        }
        st = esp_bt_controller_get_status();
    }
    if (st == ESP_BT_CONTROLLER_STATUS_INITED) {
        esp_err_t err = esp_bt_controller_enable(bt_mode);
        if (err != ESP_OK) {
            return err;
        }
    }
    return ESP_OK;
}

static void __vhci_notify_host_send_available(void)
{
    if (!__vhci.opened) {
        return;
    }
    vsf_protect_t orig = vsf_protect_int();
    bool should_post = !__vhci.tx_evt_posted;
    if (should_post) {
        __vhci.tx_evt_posted = true;
    }
    vsf_unprotect_int(orig);

    if (should_post) {
        (void)vsf_eda_post_evt(&__vhci.eda, __VSF_BTSTACK_ESP32_VHCI_EVT_TX_CHECK);
    }
}

static int __vhci_notify_host_recv(uint8_t *data, uint16_t len)
{
    if (!__vhci.opened || (data == NULL) || (len < 2U) || (len > __VSF_BTSTACK_ESP32_VHCI_RX_MAX_SIZE)) {
        return 0;
    }

    bool should_post = false;
    vsf_protect_t orig = vsf_protect_int();
    if (__vhci_ring_push_pkt(&__vhci.rx_ring.state, __vhci.rx_ring.buf,
                             sizeof(__vhci.rx_ring.buf), data, len)) {
        if (!__vhci.rx_evt_posted) {
            __vhci.rx_evt_posted = true;
            should_post = true;
        }
    } else {
        vsf_trace_warning("vhci rx ring overflow (len=%u)\n", (unsigned)len);
    }
    vsf_unprotect_int(orig);

    if (should_post) {
        (void)vsf_eda_post_evt(&__vhci.eda, __VSF_BTSTACK_ESP32_VHCI_EVT_RX);
    }
    return 0;
}

static const esp_vhci_host_callback_t __vhci_callbacks = {
    .notify_host_send_available = __vhci_notify_host_send_available,
    .notify_host_recv = __vhci_notify_host_recv,
};

static void __vhci_drain_rx(void)
{
    uint8_t *rx_pkt = &__vhci.rx_pkt_buf[HCI_INCOMING_PRE_BUFFER_SIZE];
    while (__vhci.opened) {
        uint16_t pkt_len = 0;
        bool empty = false;
        vsf_protect_t orig = vsf_protect_int();
        pkt_len = __vhci_ring_pop_pkt(&__vhci.rx_ring.state, __vhci.rx_ring.buf,
                                      sizeof(__vhci.rx_ring.buf), rx_pkt,
                                      2U, __VSF_BTSTACK_ESP32_VHCI_RX_MAX_SIZE, &empty);
        if (empty) {
            __vhci.rx_evt_posted = false;
        }
        vsf_unprotect_int(orig);

        if (pkt_len == 0U) {
            break;
        }
        if (__vhci.opened && (__vhci.packet_handler != NULL)) {
            __vhci.packet_handler(rx_pkt[0], &rx_pkt[1], (uint16_t)(pkt_len - 1U));
        }
    }
}

static void __vhci_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);

    switch (evt) {
    case __VSF_BTSTACK_ESP32_VHCI_EVT_RX:
        __vhci_drain_rx();
        break;

    case __VSF_BTSTACK_ESP32_VHCI_EVT_TX_CHECK: {
        // Drain any controller responses already queued before notifying TX-done
        __vhci_drain_rx();

        bool emit_sent = false;
        vsf_protect_t orig = vsf_protect_int();
        __vhci.tx_evt_posted = false;
        if (__vhci.opened && __vhci.tx_sending && esp_vhci_host_check_send_available()) {
            __vhci.tx_sending = false;
            emit_sent = true;
        }
        vsf_unprotect_int(orig);

        if (emit_sent && __vhci.opened && (__vhci.packet_handler != NULL)) {
            static const uint8_t sent_evt[] = { HCI_EVENT_TRANSPORT_PACKET_SENT, 0 };
            __vhci.packet_handler(HCI_EVENT_PACKET, (uint8_t *)sent_evt, sizeof(sent_evt));
        }
        break;
    }
    default:
        break;
    }
}

static void __hci_transport_esp32_vhci_init(const void *transport_config)
{
    VSF_UNUSED_PARAM(transport_config);
    if (!__vhci.eda_started) {
        __vhci.eda.fn.evthandler = __vhci_evthandler;
        vsf_eda_init(&__vhci.eda, VSF_BTSTACK_CFG_PRIORITY);
        __vhci.eda_started = true;
    }
}

static int __hci_transport_esp32_vhci_open(void)
{
    if (!__vhci.eda_started) {
        __hci_transport_esp32_vhci_init(NULL);
    }

    if (__vhci_ensure_controller_enabled() != ESP_OK) {
        return -1;
    }

    vsf_protect_t orig = vsf_protect_int();
    memset(&__vhci.rx_ring, 0, sizeof(__vhci.rx_ring));
    __vhci.tx_sending = false;
    __vhci.rx_evt_posted = false;
    __vhci.tx_evt_posted = false;
    __vhci.opened = true;
    vsf_unprotect_int(orig);

    if (esp_vhci_host_register_callback(&__vhci_callbacks) != ESP_OK) {
        __vhci.opened = false;
        return -1;
    }
    return 0;
}

static int __hci_transport_esp32_vhci_close(void)
{
    vsf_protect_t orig = vsf_protect_int();
    __vhci.opened = false;
    __vhci.tx_sending = false;
    __vhci.packet_handler = NULL;
    memset(&__vhci.rx_ring, 0, sizeof(__vhci.rx_ring));
    vsf_unprotect_int(orig);
    return 0;
}

static void __hci_transport_esp32_vhci_register_packet_handler(void (*handler)(uint8_t packet_type, uint8_t *packet,
                                                                               uint16_t size))
{
    __vhci.packet_handler = handler;
}

static int __hci_transport_esp32_vhci_can_send_packet_now(uint8_t packet_type)
{
    VSF_UNUSED_PARAM(packet_type);
    return __vhci.opened && !__vhci.tx_sending && esp_vhci_host_check_send_available();
}

static int __hci_transport_esp32_vhci_send_packet(uint8_t packet_type, uint8_t *packet, int size)
{
    if (!__vhci.opened || __vhci.tx_sending || (packet == NULL) || (size <= 0) ||
        ((uint32_t)(1 + size) > sizeof(__vhci.tx_pkt))) {
        return -1;
    }
    if (!esp_vhci_host_check_send_available()) {
        return -1;
    }

    __vhci.tx_pkt[0] = packet_type;
    memcpy(&__vhci.tx_pkt[1], packet, (size_t)size);

    vsf_protect_t orig = vsf_protect_int();
    __vhci.tx_sending = true;
    vsf_unprotect_int(orig);

    esp_vhci_host_send_packet(__vhci.tx_pkt, (uint16_t)(1 + size));

    orig = vsf_protect_int();
    bool post_now = !__vhci.tx_evt_posted;
    if (post_now) {
        __vhci.tx_evt_posted = true;
    }
    vsf_unprotect_int(orig);

    if (post_now) {
        (void)vsf_eda_post_evt(&__vhci.eda, __VSF_BTSTACK_ESP32_VHCI_EVT_TX_CHECK);
    }
    return 0;
}

static const hci_transport_t __hci_transport_esp32_vhci = {
    .name = "ESP32_VHCI_VSF",
    .init = __hci_transport_esp32_vhci_init,
    .open = __hci_transport_esp32_vhci_open,
    .close = __hci_transport_esp32_vhci_close,
    .register_packet_handler = __hci_transport_esp32_vhci_register_packet_handler,
    .can_send_packet_now = __hci_transport_esp32_vhci_can_send_packet_now,
    .send_packet = __hci_transport_esp32_vhci_send_packet,
};

const hci_transport_t *hci_transport_esp32_vhci_instance(void)
{
    return &__hci_transport_esp32_vhci;
}

#endif  // VSF_USE_BTSTACK && __ESP32__
