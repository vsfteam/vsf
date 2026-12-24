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

#include "component/usb/vsf_usb_cfg.h"

#if VSF_USE_USB_DEVICE == ENABLED && VSF_USBD_USE_CDCNCM == ENABLED && VSF_USBD_CFG_RAW_MODE != ENABLED

#define __VSF_USBD_CLASS_INHERIT__
#define __VSF_USBD_CDC_CLASS_INHERIT__
#define __VSF_USBD_CDCNCM_CLASS_IMPLEMENT
#if VSF_USE_TCPIP == ENABLED
#   define __VSF_NETDRV_CLASS_INHERIT_NETLINK__
#endif

#include "kernel/vsf_kernel.h"
#include "../../vsf_usbd.h"
#include "./vsf_usbd_CDCNCM.h"

/*============================ MACROS ========================================*/

#define __VSF_USBD_CDCNCM_NOTIFY_IDLE       0u
#define __VSF_USBD_CDCNCM_NOTIFY_SPEED      1u
#define __VSF_USBD_CDCNCM_NOTIFY_CONN       2u

#define __VSF_USBD_CDCNCM_LINK_SPEED_BPS    (100u * 1000u * 1000u)

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct __vk_usbd_cdcncm_tx_hdr16_t __vk_usbd_cdcncm_tx_hdr16_t;
struct __vk_usbd_cdcncm_tx_hdr16_t {
    usb_cdcncm_nth16_t nth;
    usb_cdcncm_ndp16_t ndp;
    usb_cdcncm_dpe16_t datagram;
    usb_cdcncm_dpe16_t terminator;
    uint8_t padding[4];
} VSF_CAL_PACKED;

typedef struct __vk_usbd_cdcncm_tx_hdr32_t __vk_usbd_cdcncm_tx_hdr32_t;
struct __vk_usbd_cdcncm_tx_hdr32_t {
    usb_cdcncm_nth32_t nth;
    usb_cdcncm_ndp32_t ndp;
    usb_cdcncm_dpe32_t datagram;
    usb_cdcncm_dpe32_t terminator;
} VSF_CAL_PACKED;

typedef struct __vk_usbd_cdcncm_nth_info_t {
    uint32_t block_len;
    uint32_t ndp_idx;
    bool valid;
} __vk_usbd_cdcncm_nth_info_t;

typedef struct __vk_usbd_cdcncm_ndp_info_t {
    uint32_t next_ndp_idx;
    uint16_t ndp_len;
    bool valid;
} __vk_usbd_cdcncm_ndp_info_t;

typedef struct __vk_usbd_cdcncm_dpe_info_t {
    uint32_t dg_idx;
    uint32_t dg_len;
} __vk_usbd_cdcncm_dpe_info_t;

/*============================ PROTOTYPES ====================================*/

static vsf_err_t __vk_usbd_cdcncm_control_init(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs);
static vsf_err_t __vk_usbd_cdcncm_control_fini(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs);
static vsf_err_t __vk_usbd_cdcncm_control_request_prepare(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs);
static vsf_err_t __vk_usbd_cdcncm_control_request_process(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs);

static vsf_err_t __vk_usbd_cdcncm_data_init(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs);
static vsf_err_t __vk_usbd_cdcncm_data_fini(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs);
static vsf_err_t __vk_usbd_cdcncm_data_request_prepare(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs);
static vsf_err_t __vk_usbd_cdcncm_data_request_process(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs);

static void __vk_usbd_cdcncm_arm_rx(vk_usbd_cdcncm_t *ncm);
static void __vk_usbd_cdcncm_send_notify_speed(vk_usbd_cdcncm_t *ncm);
static void __vk_usbd_cdcncm_send_notify_connection(vk_usbd_cdcncm_t *ncm);

#if VSF_USE_TCPIP == ENABLED
static vsf_err_t __vk_usbd_cdcncm_netlink_init(vk_netdrv_t *netdrv);
static vsf_err_t __vk_usbd_cdcncm_netlink_fini(vk_netdrv_t *netdrv);
static void * __vk_usbd_cdcncm_netlink_can_output(vk_netdrv_t *netdrv);
static vsf_err_t __vk_usbd_cdcncm_netlink_output(vk_netdrv_t *netdrv, void *slot, void *netbuf);
#endif

/*============================ GLOBAL VARIABLES ==============================*/

const vk_usbd_class_op_t vk_usbd_cdcncm_control = {
    .init               = __vk_usbd_cdcncm_control_init,
    .fini               = __vk_usbd_cdcncm_control_fini,
    .request_prepare    = __vk_usbd_cdcncm_control_request_prepare,
    .request_process    = __vk_usbd_cdcncm_control_request_process,
};

const vk_usbd_class_op_t vk_usbd_cdcncm_data = {
    .init               = __vk_usbd_cdcncm_data_init,
    .fini               = __vk_usbd_cdcncm_data_fini,
    .request_prepare    = __vk_usbd_cdcncm_data_request_prepare,
    .request_process    = __vk_usbd_cdcncm_data_request_process,
};

/*============================ LOCAL VARIABLES ===============================*/

static const usb_cdcncm_ntb_param_t __vsf_usbd_cdcncm_ntb_param = {
    .wLength                = __constant_cpu_to_le16(sizeof(usb_cdcncm_ntb_param_t)),
#if VSF_USBD_CDCNCM_SUPPORT_NTB32 == ENABLED
    .bmNtbFormatsSupported  = __constant_cpu_to_le16(USB_CDCNCM_NTB_PARAM_NTB16 | USB_CDCNCM_NTB_PARAM_NTB32),
#else
    .bmNtbFormatsSupported  = __constant_cpu_to_le16(USB_CDCNCM_NTB_PARAM_NTB16),
#endif
    .dwNtbInMaxSize         = __constant_cpu_to_le32(VSF_USBD_CDCNCM_CFG_MAX_NTB_IN_SIZE),
    .wNdpInDivisor          = __constant_cpu_to_le16(4),
    .wNdpInAlignment        = __constant_cpu_to_le16(4),
    .dwNtbOutMaxSize        = __constant_cpu_to_le32(VSF_USBD_CDCNCM_CFG_MAX_NTB_OUT_SIZE),
    .wNdpOutDivisor         = __constant_cpu_to_le16(4),
    .wNdpOutAlignment       = __constant_cpu_to_le16(4),
    .wNtbOutMaxDatagrams    = __constant_cpu_to_le16(VSF_USBD_CDCNCM_CFG_MAX_DATAGRAMS_PER_NDP),
};

#if VSF_USE_TCPIP == ENABLED
static const struct vk_netlink_op_t __vk_usbd_cdcncm_netlink_op = {
    .init       = __vk_usbd_cdcncm_netlink_init,
    .fini       = __vk_usbd_cdcncm_netlink_fini,
    .can_output = __vk_usbd_cdcncm_netlink_can_output,
    .output     = __vk_usbd_cdcncm_netlink_output,
};
#endif

/*============================ IMPLEMENTATION ================================*/

