/* @cbmc-json {"sources": ["source/component/usb/device/class/UVC/vsf_usbd_UVC.c"], "flags": ["-DVSF_CBMC_USE_USBD=1", "-DVSF_CBMC_USE_USBD_UVC=1", "-DVSF_CBMC_USE_KERNEL=1", "-std=gnu11"], "unwind": 4, "cfg": "usb_ext", "lower_plooc": true} */
/* Direct-link CBMC proof for real VSF component/usb/device/class/UVC/vsf_usbd_UVC.c:
 * 1. vk_usbd_uvc_send_packet guards against uvc->dev == NULL (VSF_ERR_NOT_READY),
 *    in-flight trans_in.size != 0 (VSF_ERR_BUSY), and clears trans_in.size on
 *    vk_usbd_ep_send failure so the stream does not wedge.
 * 2. __vk_usbd_uvc_vs_class_init and __vk_usbd_uvc_class_fini bind/clear dev, ifs,
 *    and trans_in.size cleanly.
 * 3. <= 4B inline control buffer bounds: size <= 4 (including 4B) uses inline
 *    &value->uval32 / &control->cur.uval8 (never dereferencing uval32 as pointer),
 *    while size > 4 uses .buffer; unsupported GET requests return VSF_ERR_FAIL. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBD_CLASS_IMPLEMENT
#define __VSF_USBD_UVC_CLASS_IMPLEMENT
#include "component/usb/device/vsf_usbd.h"
#include "component/usb/device/class/UVC/vsf_usbd_UVC.h"

static vsf_eda_t __uvc_dummy_eda;
static vsf_err_t __uvc_ep_send_ret = VSF_ERR_NONE;
static uint32_t __uvc_ep_send_cnt = 0u;
static uint32_t __uvc_on_set_cnt = 0u;

vsf_gint_state_t vsf_disable_interrupt(void) { return 0u; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state) { return state; }
vsf_eda_t *vsf_eda_get_cur(void) { return &__uvc_dummy_eda; }

vsf_err_t vk_usbd_ep_send(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    (void)dev;
    (void)trans;
    __uvc_ep_send_cnt++;
    return __uvc_ep_send_ret;
}

static void __uvc_cbmc_on_set(vk_usbd_uvc_control_t *control)
{
    (void)control;
    __uvc_on_set_cnt++;
}

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static uint16_t __nondet_u16(void)
{
    uint16_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static void __verify_send_packet_and_fini(
    vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs_vs, vk_usbd_uvc_t *uvc)
{
    uint8_t pkt[16] = { 0 };
    uint16_t sz = __nondet_u16();
    __CPROVER_assume((sz >= 1u) && (sz <= sizeof(pkt)));

    __CPROVER_assert(vk_usbd_uvc_send_packet(uvc, pkt, sz) == VSF_ERR_NOT_READY,
                     "send_packet before init returns NOT_READY");
    __CPROVER_assert(__uvc_ep_send_cnt == 0u, "NOT_READY does not call ep_send");

    __CPROVER_assert(vk_usbd_uvc_stream_class.init(dev, ifs_vs) == VSF_ERR_NONE, "VS init succeeds");
    __CPROVER_assert((uvc->dev == dev) && (uvc->ifs == ifs_vs), "VS init binds dev and ifs");

    bool fail_send = (__nondet_u8() & 1u) != 0u;
    __uvc_ep_send_ret = fail_send ? VSF_ERR_FAIL : VSF_ERR_NONE;
    vsf_err_t err = vk_usbd_uvc_send_packet(uvc, pkt, sz);
    __CPROVER_assert(__uvc_ep_send_cnt == 1u, "ep_send called once");

    if (fail_send) {
        __CPROVER_assert(err == VSF_ERR_FAIL, "send_packet propagates ep_send error");
        __CPROVER_assert(uvc->trans_in.use_as__vsf_mem_t.size == 0u,
                         "send_packet clears size on failure");
        __uvc_ep_send_ret = VSF_ERR_NONE;
        __CPROVER_assert(vk_usbd_uvc_send_packet(uvc, pkt, sz) == VSF_ERR_NONE,
                         "retry succeeds after failed send cleared size");
    } else {
        __CPROVER_assert(err == VSF_ERR_NONE, "send_packet succeeds");
        __CPROVER_assert(uvc->trans_in.use_as__vsf_mem_t.size == sz, "trans_in size tracks packet");
        __CPROVER_assert(vk_usbd_uvc_send_packet(uvc, pkt, sz) == VSF_ERR_BUSY,
                         "in-flight trans_in rejects concurrent send_packet with BUSY");
    }

    __CPROVER_assert(vk_usbd_uvc_stream_class.fini(dev, ifs_vs) == VSF_ERR_NONE, "VS fini succeeds");
    __CPROVER_assert((uvc->dev == NULL) && (uvc->ifs == NULL), "fini clears dev and ifs");
    __CPROVER_assert(uvc->trans_in.use_as__vsf_mem_t.size == 0u, "fini clears trans_in size");
    __CPROVER_assert(vk_usbd_uvc_send_packet(uvc, pkt, sz) == VSF_ERR_NOT_READY,
                     "send_packet after fini returns NOT_READY");
}

static void __verify_inline_ctrl_bounds(
    vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs_vc, vk_usbd_uvc_control_info_t *cinfo,
    vk_usbd_uvc_control_t *ctrl)
{
    uint8_t ext_cur[8] = { 0 };
    uint8_t ext_def[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    uint8_t sz_sel = __nondet_u8();
    __CPROVER_assume(sz_sel <= 4u);
    static const uint16_t sizes[5] = { 1u, 2u, 3u, 4u, 8u };
    uint16_t csize = sizes[sz_sel];

    cinfo->selector = 0x02u;
    cinfo->size = csize;
    cinfo->on_set = __uvc_cbmc_on_set;
    if (csize <= 4u) {
        cinfo->def.uval32 = 0x11223344u;
        ctrl->cur.uval32 = 0x55667788u;
    } else {
        cinfo->def.buffer = ext_def;
        ctrl->cur.buffer = ext_cur;
    }

    uint8_t req_sel = __nondet_u8();
    __CPROVER_assume(req_sel <= 4u);
    static const uint8_t reqs[5] = {
        USB_UVC_REQ_GET | USB_UVC_REQ_CUR,
        USB_UVC_REQ_GET | USB_UVC_REQ_DEF,
        USB_UVC_REQ_SET | USB_UVC_REQ_CUR,
        USB_UVC_REQ_GET | USB_UVC_REQ_RES,
        USB_UVC_REQ_GET | 0x7Fu,
    };
    uint8_t breq = reqs[req_sel];

    dev->ctrl_handler.request = (struct usb_ctrlrequest_t){
        .bRequestType = (uint8_t)(((breq & USB_UVC_REQ_GET) ? USB_DIR_IN : USB_DIR_OUT) |
                                  USB_TYPE_CLASS | USB_RECIP_INTERFACE),
        .bRequest = breq,
        .wValue = (uint16_t)(0x02u << 8u),
        .wIndex = (uint16_t)(0x01u << 8u),
        .wLength = csize,
    };

    vsf_err_t err = vk_usbd_uvc_control_class.request_prepare(dev, ifs_vc);
    if (req_sel >= 3u) {
        __CPROVER_assert(err == VSF_ERR_FAIL, "unsupported GET request fails");
        return;
    }

    __CPROVER_assert(err == VSF_ERR_NONE, "supported UVC request prepare succeeds");
    uint8_t *buf = dev->ctrl_handler.trans.use_as__vsf_mem_t.buffer;
    uint32_t tsize = dev->ctrl_handler.trans.use_as__vsf_mem_t.size;
    __CPROVER_assert(tsize == csize, "trans size matches control size");
    if (csize <= 4u) {
        uint8_t *expected = (req_sel == 1u) ? (uint8_t *)&cinfo->def.uval32 : &ctrl->cur.uval8;
        __CPROVER_assert(buf == expected, "<=4B control uses inline value storage");
        uint8_t probe = buf[csize - 1u];
        (void)probe;
    } else {
        uint8_t *expected = (req_sel == 1u) ? ext_def : ext_cur;
        __CPROVER_assert(buf == expected, ">4B control uses external buffer");
    }

    if (req_sel == 2u) {
        __CPROVER_assert(vk_usbd_uvc_control_class.request_process(dev, ifs_vc) == VSF_ERR_NONE,
                         "SET_CUR process succeeds");
        __CPROVER_assert(__uvc_on_set_cnt == 1u, "SET_CUR invokes on_set");
    }
}

int main(void)
{
    vk_usbd_uvc_control_info_t cinfo = { 0 };
    vk_usbd_uvc_control_t ctrl = { .info = &cinfo };
    vk_usbd_uvc_entity_t entity = { .id = 1u, .control_num = 1u, .control = &ctrl };
    vk_usbd_uvc_t uvc = { .ep_in = 0x81u, .entity_num = 1u, .entity = &entity };
    vk_usbd_ifs_t ifs[2] = {
        { .class_op = &vk_usbd_uvc_control_class, .class_param = &uvc },
        { .class_op = &vk_usbd_uvc_stream_class, .class_param = &uvc },
    };
    vk_usbd_cfg_t cfg = { .num_of_ifs = 2u, .ifs = ifs };
    vk_usbd_dev_t dev = { .num_of_config = 1u, .config = &cfg };

    uint8_t scenario = __nondet_u8();
    __CPROVER_assume(scenario <= 1u);
    if (scenario == 0u) {
        __verify_send_packet_and_fini(&dev, &ifs[1], &uvc);
    } else {
        __CPROVER_assert(vk_usbd_uvc_control_class.init(&dev, &ifs[0]) == VSF_ERR_NONE,
                         "VC init succeeds");
        __verify_inline_ctrl_bounds(&dev, &ifs[0], &cinfo, &ctrl);
    }
    return 0;
}
