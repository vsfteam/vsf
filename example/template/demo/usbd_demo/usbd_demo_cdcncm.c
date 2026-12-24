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

#define __VSF_NETDRV_CLASS_INHERIT_NETIF__
#include "vsf.h"

#if     VSF_USE_USB_DEVICE == ENABLED                                           \
    &&  VSF_USBD_USE_CDCNCM == ENABLED                                          \
    &&  VSF_USE_TCPIP == ENABLED                                                \
    &&  APP_USE_USBD_DEMO == ENABLED                                            \
    &&  APP_USE_USBD_CDC_NCM_DEMO == ENABLED

#include "../common/usrapp_common.h"

#include <string.h>

/*============================ MACROS ========================================*/

#ifndef USRAPP_CFG_USBD_SPEED
#   define USRAPP_CFG_USBD_SPEED            USB_DC_SPEED_HIGH
#endif
#ifndef USRAPP_CFG_USBD_DEV
#   define USRAPP_CFG_USBD_DEV              VSF_USB_DC0
#endif
#ifndef APP_CFG_USBD_MAC_STR
#   define APP_CFG_USBD_MAC_STR             u"025653460001"
#endif

#ifndef VSF_CDC_NCM_WIFI_SSID
#   ifdef APP_CFG_WIFI_SSID
#       define VSF_CDC_NCM_WIFI_SSID        APP_CFG_WIFI_SSID
#   else
#       define VSF_CDC_NCM_WIFI_SSID        ""
#   endif
#endif
#ifndef VSF_CDC_NCM_WIFI_PASSWORD
#   ifdef APP_CFG_WIFI_PASSWORD
#       define VSF_CDC_NCM_WIFI_PASSWORD    APP_CFG_WIFI_PASSWORD
#   else
#       define VSF_CDC_NCM_WIFI_PASSWORD    ""
#   endif
#endif

#if USRAPP_CFG_USBD_SPEED == USB_DC_SPEED_HIGH
#   define __APP_CFG_NCM_BULK_EP_SIZE       512
#else
#   define __APP_CFG_NCM_BULK_EP_SIZE       64
#endif

#define __L2_BRIDGE_PORT_NUM                2u
#define __L2_BRIDGE_QUEUE_LEN               16u
#define __L2_BRIDGE_POOL_SIZE               24u
#define __L2_BRIDGE_FRAME_CAP               1536u
#define __L2_ETH_TYPE_ARP                   0x0806u
#define __L2_ETH_TYPE_IPV4                  0x0800u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct l2_netbuf_t {
    uint16_t buf_size;
    uint16_t frame_len;
    bool     in_use;
    uint8_t  data[__L2_BRIDGE_FRAME_CAP];
} l2_netbuf_t;

typedef struct l2_bridge_port_t l2_bridge_port_t;

struct l2_bridge_port_t {
    vk_netdrv_t       *netdrv;
    l2_bridge_port_t  *peer;
    l2_netbuf_t       *tx_queue[__L2_BRIDGE_QUEUE_LEN];
    uint8_t            tx_head;
    uint8_t            tx_tail;
    vsf_eda_t          tx_eda;
    bool               eda_started;
    bool               inited;
    bool               connected;
    bool               in_sync_output;
};

typedef struct l2_bridge_ctx_t {
    l2_bridge_port_t   ports[__L2_BRIDGE_PORT_NUM];
    l2_netbuf_t        pkt_pool[__L2_BRIDGE_POOL_SIZE];
} l2_bridge_ctx_t;

/*============================ PROTOTYPES ====================================*/

static void __bridge_tx_eda_handler(vsf_eda_t *eda, vsf_evt_t evt);
static vsf_err_t __bridge_adapter_on_connect(void *netif);
static void __bridge_adapter_on_disconnect(void *netif);
static void __bridge_adapter_on_netbuf_outputted(void *netif, void *netbuf);
static void __bridge_adapter_on_netlink_outputted(void *netif, vsf_err_t err);
static void __bridge_adapter_on_inputted(void *netif, void *netbuf, uint_fast32_t size);
static void * __bridge_adapter_alloc_buf(void *netif, uint_fast32_t len);
static void __bridge_adapter_free_buf(void *netbuf);
static void * __bridge_adapter_read_buf(void *netbuf, vsf_mem_t *mem);
static uint8_t * __bridge_adapter_header(void *netbuf, int32_t len);
static vk_netdrv_feature_t __bridge_adapter_feature(void);

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/