const usb_cdcncm_ntb_param_t * vk_usbd_cdcncm_get_ntb_parameters(void)
{
    return &__vsf_usbd_cdcncm_ntb_param;
}

static bool __vk_usbd_cdcncm_is_ntb32_enabled(bool is_ntb32)
{
#if VSF_USBD_CDCNCM_SUPPORT_NTB32 == ENABLED
    return is_ntb32;
#else
    VSF_UNUSED_PARAM(is_ntb32);
    return false;
#endif
}

static __vk_usbd_cdcncm_nth_info_t __vk_usbd_cdcncm_parse_nth(
    const uint8_t *buf, uint32_t rx_len, bool is_ntb32)
{
    __vk_usbd_cdcncm_nth_info_t info = { 0 };
    uint32_t sig;
    uint16_t hdr_len;
    uint32_t block_len;
    uint32_t ndp_idx;
    uint32_t expected_sig;
    uint32_t nth_len;

    if (is_ntb32) {
        nth_len = (uint32_t)sizeof(usb_cdcncm_nth32_t);
        expected_sig = USB_CDCNCM_NTH32_SIG;
        if (rx_len < nth_len) {
            return info;
        }
        const usb_cdcncm_nth32_t *nth = (const usb_cdcncm_nth32_t *)buf;
        sig       = le32_to_cpu(nth->dwSignature);
        hdr_len   = le16_to_cpu(nth->wHeaderLength);
        block_len = le32_to_cpu(nth->dwBlockLength);
        ndp_idx   = le32_to_cpu(nth->dwNdpIndex);
    } else {
        nth_len = (uint32_t)sizeof(usb_cdcncm_nth16_t);
        expected_sig = USB_CDCNCM_NTH16_SIG;
        if (rx_len < nth_len) {
            return info;
        }
        const usb_cdcncm_nth16_t *nth = (const usb_cdcncm_nth16_t *)buf;
        sig       = le32_to_cpu(nth->dwSignature);
        hdr_len   = le16_to_cpu(nth->wHeaderLength);
        block_len = le16_to_cpu(nth->wBlockLength);
        ndp_idx   = le16_to_cpu(nth->wNdpIndex);
    }

    if ((sig != expected_sig) || (hdr_len != nth_len)) {
        return info;
    }
    if ((block_len < nth_len) || (block_len > rx_len)) {
        return info;
    }
    if (0u == ndp_idx) {
        return info;
    }

    info.block_len = block_len;
    info.ndp_idx   = ndp_idx;
    info.valid     = true;
    return info;
}

static __vk_usbd_cdcncm_ndp_info_t __vk_usbd_cdcncm_parse_ndp_hdr(
    const uint8_t *buf, uint32_t block_len, uint32_t ndp_idx,
    uint32_t min_ndp_idx, bool allow_crc, bool is_ntb32)
{
    __vk_usbd_cdcncm_ndp_info_t info = { 0 };
    uint32_t ndp_min_len = is_ntb32
        ? (uint32_t)(sizeof(usb_cdcncm_ndp32_t) + sizeof(usb_cdcncm_dpe32_t))
        : (uint32_t)(sizeof(usb_cdcncm_ndp16_t) + sizeof(usb_cdcncm_dpe16_t));
    uint32_t entry_len = is_ntb32
        ? (uint32_t)sizeof(usb_cdcncm_dpe32_t)
        : (uint32_t)sizeof(usb_cdcncm_dpe16_t);
    uint32_t ndp_sig;
    uint16_t ndp_len;
    uint32_t next_ndp;
    uint32_t sig_nocrc;
    uint32_t sig_crc;

    /* Enforce monotonic 4-byte-aligned NDP placement inside block_len */
    if ((ndp_idx < min_ndp_idx) || ((ndp_idx & 3u) != 0u)) {
        return info;
    }
    if ((ndp_idx > block_len) || ((block_len - ndp_idx) < ndp_min_len)) {
        return info;
    }

    if (is_ntb32) {
        const usb_cdcncm_ndp32_t *ndp = (const usb_cdcncm_ndp32_t *)&buf[ndp_idx];
        ndp_sig   = le32_to_cpu(ndp->dwSignature);
        ndp_len   = le16_to_cpu(ndp->wLength);
        next_ndp  = le32_to_cpu(ndp->dwNextNdpIndex);
        sig_nocrc = USB_CDCNCM_NDP32_SIG_NOCRC;
        sig_crc   = USB_CDCNCM_NDP32_SIG_CRC;
    } else {
        const usb_cdcncm_ndp16_t *ndp = (const usb_cdcncm_ndp16_t *)&buf[ndp_idx];
        ndp_sig   = le32_to_cpu(ndp->dwSignature);
        ndp_len   = le16_to_cpu(ndp->wLength);
        next_ndp  = le16_to_cpu(ndp->wNextNdpIndex);
        sig_nocrc = USB_CDCNCM_NDP16_SIG_NOCRC;
        sig_crc   = USB_CDCNCM_NDP16_SIG_CRC;
    }

    if ((ndp_sig != sig_nocrc) && (!allow_crc || (ndp_sig != sig_crc))) {
        return info;
    }
    if ((ndp_len < ndp_min_len) || ((ndp_len % entry_len) != 0u)) {
        return info;
    }
    if ((uint32_t)ndp_len > (block_len - ndp_idx)) {
        return info;
    }

    info.ndp_len      = ndp_len;
    info.next_ndp_idx = next_ndp;
    info.valid        = true;
    return info;
}

static __vk_usbd_cdcncm_dpe_info_t __vk_usbd_cdcncm_read_dpe(
    const uint8_t *entry_ptr, bool is_ntb32)
{
    __vk_usbd_cdcncm_dpe_info_t info;
    if (is_ntb32) {
        const usb_cdcncm_dpe32_t *dpe = (const usb_cdcncm_dpe32_t *)entry_ptr;
        info.dg_idx = le32_to_cpu(dpe->dwDatagramIndex);
        info.dg_len = le32_to_cpu(dpe->dwDatagramLength);
    } else {
        const usb_cdcncm_dpe16_t *dpe = (const usb_cdcncm_dpe16_t *)entry_ptr;
        info.dg_idx = le16_to_cpu(dpe->wDatagramIndex);
        info.dg_len = le16_to_cpu(dpe->wDatagramLength);
    }
    return info;
}

static bool __vk_usbd_cdcncm_validate_datagram(
    uint32_t dg_idx, uint32_t dg_len,
    uint32_t nth_len, uint32_t block_len,
    uint32_t ndp_idx, uint32_t ndp_end,
    uint16_t max_datagram_size)
{
    /* Non-terminator entry must carry both offset and length */
    if ((0u == dg_idx) || (0u == dg_len)) {
        return false;
    }

    /* Datagram must start within the NTB payload region [nth_len, block_len) */
    if ((dg_idx < nth_len) || (dg_idx >= block_len)) {
        return false;
    }

    /* Enforce Ethernet frame bounds and overflow-safe end check */
    if ((dg_len < VSF_USBD_CDCNCM_ETH_HEADSIZE) || (dg_len > max_datagram_size)) {
        return false;
    }
    if (dg_len > (block_len - dg_idx)) {
        return false;
    }

    /* Reject datagrams overlapping the current NDP table */
    if ((dg_idx < ndp_end) && ((dg_idx + dg_len) > ndp_idx)) {
        return false;
    }

    return true;
}

