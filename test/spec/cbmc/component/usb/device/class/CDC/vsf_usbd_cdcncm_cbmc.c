/* @cbmc cfg=usb_ext unwind=10 lower_plooc=true extra_args=-DVSF_CBMC_USE_USBD=1,-DVSF_CBMC_USE_USBD_CDCNCM=1,-std=gnu11 sources=source/component/usb/device/class/CDC/vsf_usbd_CDC.c,source/component/usb/device/class/CDC/vsf_usbd_CDCNCM.c */
/* Direct-link CBMC proof for real VSF component/usb/device/class/CDC/vsf_usbd_CDCNCM.c:
 * verifies arbitrary symbolic untrusted NTB16 packets (0-OOB, 0-integer-overflow,
 * 0-infinite-NDP-chain-loop, atomic rejection), safe NTB16 builder roundtrip,
 * and CDC-NCM control request & Alt 0/1 state invariants. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_USBD_CLASS_IMPLEMENT
#define __VSF_USBD_CDC_CLASS_INHERIT__
#define __VSF_USBD_CDCNCM_CLASS_IMPLEMENT
#include "component/usb/device/vsf_usbd.h"
#include "component/usb/device/class/CDC/vsf_usbd_CDCNCM.h"

/* Minimal USBD core stubs for direct linking of vsf_usbd_CDC.c & vsf_usbd_CDCNCM.c. */
vsf_err_t vk_usbd_ep_send(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    (void)dev;
    (void)trans;
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbd_ep_recv(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    (void)dev;
    (void)trans;
    return VSF_ERR_NONE;
}

uint_fast8_t vk_usbd_get_ifs_no(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs)
{
    if ((dev == NULL) || (dev->config == NULL) || (ifs == NULL)) {
        return 0u;
    }
    return (uint_fast8_t)(ifs - dev->config->ifs);
}

vsf_err_t vk_usbd_ep_recv_stream(vk_usbd_ep_stream_t *stream, uint_fast32_t size)
{
    (void)stream;
    (void)size;
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbd_ep_send_stream(vk_usbd_ep_stream_t *stream, uint_fast32_t size)
{
    (void)stream;
    (void)size;
    return VSF_ERR_NONE;
}

static uint8_t __ncm_nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static uint16_t __ncm_nondet_u16(void)
{
    uint16_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static uint32_t __ncm_nondet_u32(void)
{
    uint32_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

uint_fast16_t get_unaligned_le16(const void *p)
{
    const uint8_t *b = (const uint8_t *)p;
    return (uint_fast16_t)((uint32_t)b[0] | ((uint32_t)b[1] << 8));
}

uint_fast32_t get_unaligned_le32(const void *p)
{
    const uint8_t *b = (const uint8_t *)p;
    return (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}

void put_unaligned_le16(uint_fast16_t val, void *p)
{
    uint8_t *b = (uint8_t *)p;
    b[0] = (uint8_t)(val & 0xFFu);
    b[1] = (uint8_t)((val >> 8) & 0xFFu);
}

void put_unaligned_le32(uint_fast32_t val, void *p)
{
    uint8_t *b = (uint8_t *)p;
    b[0] = (uint8_t)(val & 0xFFu);
    b[1] = (uint8_t)((val >> 8) & 0xFFu);
    b[2] = (uint8_t)((val >> 16) & 0xFFu);
    b[3] = (uint8_t)((val >> 24) & 0xFFu);
}

static uint16_t __cbmc_get_le16(const uint8_t *p)
{
    return (uint16_t)get_unaligned_le16(p);
}

static uint32_t __cbmc_get_le32(const uint8_t *p)
{
    return (uint32_t)get_unaligned_le32(p);
}

typedef struct __cbmc_ntb_rec_t {
    const uint8_t *base;
    uint32_t rx_len;
    uint16_t max_dg;
    uint16_t count;
    const uint8_t *last_dg;
    uint16_t last_len;
} __cbmc_ntb_rec_t;

static void __cbmc_on_datagram(void *ctx, const uint8_t *dg, uint16_t len)
{
    __cbmc_ntb_rec_t *rec = (__cbmc_ntb_rec_t *)ctx;
    __CPROVER_assert(dg >= rec->base + VSF_USBD_CDCNCM_NTH16_LEN, "datagram starts after NTH16");
    uintptr_t off = (uintptr_t)(dg - rec->base);
    __CPROVER_assert(off < rec->rx_len, "datagram offset within rx_len");
    __CPROVER_assert(len >= VSF_USBD_CDCNCM_ETH_HEADSIZE, "datagram >= 14B Ethernet header");
    __CPROVER_assert(len <= rec->max_dg, "datagram <= max_datagram_size");
    __CPROVER_assert((uint32_t)len <= rec->rx_len - (uint32_t)off, "datagram end within rx_len");
    rec->last_dg = dg;
    rec->last_len = len;
    rec->count++;
}

enum {
    NCM_CBMC_RX_MAX = 48u,
    NCM_CBMC_TX_MAX = 56u,
    NCM_CBMC_RX32_MAX = 68u,
    NCM_CBMC_TX32_MAX = 72u,
};

static void __cbmc_on_datagram32(void *ctx, const uint8_t *dg, uint16_t len)
{
    __cbmc_ntb_rec_t *rec = (__cbmc_ntb_rec_t *)ctx;
    __CPROVER_assert(dg >= rec->base + VSF_USBD_CDCNCM_NTH32_LEN, "datagram starts after NTH32");
    uintptr_t off = (uintptr_t)(dg - rec->base);
    __CPROVER_assert(off < rec->rx_len, "datagram32 offset within rx_len");
    __CPROVER_assert(len >= VSF_USBD_CDCNCM_ETH_HEADSIZE, "datagram32 >= 14B Ethernet header");
    __CPROVER_assert(len <= rec->max_dg, "datagram32 <= max_datagram_size");
    __CPROVER_assert((uint32_t)len <= rec->rx_len - (uint32_t)off, "datagram32 end within rx_len");
    rec->last_dg = dg;
    rec->last_len = len;
    rec->count++;
}

static void __cbmc_verify_ntb16_parser(void)
{
    uint8_t buf[NCM_CBMC_RX_MAX];
    __CPROVER_havoc_object(&buf);

    uint32_t rx_len = __ncm_nondet_u32();
    __CPROVER_assume(rx_len <= NCM_CBMC_RX_MAX);
    uint16_t max_dg = __ncm_nondet_u16();
    __CPROVER_assume((max_dg >= VSF_USBD_CDCNCM_ETH_HEADSIZE) && (max_dg <= 64u));
    bool allow_crc = (__ncm_nondet_u8() & 1u) != 0u;

    __cbmc_ntb_rec_t rec = {
        .base = buf,
        .rx_len = rx_len,
        .max_dg = max_dg,
        .count = 0u,
    };
    uint16_t dg_count = 0u;
    vsf_err_t err = vk_usbd_cdcncm_parse_ntb16(
        buf, rx_len, max_dg, allow_crc, __cbmc_on_datagram, &rec, &dg_count);

    if (err == VSF_ERR_NONE) {
        __CPROVER_assert(rec.count == dg_count, "callback count matches dg_count");
        __CPROVER_assert(rx_len >= VSF_USBD_CDCNCM_NTH16_LEN, "valid NTB has rx_len >= 12");
        __CPROVER_assert(__cbmc_get_le32(&buf[0]) == USB_CDCNCM_NTH16_SIG, "valid NTH16 sig");
        __CPROVER_assert(__cbmc_get_le16(&buf[4]) == VSF_USBD_CDCNCM_NTH16_LEN, "valid hdr len");
        uint16_t blk_len = __cbmc_get_le16(&buf[8]);
        __CPROVER_assert((blk_len >= VSF_USBD_CDCNCM_NTH16_LEN) && ((uint32_t)blk_len <= rx_len),
                         "valid block length within rx_len");
        uint16_t first_ndp = __cbmc_get_le16(&buf[10]);
        __CPROVER_assert((first_ndp >= VSF_USBD_CDCNCM_NTH16_LEN) &&
                         ((uint32_t)first_ndp + VSF_USBD_CDCNCM_NDP16_MIN_LEN <= (uint32_t)blk_len),
                         "first NDP fits within block");
        uint16_t next_ndp = __cbmc_get_le16(&buf[first_ndp + 6u]);
        __CPROVER_assert((next_ndp == 0u) || (next_ndp > first_ndp),
                         "cyclic/backward NDP chain rejected");
    } else {
        __CPROVER_assert(rec.count == 0u, "malformed NTB delivers 0 datagrams");
        __CPROVER_assert(dg_count == 0u, "malformed NTB reports 0 count");
    }
}

static void __cbmc_verify_ntb16_builder(void)
{
    uint8_t tx_buf[NCM_CBMC_TX_MAX];
    uint8_t frame[20];
    __CPROVER_havoc_object(&frame);

    uint32_t cap = __ncm_nondet_u32();
    __CPROVER_assume(cap <= NCM_CBMC_TX_MAX);
    uint16_t flen = __ncm_nondet_u16();
    __CPROVER_assume(flen <= sizeof(frame));
    uint16_t max_dg = __ncm_nondet_u16();
    __CPROVER_assume((max_dg >= VSF_USBD_CDCNCM_ETH_HEADSIZE) && (max_dg <= 48u));
    uint16_t seq = __ncm_nondet_u16();
    uint16_t ntb_len = 0u;

    vsf_err_t err = vk_usbd_cdcncm_build_ntb16(
        tx_buf, cap, seq, frame, flen, max_dg, &ntb_len);

    if ((flen < VSF_USBD_CDCNCM_ETH_HEADSIZE) || (flen > max_dg) ||
        (cap < VSF_USBD_CDCNCM_TX_DATAGRAM_OFFSET) ||
        ((uint32_t)flen > (cap - VSF_USBD_CDCNCM_TX_DATAGRAM_OFFSET))) {
        __CPROVER_assert(err != VSF_ERR_NONE, "invalid build params rejected");
        __CPROVER_assert(ntb_len == 0u, "rejected build sets ntb_len=0");
    } else {
        __CPROVER_assert(err == VSF_ERR_NONE, "valid build succeeds");
        __CPROVER_assert(ntb_len == (uint16_t)(VSF_USBD_CDCNCM_TX_DATAGRAM_OFFSET + flen),
                         "built ntb_len exact");
        __CPROVER_assert((uint32_t)ntb_len <= cap, "built ntb_len fits cap");

        __cbmc_ntb_rec_t rec = {
            .base = tx_buf,
            .rx_len = ntb_len,
            .max_dg = max_dg,
            .count = 0u,
        };
        uint16_t parsed_cnt = 0u;
        vsf_err_t perr = vk_usbd_cdcncm_parse_ntb16(
            tx_buf, ntb_len, max_dg, false, __cbmc_on_datagram, &rec, &parsed_cnt);
        __CPROVER_assert(perr == VSF_ERR_NONE, "built NTB16 parses cleanly");
        __CPROVER_assert(parsed_cnt == 1u, "built NTB16 has 1 datagram");
        __CPROVER_assert(rec.last_len == flen, "roundtrip frame length preserved");
        __CPROVER_assert(rec.last_dg[0] == frame[0], "roundtrip byte 0 preserved");
    }
}

static void __cbmc_verify_ntb32_parser(void)
{
    uint8_t buf[NCM_CBMC_RX32_MAX];
    __CPROVER_havoc_object(&buf);

    uint32_t rx_len = __ncm_nondet_u32();
    __CPROVER_assume(rx_len <= NCM_CBMC_RX32_MAX);
    uint16_t max_dg = __ncm_nondet_u16();
    __CPROVER_assume((max_dg >= VSF_USBD_CDCNCM_ETH_HEADSIZE) && (max_dg <= 64u));
    bool allow_crc = (__ncm_nondet_u8() & 1u) != 0u;

    __cbmc_ntb_rec_t rec = {
        .base = buf,
        .rx_len = rx_len,
        .max_dg = max_dg,
        .count = 0u,
    };
    vsf_err_t err = vk_usbd_cdcncm_parse_ntb32(
        buf, rx_len, max_dg, allow_crc, __cbmc_on_datagram32, &rec);

    if (err == VSF_ERR_NONE) {
        __CPROVER_assert(rx_len >= VSF_USBD_CDCNCM_NTH32_LEN, "valid NTB32 has rx_len >= 16");
        __CPROVER_assert(__cbmc_get_le32(&buf[0]) == USB_CDCNCM_NTH32_SIG, "valid NTH32 sig");
        __CPROVER_assert(__cbmc_get_le16(&buf[4]) == VSF_USBD_CDCNCM_NTH32_LEN, "valid NTH32 hdr len");
        uint32_t blk_len = __cbmc_get_le32(&buf[8]);
        __CPROVER_assert((blk_len >= VSF_USBD_CDCNCM_NTH32_LEN) && (blk_len <= rx_len),
                         "valid NTB32 block length within rx_len");
    } else {
        __CPROVER_assert(rec.count == 0u, "malformed NTB32 delivers 0 datagrams");
    }
}

static void __cbmc_verify_ntb32_builder(void)
{
    uint8_t tx_buf[NCM_CBMC_TX32_MAX];
    uint8_t frame[20];
    __CPROVER_havoc_object(&frame);

    uint32_t cap = __ncm_nondet_u32();
    __CPROVER_assume(cap <= NCM_CBMC_TX32_MAX);
    uint16_t flen = __ncm_nondet_u16();
    __CPROVER_assume(flen <= sizeof(frame));
    uint16_t max_dg = __ncm_nondet_u16();
    __CPROVER_assume((max_dg >= VSF_USBD_CDCNCM_ETH_HEADSIZE) && (max_dg <= 48u));
    uint16_t seq = __ncm_nondet_u16();
    uint32_t ntb_len = 0u;

    vsf_err_t err = vk_usbd_cdcncm_build_ntb32(
        tx_buf, cap, seq, frame, flen, max_dg, &ntb_len);

    if ((flen < VSF_USBD_CDCNCM_ETH_HEADSIZE) || (flen > max_dg) ||
        (cap < VSF_USBD_CDCNCM_TX_DATAGRAM32_OFFSET) ||
        ((uint32_t)flen > (cap - VSF_USBD_CDCNCM_TX_DATAGRAM32_OFFSET))) {
        __CPROVER_assert(err != VSF_ERR_NONE, "invalid build_ntb32 params rejected");
        __CPROVER_assert(ntb_len == 0u, "rejected build_ntb32 sets ntb_len=0");
    } else {
        __CPROVER_assert(err == VSF_ERR_NONE, "valid build_ntb32 succeeds");
        __CPROVER_assert(ntb_len == VSF_USBD_CDCNCM_TX_DATAGRAM32_OFFSET + (uint32_t)flen,
                         "built ntb32_len exact");
        __CPROVER_assert(__cbmc_get_le32(&tx_buf[0]) == USB_CDCNCM_NTH32_SIG, "NTH32 sig");
        __CPROVER_assert(__cbmc_get_le32(&tx_buf[16]) == USB_CDCNCM_NDP32_SIG_NOCRC, "NDP32 sig");

        __cbmc_ntb_rec_t rec = {
            .base = tx_buf,
            .rx_len = ntb_len,
            .max_dg = max_dg,
            .count = 0u,
        };
        vsf_err_t perr = vk_usbd_cdcncm_parse_ntb32(
            tx_buf, ntb_len, max_dg, false, __cbmc_on_datagram32, &rec);
        __CPROVER_assert(perr == VSF_ERR_NONE, "built NTB32 parses cleanly");
        __CPROVER_assert(rec.count == 1u, "built NTB32 has 1 datagram");
        __CPROVER_assert(rec.last_len == flen, "NTB32 roundtrip frame length preserved");
        __CPROVER_assert(rec.last_dg[0] == frame[0], "NTB32 roundtrip byte 0 preserved");
    }
}

static void __cbmc_verify_ctrl_requests(void)
{
    vk_usbd_cdcncm_t ncm = {
        .ep = { .notify = 1u, .out = 2u, .in = 2u },
        .max_datagram_size = 1514u,
    };
    vk_usbd_ifs_t ifs[2] = {
        { .class_op = &vk_usbd_cdcncm_control, .class_param = &ncm },
        { .class_op = &vk_usbd_cdcncm_data, .class_param = &ncm },
    };
    vk_usbd_cfg_t cfg = { .num_of_ifs = 2u, .ifs = ifs };
    vk_usbd_dev_t dev = { .num_of_config = 1u, .config = &cfg };

    __CPROVER_assert(vk_usbd_cdcncm_control.init(&dev, &ifs[0]) == VSF_ERR_NONE, "ctrl init");
    __CPROVER_assert(vk_usbd_cdcncm_data.init(&dev, &ifs[1]) == VSF_ERR_NONE, "data init");
    __CPROVER_assert(ncm.ntb_format == VSF_USBD_CDCNCM_NTB_FORMAT_16, "default NTB16");

    dev.ctrl_handler.request.bRequestType = USB_DIR_IN | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    dev.ctrl_handler.request.bRequest = USB_CDCNCM_REQ_GET_NTB_PARAMETERS;
    dev.ctrl_handler.request.wValue = 0u;
    dev.ctrl_handler.request.wIndex = 0u;
    dev.ctrl_handler.request.wLength = 28u;
    __CPROVER_assert(vk_usbd_cdcncm_control.request_prepare(&dev, &ifs[0]) == VSF_ERR_NONE,
                     "GET_NTB_PARAMETERS prepare");
    __CPROVER_assert(dev.ctrl_handler.trans.size == 28u, "28-byte NTB params");

    uint32_t sym_in_size = __ncm_nondet_u32();
    dev.ctrl_handler.request.bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    dev.ctrl_handler.request.bRequest = USB_CDCNCM_REQ_SET_NTB_INPUT_SIZE;
    dev.ctrl_handler.request.wValue = 0u;
    dev.ctrl_handler.request.wIndex = 0u;
    dev.ctrl_handler.request.wLength = 4u;
    __CPROVER_assert(vk_usbd_cdcncm_control.request_prepare(&dev, &ifs[0]) == VSF_ERR_NONE,
                     "SET_NTB_INPUT_SIZE prepare");
    ncm.ctrl_ntb_input_size.dwNtbInMaxSize = cpu_to_le32(sym_in_size);
    vsf_err_t set_err = vk_usbd_cdcncm_control.request_process(&dev, &ifs[0]);
    if ((sym_in_size >= VSF_USBD_CDCNCM_MIN_NTB_IN_SIZE) &&
        (sym_in_size <= VSF_USBD_CDCNCM_CFG_MAX_NTB_IN_SIZE)) {
        __CPROVER_assert(set_err == VSF_ERR_NONE, "valid input size accepted");
        __CPROVER_assert(le32_to_cpu(ncm.ntb_input_size.dwNtbInMaxSize) == sym_in_size,
                         "valid input size committed");
    } else {
        __CPROVER_assert(set_err != VSF_ERR_NONE, "invalid input size rejected");
        __CPROVER_assert(le32_to_cpu(ncm.ntb_input_size.dwNtbInMaxSize) == VSF_USBD_CDCNCM_CFG_MAX_NTB_IN_SIZE,
                         "invalid input size leaves state intact");
    }

    dev.ctrl_handler.request.bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_INTERFACE;
    dev.ctrl_handler.request.bRequest = USB_REQ_SET_INTERFACE;
    dev.ctrl_handler.request.wValue = 1u;
    dev.ctrl_handler.request.wIndex = 1u;
    dev.ctrl_handler.request.wLength = 0u;
    __CPROVER_assert(vk_usbd_cdcncm_data.request_prepare(&dev, &ifs[1]) == VSF_ERR_NONE, "Alt1 prep");
    __CPROVER_assert(vk_usbd_cdcncm_data.request_process(&dev, &ifs[1]) == VSF_ERR_NONE, "Alt1 proc");
    __CPROVER_assert(ncm.is_active && (ncm.data_alt == 1u) && ncm.is_rx_armed, "Alt1 active+rx armed");

    __CPROVER_assert(vk_usbd_cdcncm_data.fini(&dev, &ifs[1]) == VSF_ERR_NONE, "data fini");
    __CPROVER_assert(!ncm.is_active && !ncm.is_rx_armed && !ncm.is_tx_busy, "fini clears active state");
}

static void __cbmc_verify_tx_format_dispatch(void)
{
    vk_usbd_cdcncm_t ncm = {
        .ep = { .notify = 1u, .out = 2u, .in = 2u },
        .max_datagram_size = 1514u,
    };
    vk_usbd_ifs_t ifs[2] = {
        { .class_op = &vk_usbd_cdcncm_control, .class_param = &ncm },
        { .class_op = &vk_usbd_cdcncm_data, .class_param = &ncm },
    };
    vk_usbd_cfg_t cfg = { .num_of_ifs = 2u, .ifs = ifs };
    vk_usbd_dev_t dev = { .num_of_config = 1u, .config = &cfg };

    __CPROVER_assert(vk_usbd_cdcncm_control.init(&dev, &ifs[0]) == VSF_ERR_NONE, "ctrl init");
    __CPROVER_assert(vk_usbd_cdcncm_data.init(&dev, &ifs[1]) == VSF_ERR_NONE, "data init");

    /* Select NTB32 in Alt 0 via SET_NTB_FORMAT(1) */
    dev.ctrl_handler.request.bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    dev.ctrl_handler.request.bRequest = USB_CDCNCM_REQ_SET_NTB_FORMAT;
    dev.ctrl_handler.request.wValue = VSF_USBD_CDCNCM_NTB_FORMAT_32;
    dev.ctrl_handler.request.wIndex = 0u;
    dev.ctrl_handler.request.wLength = 0u;
    __CPROVER_assert(vk_usbd_cdcncm_control.request_prepare(&dev, &ifs[0]) == VSF_ERR_NONE, "fmt32 prep");
    __CPROVER_assert(vk_usbd_cdcncm_control.request_process(&dev, &ifs[0]) == VSF_ERR_NONE, "fmt32 proc");
    __CPROVER_assert(ncm.ntb_format == VSF_USBD_CDCNCM_NTB_FORMAT_32, "ntb_format set to NTB32");

    /* Activate Alt 1 and ensure ntb_format is preserved and TX emits NTH32/NDP32 */
    dev.ctrl_handler.request.bRequestType = USB_DIR_OUT | USB_TYPE_STANDARD | USB_RECIP_INTERFACE;
    dev.ctrl_handler.request.bRequest = USB_REQ_SET_INTERFACE;
    dev.ctrl_handler.request.wValue = 1u;
    dev.ctrl_handler.request.wIndex = 1u;
    dev.ctrl_handler.request.wLength = 0u;
    __CPROVER_assert(vk_usbd_cdcncm_data.request_prepare(&dev, &ifs[1]) == VSF_ERR_NONE, "Alt1 prep");
    __CPROVER_assert(vk_usbd_cdcncm_data.request_process(&dev, &ifs[1]) == VSF_ERR_NONE, "Alt1 proc");
    __CPROVER_assert(ncm.ntb_format == VSF_USBD_CDCNCM_NTB_FORMAT_32, "Alt1 keeps NTB32");

    /* SET_NTB_FORMAT while active must fail */
    dev.ctrl_handler.request.bRequestType = USB_DIR_OUT | USB_TYPE_CLASS | USB_RECIP_INTERFACE;
    dev.ctrl_handler.request.bRequest = USB_CDCNCM_REQ_SET_NTB_FORMAT;
    dev.ctrl_handler.request.wValue = VSF_USBD_CDCNCM_NTB_FORMAT_16;
    __CPROVER_assert(vk_usbd_cdcncm_control.request_prepare(&dev, &ifs[0]) != VSF_ERR_NONE,
                     "SET_NTB_FORMAT rejected in Alt1");

    uint8_t frame[16] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 0x08, 0x00, 0xAA, 0xBB };
    __CPROVER_assert(vk_usbd_cdcncm_send_frame(&ncm, frame, sizeof(frame)) == VSF_ERR_NONE,
                     "send_frame NTB32 succeeds");
    const uint8_t *tx = (const uint8_t *)ncm.ntb_in_buffer;
    __CPROVER_assert(ncm.transact_in.size == 48u + sizeof(frame), "TX size is 48 + frame");
    __CPROVER_assert(__cbmc_get_le32(&tx[0]) == USB_CDCNCM_NTH32_SIG, "TX emits NTH32 sig");
    __CPROVER_assert(__cbmc_get_le32(&tx[16]) == USB_CDCNCM_NDP32_SIG_NOCRC, "TX emits NDP32 sig");
}

int main(void)
{
    uint8_t scenario = __ncm_nondet_u8();
    __CPROVER_assume(scenario <= 5u);

    if (scenario == 0u) {
        __cbmc_verify_ntb16_parser();
    } else if (scenario == 1u) {
        __cbmc_verify_ntb16_builder();
    } else if (scenario == 2u) {
        __cbmc_verify_ctrl_requests();
    } else if (scenario == 3u) {
        __cbmc_verify_ntb32_parser();
    } else if (scenario == 4u) {
        __cbmc_verify_ntb32_builder();
    } else {
        __cbmc_verify_tx_format_dispatch();
    }

    return 0;
}