describe_usbd(__user_usbd_cdcncm, APP_CFG_USBD_VID, APP_CFG_USBD_PID, USRAPP_CFG_USBD_SPEED)
    usbd_func(__user_usbd_cdcncm,
        usbd_cdc_ncm_func(__user_usbd_cdcncm,
            0,
            u"VSF-CDC-NCM",
            0,
            0,
            1, 2, 2,
            __APP_CFG_NCM_BULK_EP_SIZE,
            16,
            5, APP_CFG_USBD_MAC_STR,
            (14 + 1500)
        )
    )

    usbd_common_desc_iad(__user_usbd_cdcncm,
        u"VSF-USBD-CDCNCM", u"SimonQian", u"1.0.0",
        64,
        USB_DESC_CDC_NCM_IAD_LEN,
        USB_CDC_NCM_IFS_NUM,
        USB_CONFIG_ATT_WAKEUP, 100,
        usbd_cdc_ncm_desc_iad(__user_usbd_cdcncm, 0)
    )

    usbd_std_desc_table(__user_usbd_cdcncm,
        usbd_cdc_ncm_desc_table(__user_usbd_cdcncm, 0)
    )

    usbd_ifs(__user_usbd_cdcncm,
        usbd_cdc_ncm_ifs(__user_usbd_cdcncm, 0)
    )
end_describe_usbd(__user_usbd_cdcncm, USRAPP_CFG_USBD_DEV)

static l2_bridge_ctx_t __s_bridge;

static const vk_netdrv_adapter_op_t __s_bridge_netdrv_adapter_op = {
    .on_connect           = __bridge_adapter_on_connect,
    .on_disconnect        = __bridge_adapter_on_disconnect,
    .on_netbuf_outputted  = __bridge_adapter_on_netbuf_outputted,
    .on_netlink_outputted = __bridge_adapter_on_netlink_outputted,
    .on_inputted          = __bridge_adapter_on_inputted,
    .alloc_buf            = __bridge_adapter_alloc_buf,
    .free_buf             = __bridge_adapter_free_buf,
    .read_buf             = __bridge_adapter_read_buf,
    .header               = __bridge_adapter_header,
    .feature              = __bridge_adapter_feature,
    .thread               = NULL,
};

/*============================ IMPLEMENTATION ================================*/

static inline uint16_t __get_be16(const uint8_t *p)
{
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static inline void __put_be16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)((v >> 8) & 0xFFu);
    p[1] = (uint8_t)(v & 0xFFu);
}

static l2_netbuf_t * __pkt_alloc(uint16_t len)
{
    if (len > __L2_BRIDGE_FRAME_CAP) {
        return NULL;
    }

    vsf_protect_t orig = vsf_protect_sched();
    for (uint_fast8_t i = 0; i < __L2_BRIDGE_POOL_SIZE; i++) {
        l2_netbuf_t *pkt = &__s_bridge.pkt_pool[i];
        if (!pkt->in_use) {
            pkt->in_use    = true;
            pkt->buf_size  = len;
            pkt->frame_len = 0u;
            vsf_unprotect_sched(orig);
            return pkt;
        }
    }
    vsf_unprotect_sched(orig);
    return NULL;
}

static void __pkt_free(l2_netbuf_t *pkt)
{
    if (NULL == pkt) {
        return;
    }
    vsf_protect_t orig = vsf_protect_sched();
    pkt->in_use = false;
    vsf_unprotect_sched(orig);
}

static void __port_flush_queue(l2_bridge_port_t *port)
{
    while (true) {
        vsf_protect_t orig = vsf_protect_sched();
        if (port->tx_head == port->tx_tail) {
            vsf_unprotect_sched(orig);
            break;
        }
        l2_netbuf_t *pkt = port->tx_queue[port->tx_head];
        port->tx_queue[port->tx_head] = NULL;
        port->tx_head = (uint8_t)((port->tx_head + 1u) % __L2_BRIDGE_QUEUE_LEN);
        vsf_unprotect_sched(orig);
        __pkt_free(pkt);
    }
}