static vsf_err_t __vk_usbd_cdcncm_scan_ntb(
    const uint8_t *buf, uint32_t rx_len, uint16_t max_datagram_size,
    bool allow_crc, bool is_ntb32,
    vk_usbd_cdcncm_ntb16_cb_t on_datagram, void *ctx,
    uint16_t *out_datagram_count)
{
    if (out_datagram_count != NULL) {
        *out_datagram_count = 0u;
    }

    bool ntb32 = __vk_usbd_cdcncm_is_ntb32_enabled(is_ntb32);
    uint32_t nth_len = ntb32
        ? (uint32_t)sizeof(usb_cdcncm_nth32_t)
        : (uint32_t)sizeof(usb_cdcncm_nth16_t);
    uint32_t ndp_hdr_len = ntb32
        ? (uint32_t)sizeof(usb_cdcncm_ndp32_t)
        : (uint32_t)sizeof(usb_cdcncm_ndp16_t);
    uint32_t entry_len = ntb32
        ? (uint32_t)sizeof(usb_cdcncm_dpe32_t)
        : (uint32_t)sizeof(usb_cdcncm_dpe16_t);

    if ((NULL == buf) || (max_datagram_size < VSF_USBD_CDCNCM_ETH_HEADSIZE)) {
        return VSF_ERR_FAIL;
    }

    __vk_usbd_cdcncm_nth_info_t nth = __vk_usbd_cdcncm_parse_nth(buf, rx_len, ntb32);
    if (!nth.valid) {
        return VSF_ERR_FAIL;
    }

    uint32_t block_len = nth.block_len;
    uint32_t ndp_idx = nth.ndp_idx;
    uint16_t total_datagrams = 0u;
    uint16_t ndp_steps = 0u;
    uint32_t min_ndp_idx = nth_len;

    while (ndp_idx != 0u) {
        if (ndp_steps >= VSF_USBD_CDCNCM_CFG_MAX_NDPS) {
            return VSF_ERR_FAIL;
        }

        __vk_usbd_cdcncm_ndp_info_t ndp = __vk_usbd_cdcncm_parse_ndp_hdr(
            buf, block_len, ndp_idx, min_ndp_idx, allow_crc, ntb32);
        if (!ndp.valid) {
            return VSF_ERR_FAIL;
        }

        uint32_t ndp_end = ndp_idx + (uint32_t)ndp.ndp_len;
        uint32_t entry_off = ndp_idx + ndp_hdr_len;
        bool saw_terminator = false;
        uint16_t dg_in_ndp = 0u;

        while (entry_off <= (ndp_end - entry_len)) {
            __vk_usbd_cdcncm_dpe_info_t dpe = __vk_usbd_cdcncm_read_dpe(&buf[entry_off], ntb32);

            if ((0u == dpe.dg_idx) && (0u == dpe.dg_len)) {
                saw_terminator = true;
                break;
            }
            if ((dg_in_ndp >= VSF_USBD_CDCNCM_CFG_MAX_DATAGRAMS_PER_NDP) ||
                (total_datagrams >= 0xFFFFu)) {
                return VSF_ERR_FAIL;
            }
            if (!__vk_usbd_cdcncm_validate_datagram(
                    dpe.dg_idx, dpe.dg_len, nth_len, block_len,
                    ndp_idx, ndp_end, max_datagram_size)) {
                return VSF_ERR_FAIL;
            }

            if (on_datagram != NULL) {
                on_datagram(ctx, &buf[dpe.dg_idx], (uint16_t)dpe.dg_len);
            }
            total_datagrams++;
            dg_in_ndp++;
            entry_off += entry_len;
        }

        if (!saw_terminator) {
            return VSF_ERR_FAIL;
        }

        min_ndp_idx = ndp_end;
        ndp_idx = ndp.next_ndp_idx;
        ndp_steps++;
    }

    if (out_datagram_count != NULL) {
        *out_datagram_count = total_datagrams;
    }
    return VSF_ERR_NONE;
}

static vsf_err_t __vk_usbd_cdcncm_parse_ntb(
    const uint8_t *buf, uint32_t rx_len, uint16_t max_datagram_size,
    bool allow_crc, bool is_ntb32,
    vk_usbd_cdcncm_ntb16_cb_t on_datagram, void *ctx,
    uint16_t *out_datagram_count)
{
    vsf_err_t err = __vk_usbd_cdcncm_scan_ntb(
        buf, rx_len, max_datagram_size, allow_crc, is_ntb32,
        NULL, NULL, out_datagram_count);
    if ((err != VSF_ERR_NONE) || (NULL == on_datagram)) {
        return err;
    }
    return __vk_usbd_cdcncm_scan_ntb(
        buf, rx_len, max_datagram_size, allow_crc, is_ntb32,
        on_datagram, ctx, NULL);
}

vsf_err_t vk_usbd_cdcncm_validate_ntb16(
    const uint8_t *buf, uint32_t rx_len, uint16_t max_datagram_size,
    bool allow_crc, uint16_t *out_datagram_count)
{
    return __vk_usbd_cdcncm_scan_ntb(
        buf, rx_len, max_datagram_size, allow_crc, false,
        NULL, NULL, out_datagram_count);
}

vsf_err_t vk_usbd_cdcncm_parse_ntb16(
    const uint8_t *buf, uint32_t rx_len, uint16_t max_datagram_size,
    bool allow_crc, vk_usbd_cdcncm_ntb16_cb_t on_datagram, void *ctx,
    uint16_t *out_datagram_count)
{
    return __vk_usbd_cdcncm_parse_ntb(
        buf, rx_len, max_datagram_size, allow_crc, false,
        on_datagram, ctx, out_datagram_count);
}