static bool __port_tx_empty(l2_bridge_port_t *port)
{
    vsf_protect_t orig = vsf_protect_sched();
    bool empty = (port->tx_head == port->tx_tail);
    vsf_unprotect_sched(orig);
    return empty;
}

static void __udp4_checksum_adjust_mac(uint8_t *udp_csum,
                                       const uint8_t old_mac[6],
                                       const uint8_t new_mac[6])
{
    uint16_t cur = __get_be16(udp_csum);
    if (0u == cur) {
        return;
    }

    uint32_t sum = (uint16_t)(~cur);
    for (uint_fast8_t i = 0; i < 6; i += 2) {
        sum += (uint16_t)(~__get_be16(&old_mac[i]));
        sum += __get_be16(&new_mac[i]);
    }
    while (sum >> 16) {
        sum = (sum & 0xFFFFu) + (sum >> 16);
    }
    uint16_t updated = (uint16_t)(~sum);
    __put_be16(udp_csum, (0u == updated) ? 0xFFFFu : updated);
}

/* Rewrites L2 SA/DA, ARP SHA/THA, and DHCP chaddr if the bridged netdrvs differ in MAC. */
static void __bridge_translate_mac(uint8_t *frame, uint16_t len,
                                   const uint8_t src_mac[6],
                                   const uint8_t dst_mac[6])
{
    if (len < TCPIP_ETH_HEADSIZE) {
        return;
    }

    if (memcmp(&frame[0], src_mac, 6) == 0) {
        memcpy(&frame[0], dst_mac, 6);
    }
    if (memcmp(&frame[6], src_mac, 6) == 0) {
        memcpy(&frame[6], dst_mac, 6);
    }

    uint16_t eth_type = __get_be16(&frame[12]);
    if ((__L2_ETH_TYPE_ARP == eth_type) && (len >= (TCPIP_ETH_HEADSIZE + 28u))) {
        uint8_t *arp = &frame[TCPIP_ETH_HEADSIZE];
        if ((__get_be16(&arp[0]) == 1u) && (__get_be16(&arp[2]) == __L2_ETH_TYPE_IPV4) &&
            (arp[4] == 6u) && (arp[5] == 4u)) {
            if (memcmp(&arp[8], src_mac, 6) == 0) {
                memcpy(&arp[8], dst_mac, 6);
            }
            if (memcmp(&arp[18], src_mac, 6) == 0) {
                memcpy(&arp[18], dst_mac, 6);
            }
        }
    } else if ((__L2_ETH_TYPE_IPV4 == eth_type) && (len >= (TCPIP_ETH_HEADSIZE + 28u))) {
        const uint8_t *ip = &frame[TCPIP_ETH_HEADSIZE];
        uint16_t ihl = (uint16_t)((ip[0] & 0x0Fu) * 4u);
        if ((ihl >= 20u) && (ip[9] == 17u) &&
            ((uint32_t)TCPIP_ETH_HEADSIZE + ihl + 8u + 34u <= len)) {
            uint8_t *udp = &frame[TCPIP_ETH_HEADSIZE + ihl];
            uint16_t sport = __get_be16(&udp[0]);
            uint16_t dport = __get_be16(&udp[2]);
            if (((sport == 68u) && (dport == 67u)) || ((sport == 67u) && (dport == 68u))) {
                uint8_t *bootp = &udp[8];
                if ((bootp[1] == 1u) && (bootp[2] == 6u) &&
                    (memcmp(&bootp[28], src_mac, 6) == 0)) {
                    memcpy(&bootp[28], dst_mac, 6);
                    __udp4_checksum_adjust_mac(&udp[6], src_mac, dst_mac);
                }
            }
        }
    }
}