static void __vk_usbd_cdcncm_write_ntb_hdr(
    uint8_t *buf, uint16_t seq, uint32_t frame_len, bool is_ntb32)
{
    if (__vk_usbd_cdcncm_is_ntb32_enabled(is_ntb32)) {
        __vk_usbd_cdcncm_tx_hdr32_t *hdr = (__vk_usbd_cdcncm_tx_hdr32_t *)buf;
        memset(hdr, 0, sizeof(*hdr));
        hdr->nth.dwSignature           = __constant_cpu_to_le32(USB_CDCNCM_NTH32_SIG);
        hdr->nth.wHeaderLength         = __constant_cpu_to_le16((uint16_t)sizeof(usb_cdcncm_nth32_t));
        hdr->nth.wSequence             = cpu_to_le16(seq);
        hdr->nth.dwBlockLength         = cpu_to_le32((uint32_t)sizeof(*hdr) + frame_len);
        hdr->nth.dwNdpIndex            = __constant_cpu_to_le32((uint32_t)sizeof(usb_cdcncm_nth32_t));
        hdr->ndp.dwSignature           = __constant_cpu_to_le32(USB_CDCNCM_NDP32_SIG_NOCRC);
        hdr->ndp.wLength               = __constant_cpu_to_le16(VSF_USBD_CDCNCM_TX_NDP32_LEN);
        hdr->datagram.dwDatagramIndex  = __constant_cpu_to_le32((uint32_t)sizeof(*hdr));
        hdr->datagram.dwDatagramLength = cpu_to_le32(frame_len);
    } else {
        __vk_usbd_cdcncm_tx_hdr16_t *hdr = (__vk_usbd_cdcncm_tx_hdr16_t *)buf;
        memset(hdr, 0, sizeof(*hdr));
        hdr->nth.dwSignature           = __constant_cpu_to_le32(USB_CDCNCM_NTH16_SIG);
        hdr->nth.wHeaderLength         = __constant_cpu_to_le16((uint16_t)sizeof(usb_cdcncm_nth16_t));
        hdr->nth.wSequence             = cpu_to_le16(seq);
        hdr->nth.wBlockLength          = cpu_to_le16((uint16_t)(sizeof(*hdr) + frame_len));
        hdr->nth.wNdpIndex             = __constant_cpu_to_le16((uint16_t)sizeof(usb_cdcncm_nth16_t));
        hdr->ndp.dwSignature           = __constant_cpu_to_le32(USB_CDCNCM_NDP16_SIG_NOCRC);
        hdr->ndp.wLength               = __constant_cpu_to_le16(VSF_USBD_CDCNCM_TX_NDP16_LEN);
        hdr->datagram.wDatagramIndex   = __constant_cpu_to_le16((uint16_t)sizeof(*hdr));
        hdr->datagram.wDatagramLength  = cpu_to_le16((uint16_t)frame_len);
    }
}