static void __bridge_tx_eda_handler(vsf_eda_t *eda, vsf_evt_t evt)
{
    l2_bridge_port_t *port = vsf_container_of(eda, l2_bridge_port_t, tx_eda);

    switch (evt) {
    case VSF_EVT_INIT:
    case VSF_EVT_USER:
        while (port->connected && (port->netdrv != NULL)) {
            void *slot = vk_netdrv_can_output(port->netdrv);
            if (NULL == slot) {
                break;
            }

            vsf_protect_t orig = vsf_protect_sched();
            if (port->tx_head == port->tx_tail) {
                vsf_unprotect_sched(orig);
                break;
            }
            l2_netbuf_t *pkt = port->tx_queue[port->tx_head];
            port->tx_queue[port->tx_head] = NULL;
            port->tx_head = (uint8_t)((port->tx_head + 1u) % __L2_BRIDGE_QUEUE_LEN);
            vsf_unprotect_sched(orig);

            if (NULL == pkt) {
                continue;
            }

            pkt->buf_size = pkt->frame_len;
            port->in_sync_output = true;
            (void)vk_netdrv_output(port->netdrv, slot, pkt);
            port->in_sync_output = false;
        }
        break;
    default:
        break;
    }
}

static vsf_err_t __bridge_adapter_on_connect(void *netif)
{
    l2_bridge_port_t *port = (l2_bridge_port_t *)netif;
    if ((NULL == port) || (NULL == port->netdrv)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (!port->inited) {
        vsf_err_t err = vk_netdrv_init(port->netdrv);
        if (err != VSF_ERR_NONE) {
            return err;
        }
        port->inited = true;
    }
    port->connected = true;
    return VSF_ERR_NONE;
}

static void __bridge_adapter_on_disconnect(void *netif)
{
    l2_bridge_port_t *port = (l2_bridge_port_t *)netif;
    if (NULL == port) {
        return;
    }
    port->connected = false;
    __port_flush_queue(port);
}

static void __bridge_adapter_on_netbuf_outputted(void *netif, void *netbuf)
{
    VSF_UNUSED_PARAM(netif);
    __pkt_free((l2_netbuf_t *)netbuf);
}

static void __bridge_adapter_on_netlink_outputted(void *netif, vsf_err_t err)
{
    VSF_UNUSED_PARAM(err);
    l2_bridge_port_t *port = (l2_bridge_port_t *)netif;
    if ((port != NULL) && !port->in_sync_output && port->connected && !__port_tx_empty(port)) {
        vsf_eda_post_evt(&port->tx_eda, VSF_EVT_USER);
    }
}

static void __bridge_adapter_on_inputted(void *netif, void *netbuf, uint_fast32_t size)
{
    l2_bridge_port_t *src = (l2_bridge_port_t *)netif;
    l2_netbuf_t *pkt = (l2_netbuf_t *)netbuf;
    if (NULL == pkt) {
        return;
    }

    l2_bridge_port_t *dst = (src != NULL) ? src->peer : NULL;
    if ((NULL == dst) || !dst->connected || (NULL == dst->netdrv) ||
        (size < TCPIP_ETH_HEADSIZE) || (size > __L2_BRIDGE_FRAME_CAP)) {
        __pkt_free(pkt);
        return;
    }

    pkt->frame_len = (uint16_t)size;
    if ((src->netdrv->macaddr.size == TCPIP_ETH_ADDRLEN) &&
        (dst->netdrv->macaddr.size == TCPIP_ETH_ADDRLEN) &&
        (memcmp(src->netdrv->macaddr.addr_buf, dst->netdrv->macaddr.addr_buf, TCPIP_ETH_ADDRLEN) != 0)) {
        __bridge_translate_mac(pkt->data, pkt->frame_len,
                               src->netdrv->macaddr.addr_buf,
                               dst->netdrv->macaddr.addr_buf);
    }

    vsf_protect_t orig = vsf_protect_sched();
    uint8_t next_tail = (uint8_t)((dst->tx_tail + 1u) % __L2_BRIDGE_QUEUE_LEN);
    if (next_tail == dst->tx_head) {
        vsf_unprotect_sched(orig);
        __pkt_free(pkt);
        return;
    }
    dst->tx_queue[dst->tx_tail] = pkt;
    dst->tx_tail = next_tail;
    vsf_unprotect_sched(orig);

    vsf_eda_post_evt(&dst->tx_eda, VSF_EVT_USER);
}

static void * __bridge_adapter_alloc_buf(void *netif, uint_fast32_t len)
{
    VSF_UNUSED_PARAM(netif);
    return __pkt_alloc((uint16_t)len);
}

static void __bridge_adapter_free_buf(void *netbuf)
{
    __pkt_free((l2_netbuf_t *)netbuf);
}

static void * __bridge_adapter_read_buf(void *netbuf, vsf_mem_t *mem)
{
    l2_netbuf_t *pkt = (l2_netbuf_t *)netbuf;
    if ((NULL == pkt) || (NULL == mem)) {
        return NULL;
    }
    mem->buffer = pkt->data;
    mem->size   = pkt->buf_size;
    return NULL;
}

static uint8_t * __bridge_adapter_header(void *netbuf, int32_t len)
{
    VSF_UNUSED_PARAM(len);
    l2_netbuf_t *pkt = (l2_netbuf_t *)netbuf;
    return (pkt != NULL) ? pkt->data : NULL;
}

static vk_netdrv_feature_t __bridge_adapter_feature(void)
{
    return (vk_netdrv_feature_t)0;
}

static l2_bridge_port_t * __find_or_alloc_port(vk_netdrv_t *netdrv)
{
    for (uint_fast8_t i = 0; i < __L2_BRIDGE_PORT_NUM; i++) {
        if (__s_bridge.ports[i].netdrv == netdrv) {
            return &__s_bridge.ports[i];
        }
    }
    for (uint_fast8_t i = 0; i < __L2_BRIDGE_PORT_NUM; i++) {
        if (NULL == __s_bridge.ports[i].netdrv) {
            l2_bridge_port_t *port = &__s_bridge.ports[i];
            port->netdrv    = netdrv;
            port->peer      = &__s_bridge.ports[1u - i];
            port->tx_head   = 0u;
            port->tx_tail   = 0u;
            port->inited    = false;
            port->connected = false;
            return port;
        }
    }
    return NULL;
}

void vsf_pnp_on_netdrv_new(vk_netdrv_t *netdrv)
{
    l2_bridge_port_t *port = __find_or_alloc_port(netdrv);
    if (NULL == port) {
        vsf_trace_error("bridge: no free netdrv port slot" VSF_TRACE_CFG_LINEEND);
        return;
    }

    netdrv->adapter.netif = port;
    netdrv->adapter.op    = &__s_bridge_netdrv_adapter_op;

    if (!port->eda_started) {
        const vsf_eda_cfg_t cfg = {
            .fn.evthandler = __bridge_tx_eda_handler,
            .priority      = vsf_prio_0,
        };
        vsf_err_t err = vsf_eda_start(&port->tx_eda, (vsf_eda_cfg_t *)&cfg);
        VSF_ASSERT(VSF_ERR_NONE == err);
        port->eda_started = true;
    }
}

void vsf_pnp_on_netdrv_del(vk_netdrv_t *netdrv)
{
    for (uint_fast8_t i = 0; i < __L2_BRIDGE_PORT_NUM; i++) {
        l2_bridge_port_t *port = &__s_bridge.ports[i];
        if (port->netdrv == netdrv) {
            port->connected = false;
            port->inited    = false;
            __port_flush_queue(port);
            port->netdrv = NULL;
            break;
        }
    }
}

void vsf_pnp_on_netdrv_prepare(vk_netdrv_t *netdrv)
{
    if (NULL == netdrv->adapter.op) {
        vsf_pnp_on_netdrv_new(netdrv);
    }
}

void vsf_pnp_on_netdrv_connected(vk_netdrv_t *netdrv)
{
    l2_bridge_port_t *port = (l2_bridge_port_t *)vk_netdrv_get_netif(netdrv);
    if (port != NULL) {
        vsf_trace_info("bridge: netdrv connected (mac=%02x:%02x:%02x:%02x:%02x:%02x)" VSF_TRACE_CFG_LINEEND,
                       netdrv->macaddr.addr_buf[0], netdrv->macaddr.addr_buf[1],
                       netdrv->macaddr.addr_buf[2], netdrv->macaddr.addr_buf[3],
                       netdrv->macaddr.addr_buf[4], netdrv->macaddr.addr_buf[5]);
        if (!__port_tx_empty(port)) {
            vsf_eda_post_evt(&port->tx_eda, VSF_EVT_USER);
        }
    }
}

void vsf_pnp_on_netdrv_disconnect(vk_netdrv_t *netdrv)
{
    VSF_UNUSED_PARAM(netdrv);
    vsf_trace_info("bridge: netdrv disconnected" VSF_TRACE_CFG_LINEEND);
}

#if VSF_USE_WIFI == ENABLED
void vsf_wifi_on_new(vsf_wifi_t *wifi)
{
    vsf_trace_info("wifi: device attached (%s)" VSF_TRACE_CFG_LINEEND, vsf_wifi_get_chip_name(wifi));
}

void vsf_wifi_on_ready(vsf_wifi_t *wifi)
{
    const char *ssid = VSF_CDC_NCM_WIFI_SSID;
    const char *pass = VSF_CDC_NCM_WIFI_PASSWORD;
    size_t ssid_len = strlen(ssid);
    size_t pass_len = strlen(pass);

    if (0u == ssid_len) {
        vsf_trace_info("wifi: ready (no SSID configured)" VSF_TRACE_CFG_LINEEND);
        return;
    }

    vsf_wifi_auth_cfg_t auth = { 0 };
    if (pass_len > 0u) {
        auth.auth_mode       = WIFI_AUTH_WPA2_PSK;
        auth.pairwise_cipher = WIFI_CIPHER_CCMP;
        auth.group_cipher    = WIFI_CIPHER_CCMP;
        auth.psk_len         = (uint8_t)vsf_min(pass_len, sizeof(auth.psk));
        memcpy(auth.psk, pass, auth.psk_len);
    } else {
        auth.auth_mode       = WIFI_AUTH_OPEN;
        auth.pairwise_cipher = WIFI_CIPHER_NONE;
        auth.group_cipher    = WIFI_CIPHER_NONE;
    }
    (void)vsf_wifi_set_auth_mode(wifi, &auth);

    static const uint8_t wildcard_bssid[6] = { 0 };
    vsf_err_t err = vsf_wifi_connect(wifi, wildcard_bssid, (const uint8_t *)ssid, (uint8_t)ssid_len, 1);
    vsf_trace_info("wifi: connecting to \"%s\" (err=%d)" VSF_TRACE_CFG_LINEEND, ssid, (int)err);
}

void vsf_wifi_on_link_up(vsf_wifi_t *wifi, const vsf_wifi_link_info_t *info)
{
    VSF_UNUSED_PARAM(wifi);
    vsf_trace_info("wifi: link up (ch=%u, bssid=%02x:%02x:%02x:%02x:%02x:%02x)" VSF_TRACE_CFG_LINEEND,
                   (unsigned)info->channel,
                   info->bssid[0], info->bssid[1], info->bssid[2],
                   info->bssid[3], info->bssid[4], info->bssid[5]);
}

void vsf_wifi_on_link_down(vsf_wifi_t *wifi, uint8_t reason)
{
    VSF_UNUSED_PARAM(wifi);
    vsf_trace_info("wifi: link down (reason=%u)" VSF_TRACE_CFG_LINEEND, (unsigned)reason);
}
#endif

#if APP_USE_LINUX_DEMO == ENABLED
int usbd_cdcncm_main(int argc, char *argv[])
{
    VSF_UNUSED_PARAM(argc);
    VSF_UNUSED_PARAM(argv);
#else
int VSF_USER_ENTRY(void)
{
#   if VSF_USE_TRACE == ENABLED
#       if VSF_HAL_USE_DEBUG_STREAM == ENABLED && VSF_USE_SIMPLE_STREAM == ENABLED
    extern vsf_stream_t VSF_DEBUG_STREAM_TX;
#       endif
    vsf_start_trace();
#       if USRAPP_CFG_STDIO_EN == ENABLED
    vsf_stdio_init();
#       endif
#   endif
#endif

    vk_usbd_init(&__user_usbd_cdcncm);
    vk_usbd_connect(&__user_usbd_cdcncm);
    return 0;
}

#endif