static vsf_err_t __vk_usbd_cdcncm_build_ntb(
    uint8_t *buf, uint32_t buf_cap, uint16_t seq,
    const uint8_t *frame, uint16_t frame_len,
    uint16_t max_datagram_size, bool is_ntb32, uint32_t *out_ntb_len)
{
    if (out_ntb_len != NULL) {
        *out_ntb_len = 0u;
    }

    bool ntb32 = __vk_usbd_cdcncm_is_ntb32_enabled(is_ntb32);
    uint32_t dg_offset = ntb32
        ? (uint32_t)sizeof(__vk_usbd_cdcncm_tx_hdr32_t)
        : (uint32_t)sizeof(__vk_usbd_cdcncm_tx_hdr16_t);

    if ((NULL == buf) || (NULL == frame) || (NULL == out_ntb_len)) {
        return VSF_ERR_FAIL;
    }
    if ((max_datagram_size < VSF_USBD_CDCNCM_ETH_HEADSIZE) ||
        (frame_len < VSF_USBD_CDCNCM_ETH_HEADSIZE) ||
        (frame_len > max_datagram_size)) {
        return VSF_ERR_FAIL;
    }
    if ((buf_cap < dg_offset) || ((uint32_t)frame_len > (buf_cap - dg_offset))) {
        return VSF_ERR_FAIL;
    }
    if (!ntb32 && ((uint32_t)frame_len > (0xFFFFu - dg_offset))) {
        return VSF_ERR_FAIL;
    }

    __vk_usbd_cdcncm_write_ntb_hdr(buf, seq, frame_len, ntb32);
    memcpy(&buf[dg_offset], frame, frame_len);
    *out_ntb_len = dg_offset + frame_len;
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbd_cdcncm_build_ntb16(
    uint8_t *buf, uint32_t buf_cap, uint16_t seq,
    const uint8_t *frame, uint16_t frame_len,
    uint16_t max_datagram_size, uint16_t *out_ntb_len)
{
    uint32_t ntb_len = 0u;
    vsf_err_t err = __vk_usbd_cdcncm_build_ntb(
        buf, buf_cap, seq, frame, frame_len, max_datagram_size, false,
        (out_ntb_len != NULL) ? &ntb_len : NULL);
    if (out_ntb_len != NULL) {
        *out_ntb_len = (err == VSF_ERR_NONE) ? (uint16_t)ntb_len : 0u;
    }
    return err;
}

#if VSF_USBD_CDCNCM_SUPPORT_NTB32 == ENABLED
vsf_err_t vk_usbd_cdcncm_build_ntb32(
    uint8_t *buf, uint32_t buf_cap, uint16_t seq,
    const uint8_t *frame, uint16_t frame_len,
    uint16_t max_datagram_size, uint32_t *out_ntb_len)
{
    return __vk_usbd_cdcncm_build_ntb(
        buf, buf_cap, seq, frame, frame_len, max_datagram_size, true, out_ntb_len);
}

vsf_err_t vk_usbd_cdcncm_parse_ntb32(
    const uint8_t *buf, uint32_t rx_len, uint16_t max_datagram_size,
    bool allow_crc, vk_usbd_cdcncm_ntb16_cb_t on_datagram, void *ctx)
{
    return __vk_usbd_cdcncm_parse_ntb(
        buf, rx_len, max_datagram_size, allow_crc, true,
        on_datagram, ctx, NULL);
}
#endif

static vsf_err_t __vk_usbd_cdcncm_start_trans(
    vk_usbd_cdcncm_t *ncm, vk_usbd_trans_t *trans, uint8_t ep, uint8_t *buf,
    uint_fast32_t size, bool zlp, bool is_rx, void (*on_finish)(void *))
{
    trans->ep         = ep;
    trans->buffer     = buf;
    trans->size       = size;
    trans->zlp        = zlp;
    trans->on_finish  = on_finish;
    trans->param      = ncm;
    trans->notify_eda = false;
    return is_rx ? vk_usbd_ep_recv(ncm->dev, trans) : vk_usbd_ep_send(ncm->dev, trans);
}

static void __vk_usbd_cdcncm_on_datagram(void *ctx, const uint8_t *datagram, uint16_t size)
{
    vk_usbd_cdcncm_t *ncm = (vk_usbd_cdcncm_t *)ctx;
    if (ncm->callback.on_rx_frame != NULL) {
        ncm->callback.on_rx_frame(ncm->callback.param, datagram, size);
    }

#if VSF_USE_TCPIP == ENABLED
    vk_netdrv_t *netdrv = &ncm->netdrv;
    if (vk_netdrv_is_connected(netdrv)) {
        void *netbuf = vk_netdrv_alloc_buf(netdrv);
        if (NULL == netbuf) {
            vsf_trace_error("ncm: fail to allocate netbuf" VSF_TRACE_CFG_LINEEND);
            return;
        }

        void *netbuf_cur = netbuf;
        const uint8_t *cur_ptr = datagram;
        uint32_t remain = size;
        vsf_mem_t mem;
        do {
            netbuf_cur = vk_netdrv_read_buf(netdrv, netbuf_cur, &mem);
            uint32_t cur_size = vsf_min(mem.size, remain);
            memcpy(mem.buffer, cur_ptr, cur_size);
            remain -= cur_size;
            cur_ptr += cur_size;
        } while ((netbuf_cur != NULL) && (remain > 0u));

        vk_netdrv_on_inputted(netdrv, netbuf, size);
    }
#endif
}

static void __vk_usbd_cdcncm_on_bulkout_transfer_finished(void *param)
{
    vk_usbd_cdcncm_t *ncm = (vk_usbd_cdcncm_t *)param;
    ncm->is_rx_armed = false;
    if (!ncm->is_active) {
        return;
    }

    uint32_t rx_len = 0u;
    if (ncm->transact_out.use_as__vsf_mem_t.size <= sizeof(ncm->ntb_out_buffer)) {
        rx_len = (uint32_t)sizeof(ncm->ntb_out_buffer)
               - (uint32_t)ncm->transact_out.use_as__vsf_mem_t.size;
    }

    if (rx_len > 0u) {
        bool use_ntb32 = __vk_usbd_cdcncm_is_ntb32_enabled(
            ncm->ntb_format == VSF_USBD_CDCNCM_NTB_FORMAT_32);
        vsf_err_t err = __vk_usbd_cdcncm_parse_ntb(
            (const uint8_t *)ncm->ntb_out_buffer, rx_len,
            ncm->cur_max_datagram_size, ncm->crc_mode != 0u,
            use_ntb32, __vk_usbd_cdcncm_on_datagram, ncm, NULL);
        if ((err != VSF_ERR_NONE) && (ncm->callback.on_rx_invalid != NULL)) {
            ncm->callback.on_rx_invalid(ncm->callback.param);
        }
    }

    if (ncm->is_active) {
        __vk_usbd_cdcncm_arm_rx(ncm);
    }
}

static void __vk_usbd_cdcncm_arm_rx(vk_usbd_cdcncm_t *ncm)
{
    if ((NULL == ncm->dev) || !ncm->is_active || ncm->is_rx_armed) {
        return;
    }

    ncm->is_rx_armed = true;
    vsf_err_t err = __vk_usbd_cdcncm_start_trans(
        ncm, &ncm->transact_out, ncm->ep.out,
        (uint8_t *)ncm->ntb_out_buffer, sizeof(ncm->ntb_out_buffer),
        true, true, __vk_usbd_cdcncm_on_bulkout_transfer_finished);
    if (err != VSF_ERR_NONE) {
        ncm->is_rx_armed = false;
    }
}

static void __vk_usbd_cdcncm_on_bulkin_transfer_finished(void *param)
{
    vk_usbd_cdcncm_t *ncm = (vk_usbd_cdcncm_t *)param;
    ncm->is_tx_busy = false;
    if (ncm->callback.on_tx_done != NULL) {
        ncm->callback.on_tx_done(ncm->callback.param, VSF_ERR_NONE);
    }
#if VSF_USE_TCPIP == ENABLED
    if (vk_netdrv_is_connected(&ncm->netdrv)) {
        vk_netdrv_on_netlink_outputted(&ncm->netdrv, VSF_ERR_NONE);
    }
#endif
}

static void __vk_usbd_cdcncm_on_notify_transfer_finished(void *param)
{
    vk_usbd_cdcncm_t *ncm = (vk_usbd_cdcncm_t *)param;
    if (!ncm->is_active) {
        ncm->notify_state = __VSF_USBD_CDCNCM_NOTIFY_IDLE;
    } else if (ncm->notify_state == __VSF_USBD_CDCNCM_NOTIFY_SPEED) {
        __vk_usbd_cdcncm_send_notify_connection(ncm);
    } else {
        ncm->notify_state = __VSF_USBD_CDCNCM_NOTIFY_IDLE;
        vsf_trace_info("ncm_event: NETWORK_CONNECTION Connected" VSF_TRACE_CFG_LINEEND);
    }
}

static void __vk_usbd_cdcncm_send_notify_speed(vk_usbd_cdcncm_t *ncm)
{
    if ((NULL == ncm->dev) || (ncm->notify_state != __VSF_USBD_CDCNCM_NOTIFY_IDLE)) {
        return;
    }

    ncm->notify_buf.speed.hdr.bRequestType = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    ncm->notify_buf.speed.hdr.bRequest     = USB_CDCECM_NOTIFICATION_CONNECTION_SPEED_CHANGE;
    ncm->notify_buf.speed.hdr.wValue       = __constant_cpu_to_le16(0u);
    ncm->notify_buf.speed.hdr.wIndex       = cpu_to_le16(ncm->control_ifs_no);
    ncm->notify_buf.speed.hdr.wLength      = __constant_cpu_to_le16(8u);
    ncm->notify_buf.speed.down             = __constant_cpu_to_le32(__VSF_USBD_CDCNCM_LINK_SPEED_BPS);
    ncm->notify_buf.speed.up               = __constant_cpu_to_le32(__VSF_USBD_CDCNCM_LINK_SPEED_BPS);

    ncm->notify_state = __VSF_USBD_CDCNCM_NOTIFY_SPEED;
    vsf_err_t err = __vk_usbd_cdcncm_start_trans(
        ncm, &ncm->transact_notify, ncm->ep.notify,
        (uint8_t *)&ncm->notify_buf.speed, sizeof(ncm->notify_buf.speed),
        false, false, __vk_usbd_cdcncm_on_notify_transfer_finished);
    if (err != VSF_ERR_NONE) {
        ncm->notify_state = __VSF_USBD_CDCNCM_NOTIFY_IDLE;
    }
}

static void __vk_usbd_cdcncm_send_notify_connection(vk_usbd_cdcncm_t *ncm)
{
    if (NULL == ncm->dev) {
        ncm->notify_state = __VSF_USBD_CDCNCM_NOTIFY_IDLE;
        return;
    }

    usb_cdcecm_notification_network_connection_t *conn = &ncm->notify_buf.conn;
    conn->bRequestType  = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    conn->bRequest      = USB_CDCECM_NOTIFICATION_NETWORK_CONNECTION;
    conn->wValue        = __constant_cpu_to_le16(1u);
    conn->wIndex        = cpu_to_le16(ncm->control_ifs_no);
    conn->wLength       = __constant_cpu_to_le16(0u);

    ncm->notify_state = __VSF_USBD_CDCNCM_NOTIFY_CONN;
    vsf_err_t err = __vk_usbd_cdcncm_start_trans(
        ncm, &ncm->transact_notify, ncm->ep.notify,
        (uint8_t *)conn, sizeof(*conn),
        false, false, __vk_usbd_cdcncm_on_notify_transfer_finished);
    if (err != VSF_ERR_NONE) {
        ncm->notify_state = __VSF_USBD_CDCNCM_NOTIFY_IDLE;
    }
}

static void __vk_usbd_cdcncm_activate(vk_usbd_cdcncm_t *ncm)
{
    if (ncm->is_active) {
        return;
    }

    ncm->is_active = true;
    ncm->data_alt = 1u;
    ncm->is_tx_busy = false;
    ncm->seq = 0u;
#if VSF_USE_TCPIP == ENABLED
    if (ncm->netdrv.adapter.op != NULL) {
        vk_netdrv_prepare(&ncm->netdrv);
        vk_netdrv_connect(&ncm->netdrv);
    }
#endif
    if (ncm->callback.on_connect != NULL) {
        ncm->callback.on_connect(ncm->callback.param, true);
    }
    __vk_usbd_cdcncm_arm_rx(ncm);
    __vk_usbd_cdcncm_send_notify_speed(ncm);
}

static void __vk_usbd_cdcncm_deactivate(vk_usbd_cdcncm_t *ncm)
{
    bool was_active = ncm->is_active;
    ncm->is_active = false;
    ncm->data_alt = 0u;
    ncm->is_tx_busy = false;
#if VSF_USE_TCPIP == ENABLED
    if (vk_netdrv_is_connected(&ncm->netdrv)) {
        vk_netdrv_disconnect(&ncm->netdrv);
    }
#endif
    if (was_active && (ncm->callback.on_connect != NULL)) {
        ncm->callback.on_connect(ncm->callback.param, false);
    }
}

static vsf_err_t __vk_usbd_cdcncm_fini_common(vk_usbd_ifs_t *ifs, bool reset_cfg)
{
    vk_usbd_cdcncm_t *ncm = ifs->class_param;
    if (ncm != NULL) {
        __vk_usbd_cdcncm_deactivate(ncm);
        ncm->is_rx_armed = false;
        ncm->notify_state = __VSF_USBD_CDCNCM_NOTIFY_IDLE;
        if (reset_cfg) {
            ncm->ntb_format = VSF_USBD_CDCNCM_NTB_FORMAT_16;
            ncm->crc_mode = 0u;
            ncm->packet_filter = 0u;
        }
    }
    return VSF_ERR_NONE;
}

static uint32_t __vk_usbd_cdcncm_tx_cap(const vk_usbd_cdcncm_t *ncm)
{
    uint32_t cap = le32_to_cpu(ncm->ntb_input_size.dwNtbInMaxSize);
    return vsf_min(cap, (uint32_t)sizeof(ncm->ntb_in_buffer));
}

static vsf_err_t __vk_usbd_cdcncm_submit_tx(vk_usbd_cdcncm_t *ncm, uint32_t ntb_len)
{
    ncm->seq++;
    ncm->is_tx_busy = true;
    vsf_err_t err = __vk_usbd_cdcncm_start_trans(
        ncm, &ncm->transact_in, ncm->ep.in,
        (uint8_t *)ncm->ntb_in_buffer, ntb_len,
        true, false, __vk_usbd_cdcncm_on_bulkin_transfer_finished);
    if (err != VSF_ERR_NONE) {
        ncm->is_tx_busy = false;
    }
    return err;
}

#if VSF_USE_TCPIP == ENABLED
static vsf_err_t __vk_usbd_cdcncm_netlink_init(vk_netdrv_t *netdrv)
{
    vk_usbd_cdcncm_t *ncm = vsf_container_of(netdrv, vk_usbd_cdcncm_t, netdrv);
    netdrv->mtu = ncm->max_datagram_size - TCPIP_ETH_HEADSIZE;
    netdrv->mac_header_size = TCPIP_ETH_HEADSIZE;
    netdrv->hwtype = TCPIP_ETH_HWTYPE;
    return VSF_ERR_NONE;
}

static vsf_err_t __vk_usbd_cdcncm_netlink_fini(vk_netdrv_t *netdrv)
{
    vsf_pnp_on_netdrv_del(netdrv);
    return VSF_ERR_NONE;
}

static void * __vk_usbd_cdcncm_netlink_can_output(vk_netdrv_t *netdrv)
{
    vk_usbd_cdcncm_t *ncm = vsf_container_of(netdrv, vk_usbd_cdcncm_t, netdrv);
    return (void *)(uintptr_t)(vk_usbd_cdcncm_can_send(ncm) ? 1u : 0u);
}

static vsf_err_t __vk_usbd_cdcncm_netlink_output(vk_netdrv_t *netdrv, void *slot, void *netbuf)
{
    VSF_UNUSED_PARAM(slot);
    vk_usbd_cdcncm_t *ncm = vsf_container_of(netdrv, vk_usbd_cdcncm_t, netdrv);
    if (!vk_usbd_cdcncm_can_send(ncm)) {
        return VSF_ERR_FAIL;
    }

    bool use_ntb32 = __vk_usbd_cdcncm_is_ntb32_enabled(
        ncm->ntb_format == VSF_USBD_CDCNCM_NTB_FORMAT_32);
    uint32_t dg_offset = use_ntb32
        ? (uint32_t)sizeof(__vk_usbd_cdcncm_tx_hdr32_t)
        : (uint32_t)sizeof(__vk_usbd_cdcncm_tx_hdr16_t);
    uint32_t cap = __vk_usbd_cdcncm_tx_cap(ncm);
    if (cap <= dg_offset) {
        return VSF_ERR_FAIL;
    }

    uint8_t *buf = (uint8_t *)ncm->ntb_in_buffer;
    uint32_t max_payload = vsf_min(cap - dg_offset, (uint32_t)ncm->cur_max_datagram_size);
    uint32_t datagram_size = 0u;
    vsf_mem_t mem;
    void *netbuf_tmp = netbuf;

    while (netbuf_tmp != NULL) {
        netbuf_tmp = vk_netdrv_read_buf(netdrv, netbuf_tmp, &mem);
        if ((uint32_t)mem.size > (max_payload - datagram_size)) {
            return VSF_ERR_FAIL;
        }
        memcpy(buf + dg_offset + datagram_size, mem.buffer, mem.size);
        datagram_size += (uint32_t)mem.size;
    }

    if (datagram_size < VSF_USBD_CDCNCM_ETH_HEADSIZE) {
        return VSF_ERR_FAIL;
    }
    if (!use_ntb32 && ((dg_offset + datagram_size) > 0xFFFFu)) {
        return VSF_ERR_FAIL;
    }

    __vk_usbd_cdcncm_write_ntb_hdr(buf, ncm->seq, datagram_size, use_ntb32);
    vsf_err_t err = __vk_usbd_cdcncm_submit_tx(ncm, dg_offset + datagram_size);
    if (err == VSF_ERR_NONE) {
        vk_netdrv_on_netbuf_outputted(netdrv, netbuf);
    }
    return err;
}
#endif

static vsf_err_t __vk_usbd_cdcncm_control_init(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    vk_usbd_cdcncm_t *ncm = ifs->class_param;
    VSF_USB_ASSERT(ncm != NULL);

    ncm->dev            = dev;
    ncm->control_ifs_no = (uint8_t)vk_usbd_get_ifs_no(dev, ifs);
    ncm->seq            = 0u;
    ncm->data_alt       = 0u;
    ncm->is_active      = false;
    ncm->is_tx_busy     = false;
    ncm->is_rx_armed    = false;
    ncm->notify_state   = __VSF_USBD_CDCNCM_NOTIFY_IDLE;
    ncm->ntb_format     = VSF_USBD_CDCNCM_NTB_FORMAT_16;
    ncm->crc_mode       = 0u;
    ncm->packet_filter  = 0u;

    if (ncm->max_datagram_size < VSF_USBD_CDCNCM_ETH_HEADSIZE) {
        ncm->max_datagram_size = VSF_USBD_CDCNCM_DEFAULT_MAX_DATAGRAM_SIZE;
    }
    ncm->cur_max_datagram_size = ncm->max_datagram_size;
    ncm->ntb_input_size = (usb_cdcncm_ntb_input_size_t){
        .dwNtbInMaxSize = __vsf_usbd_cdcncm_ntb_param.dwNtbInMaxSize,
    };

#if VSF_USE_TCPIP == ENABLED
    ncm->is_netdrv_registered = false;
    if (ncm->str_mac != NULL) {
        for (uint_fast8_t i = 0; i < TCPIP_ETH_ADDRLEN; i++) {
            ncm->netdrv.macaddr.addr_buf[i] =
                (vsf_usb_hex_to_bin(ncm->str_mac[(i << 1) + 0]) << 4) |
                (vsf_usb_hex_to_bin(ncm->str_mac[(i << 1) + 1]) << 0);
        }
        ncm->netdrv.macaddr.size = TCPIP_ETH_ADDRLEN;
    }
#endif
    return VSF_ERR_NONE;
}

static vsf_err_t __vk_usbd_cdcncm_control_fini(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    VSF_UNUSED_PARAM(dev);
    return __vk_usbd_cdcncm_fini_common(ifs, true);
}

static vsf_err_t __vk_usbd_cdcncm_data_init(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    vk_usbd_cdcncm_t *ncm = ifs->class_param;
    VSF_USB_ASSERT(ncm != NULL);
    ncm->dev = dev;
    return vk_usbd_cdc_data.init(dev, ifs);
}

static vsf_err_t __vk_usbd_cdcncm_data_fini(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    VSF_UNUSED_PARAM(dev);
    return __vk_usbd_cdcncm_fini_common(ifs, false);
}

static bool __vk_usbd_cdcncm_is_set_if_req(const struct usb_ctrlrequest_t *request)
{
    uint8_t req_type = request->bRequestType & (USB_TYPE_MASK | USB_RECIP_MASK);
    return (req_type == (USB_TYPE_STANDARD | USB_RECIP_INTERFACE)) &&
           (request->bRequest == USB_REQ_SET_INTERFACE) &&
           (request->wValue <= 1u);
}

static vsf_err_t __vk_usbd_cdcncm_data_request_prepare(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    VSF_UNUSED_PARAM(ifs);
    if (!__vk_usbd_cdcncm_is_set_if_req(&dev->ctrl_handler.request)) {
        return VSF_ERR_FAIL;
    }

    dev->ctrl_handler.trans.use_as__vsf_mem_t.buffer = NULL;
    dev->ctrl_handler.trans.use_as__vsf_mem_t.size = 0u;
    return VSF_ERR_NONE;
}

static vsf_err_t __vk_usbd_cdcncm_data_request_process(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    vk_usbd_cdcncm_t *ncm = ifs->class_param;
    const struct usb_ctrlrequest_t *request = &dev->ctrl_handler.request;
    if (!__vk_usbd_cdcncm_is_set_if_req(request)) {
        return VSF_ERR_FAIL;
    }

    if (request->wValue == 1u) {
        __vk_usbd_cdcncm_activate(ncm);
    } else {
        __vk_usbd_cdcncm_deactivate(ncm);
    }
    return VSF_ERR_NONE;
}

static bool __vk_usbd_cdcncm_ntb_format_valid(uint16_t fmt)
{
    if (fmt == VSF_USBD_CDCNCM_NTB_FORMAT_16) {
        return true;
    }
#if VSF_USBD_CDCNCM_SUPPORT_NTB32 == ENABLED
    if (fmt == VSF_USBD_CDCNCM_NTB_FORMAT_32) {
        return true;
    }
#endif
    return false;
}

static vsf_err_t __vk_usbd_cdcncm_control_request_prepare(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    vk_usbd_cdcncm_t *ncm = ifs->class_param;
    vk_usbd_ctrl_handler_t *ctrl_handler = &dev->ctrl_handler;
    struct usb_ctrlrequest_t *request = &ctrl_handler->request;
    uint8_t *buffer = NULL;
    uint_fast32_t size = 0u;
    bool is_in = (request->bRequestType & USB_DIR_MASK) == USB_DIR_IN;
    uint8_t req_type = request->bRequestType & (USB_TYPE_MASK | USB_RECIP_MASK);

    if (req_type != (USB_TYPE_CLASS | USB_RECIP_INTERFACE)) {
        if (__vk_usbd_cdcncm_is_set_if_req(request) && (0u == request->wValue)) {
            ctrl_handler->trans.use_as__vsf_mem_t.buffer = NULL;
            ctrl_handler->trans.use_as__vsf_mem_t.size = 0u;
            return VSF_ERR_NONE;
        }
        return VSF_ERR_FAIL;
    }

    switch (request->bRequest) {
    case USB_CDCNCM_REQ_GET_NTB_PARAMETERS:
        if (!is_in || (request->wValue != 0u) ||
            (request->wLength < sizeof(__vsf_usbd_cdcncm_ntb_param))) {
            return VSF_ERR_FAIL;
        }
        buffer = (uint8_t *)&__vsf_usbd_cdcncm_ntb_param;
        size = sizeof(__vsf_usbd_cdcncm_ntb_param);
        break;

    case USB_CDCNCM_REQ_GET_NTB_FORMAT:
        if (!is_in || (request->wValue != 0u) || (request->wLength < sizeof(uint16_t))) {
            return VSF_ERR_FAIL;
        }
        ncm->ctrl_u16 = cpu_to_le16(ncm->ntb_format);
        buffer = (uint8_t *)&ncm->ctrl_u16;
        size = sizeof(uint16_t);
        break;

    case USB_CDCNCM_REQ_GET_MAX_DATAGRAM_SIZE:
        if (!is_in || (request->wValue != 0u) || (request->wLength < sizeof(uint16_t))) {
            return VSF_ERR_FAIL;
        }
        ncm->ctrl_u16 = cpu_to_le16(ncm->cur_max_datagram_size);
        buffer = (uint8_t *)&ncm->ctrl_u16;
        size = sizeof(uint16_t);
        break;

    case USB_CDCNCM_REQ_GET_CRC_MODE:
        if (!is_in || (request->wValue != 0u) || (request->wLength < sizeof(uint16_t))) {
            return VSF_ERR_FAIL;
        }
        ncm->ctrl_u16 = cpu_to_le16(ncm->crc_mode);
        buffer = (uint8_t *)&ncm->ctrl_u16;
        size = sizeof(uint16_t);
        break;

    case USB_CDCNCM_REQ_GET_NTB_INPUT_SIZE:
        if (!is_in || (request->wValue != 0u) ||
            ((request->wLength != 4u) && (request->wLength != sizeof(usb_cdcncm_ntb_input_size_t)))) {
            return VSF_ERR_FAIL;
        }
        buffer = (uint8_t *)&ncm->ntb_input_size;
        size = request->wLength;
        break;

    case USB_CDCNCM_REQ_SET_NTB_INPUT_SIZE:
        if (is_in || (request->wValue != 0u) ||
            ((request->wLength != 4u) && (request->wLength != sizeof(usb_cdcncm_ntb_input_size_t)))) {
            return VSF_ERR_FAIL;
        }
        memset(&ncm->ctrl_ntb_input_size, 0, sizeof(ncm->ctrl_ntb_input_size));
        buffer = (uint8_t *)&ncm->ctrl_ntb_input_size;
        size = request->wLength;
        break;

    case USB_CDCNCM_REQ_SET_MAX_DATAGRAM_SIZE:
        if (is_in || (request->wValue != 0u) || (request->wLength != sizeof(uint16_t))) {
            return VSF_ERR_FAIL;
        }
        buffer = (uint8_t *)&ncm->ctrl_u16;
        size = sizeof(uint16_t);
        break;

    case USB_CDCNCM_REQ_SET_NTB_FORMAT:
        if (is_in || (request->wLength != 0u) ||
            ncm->is_active || !__vk_usbd_cdcncm_ntb_format_valid(request->wValue)) {
            return VSF_ERR_FAIL;
        }
        break;

    case USB_CDCNCM_REQ_SET_CRC_MODE:
        if (is_in || (request->wLength != 0u) || (request->wValue > 1u)) {
            return VSF_ERR_FAIL;
        }
        break;

    case USB_CDCNCM_REQ_SET_ETHERNET_PACKET_FILTER:
        if (is_in || (request->wLength != 0u)) {
            return VSF_ERR_FAIL;
        }
        break;

    default:
        return vk_usbd_cdc_control.request_prepare(dev, ifs);
    }

    ctrl_handler->trans.use_as__vsf_mem_t.buffer = buffer;
    ctrl_handler->trans.use_as__vsf_mem_t.size = size;
    return VSF_ERR_NONE;
}

static vsf_err_t __vk_usbd_cdcncm_control_request_process(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    vk_usbd_cdcncm_t *ncm = ifs->class_param;
    struct usb_ctrlrequest_t *request = &dev->ctrl_handler.request;
    uint8_t req_type = request->bRequestType & (USB_TYPE_MASK | USB_RECIP_MASK);

    if (req_type != (USB_TYPE_CLASS | USB_RECIP_INTERFACE)) {
        if ((request->bRequestType & USB_TYPE_MASK) == USB_TYPE_STANDARD) {
            return VSF_ERR_NONE;
        }
        return VSF_ERR_FAIL;
    }

    switch (request->bRequest) {
    case USB_CDCNCM_REQ_GET_NTB_PARAMETERS:
#if VSF_USE_TCPIP == ENABLED
        if (!ncm->is_netdrv_registered) {
            ncm->is_netdrv_registered = true;
            ncm->netdrv.netlink.op = &__vk_usbd_cdcncm_netlink_op;
            vsf_pnp_on_netdrv_new(&ncm->netdrv);
        }
#endif
        break;

    case USB_CDCNCM_REQ_SET_NTB_FORMAT:
        if (!ncm->is_active && __vk_usbd_cdcncm_ntb_format_valid(request->wValue)) {
            ncm->ntb_format = request->wValue;
        }
        break;

    case USB_CDCNCM_REQ_SET_NTB_INPUT_SIZE: {
            uint32_t new_in_max = le32_to_cpu(ncm->ctrl_ntb_input_size.dwNtbInMaxSize);
            if ((new_in_max < VSF_USBD_CDCNCM_MIN_NTB_IN_SIZE) ||
                (new_in_max > VSF_USBD_CDCNCM_CFG_MAX_NTB_IN_SIZE)) {
                return VSF_ERR_FAIL;
            }
            ncm->ntb_input_size.dwNtbInMaxSize = cpu_to_le32(new_in_max);
            if (request->wLength == sizeof(usb_cdcncm_ntb_input_size_t)) {
                ncm->ntb_input_size.wNtbInMaxDataframes = ncm->ctrl_ntb_input_size.wNtbInMaxDataframes;
            } else {
                ncm->ntb_input_size.wNtbInMaxDataframes = 0u;
            }
            ncm->ntb_input_size.reserved = 0u;
        }
        break;

    case USB_CDCNCM_REQ_SET_MAX_DATAGRAM_SIZE: {
            uint16_t new_dg_size = le16_to_cpu(ncm->ctrl_u16);
            if ((new_dg_size < VSF_USBD_CDCNCM_ETH_HEADSIZE) ||
                (new_dg_size > ncm->max_datagram_size)) {
                return VSF_ERR_FAIL;
            }
            ncm->cur_max_datagram_size = new_dg_size;
        }
        break;

    case USB_CDCNCM_REQ_SET_CRC_MODE:
        if (request->wValue > 1u) {
            return VSF_ERR_FAIL;
        }
        ncm->crc_mode = request->wValue;
        break;

    case USB_CDCNCM_REQ_SET_ETHERNET_PACKET_FILTER:
        ncm->packet_filter = request->wValue;
        break;

    case USB_CDCNCM_REQ_GET_NTB_FORMAT:
    case USB_CDCNCM_REQ_GET_NTB_INPUT_SIZE:
    case USB_CDCNCM_REQ_GET_MAX_DATAGRAM_SIZE:
    case USB_CDCNCM_REQ_GET_CRC_MODE:
        break;

    default:
        return vk_usbd_cdc_control.request_process(dev, ifs);
    }

    return VSF_ERR_NONE;
}

bool vk_usbd_cdcncm_can_send(vk_usbd_cdcncm_t *ncm)
{
    return (ncm != NULL) && (ncm->dev != NULL) && ncm->is_active && !ncm->is_tx_busy;
}

vsf_err_t vk_usbd_cdcncm_send_frame(vk_usbd_cdcncm_t *ncm, const uint8_t *frame, uint16_t size)
{
    if (!vk_usbd_cdcncm_can_send(ncm) || (NULL == frame)) {
        return VSF_ERR_FAIL;
    }

    uint32_t ntb_len = 0u;
    bool use_ntb32 = __vk_usbd_cdcncm_is_ntb32_enabled(
        ncm->ntb_format == VSF_USBD_CDCNCM_NTB_FORMAT_32);
    vsf_err_t err = __vk_usbd_cdcncm_build_ntb(
        (uint8_t *)ncm->ntb_in_buffer, __vk_usbd_cdcncm_tx_cap(ncm),
        ncm->seq, frame, size, ncm->cur_max_datagram_size, use_ntb32, &ntb_len);
    if (err != VSF_ERR_NONE) {
        return err;
    }
    return __vk_usbd_cdcncm_submit_tx(ncm, ntb_len);
}

#endif  // VSF_USE_USB_DEVICE && VSF_USBD_USE_CDCNCM && VSF_USBD_CFG_RAW_MODE != ENABLED
