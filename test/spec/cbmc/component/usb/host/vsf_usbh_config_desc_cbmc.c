/* @cbmc-json {"name": "vsf_usbh_config_desc", "group": "component", "flags": ["-DVSF_CBMC_USE_USBH=1", "-DVSF_CBMC_USE_KERNEL=1", "-std=gnu11"], "unwind": 3, "cfg": "usb", "lower_plooc": true} */
/* Direct-include CBMC proof for real source/component/usb/host/vsf_usbh.c:
 * verifies __vk_usbh_parse_config rejects non-USB_DT_CONFIG bDescriptorType
 * (and invalid bLength / wTotalLength headers) with VSF_ERR_FAIL and zero
 * allocations, while a valid USB_DT_CONFIG header proceeds past validation. */

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT
#define __VSF_USBH_CLASS_IMPLEMENT_HUB__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

static uint8_t __cbmc_nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static uint16_t __cbmc_nondet_u16(void)
{
    uint16_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

void *__vsf_cbmc_usbh_malloc(uint_fast32_t size);
void *__vsf_cbmc_usbh_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment);
void __vsf_cbmc_usbh_free(void *buffer);

#include "component/usb/host/vsf_usbh.h"

static vk_usbh_ifs_t __cbmc_ifs[2];
static vk_usbh_ifs_parser_t __cbmc_parser_ifs[2];
static vk_usbh_ifs_alt_parser_t __cbmc_parser_alt[2];
static bool __cbmc_ifs_used;
static bool __cbmc_pifs_used;
static bool __cbmc_palt_used;
static uint32_t __cbmc_alloc_cnt;
static uint32_t __cbmc_free_cnt;

void *__vsf_cbmc_usbh_malloc(uint_fast32_t size)
{
    __cbmc_alloc_cnt++;
    if ((size <= sizeof(__cbmc_ifs[0])) && !__cbmc_ifs_used) {
        __cbmc_ifs_used = true;
        return __cbmc_ifs;
    }
    if ((size <= sizeof(__cbmc_parser_ifs[0])) && !__cbmc_pifs_used) {
        __cbmc_pifs_used = true;
        return __cbmc_parser_ifs;
    }
    if ((size <= sizeof(__cbmc_parser_alt[0])) && !__cbmc_palt_used) {
        __cbmc_palt_used = true;
        return __cbmc_parser_alt;
    }
    __CPROVER_assert(false, "cbmc typed pool sufficient");
    return NULL;
}

void *__vsf_cbmc_usbh_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    return __vsf_cbmc_usbh_malloc(size);
}

void __vsf_cbmc_usbh_free(void *buffer)
{
    if (buffer == __cbmc_ifs) {
        __cbmc_ifs_used = false;
        __cbmc_free_cnt++;
        return;
    }
    if (buffer == __cbmc_parser_ifs) {
        __cbmc_pifs_used = false;
        __cbmc_free_cnt++;
        return;
    }
    if (buffer == __cbmc_parser_alt) {
        __cbmc_palt_used = false;
        __cbmc_free_cnt++;
        return;
    }
}

vsf_gint_state_t vsf_disable_interrupt(void) { return 0u; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t s) { return s; }
vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t ms) { return (vsf_systimer_tick_t)ms; }
vsf_err_t vsf_teda_set_timer(vsf_systimer_tick_t t) { (void)t; return VSF_ERR_NONE; }
vsf_err_t __vsf_teda_cancel_timer(vsf_teda_t *t) { (void)t; return VSF_ERR_NONE; }
vsf_err_t __vsf_eda_init(vsf_eda_t *e, vsf_prio_t p, vsf_eda_feature_t f) { (void)e; (void)p; (void)f; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_fini(vsf_eda_t *e) { (void)e; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_post_evt(vsf_eda_t *e, vsf_evt_t ev) { (void)e; (void)ev; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_post_msg(vsf_eda_t *e, void *m) { (void)e; (void)m; return VSF_ERR_NONE; }
vsf_eda_t *vsf_eda_get_cur(void) { return NULL; }
vsf_err_t vsf_eda_sync_init(vsf_sync_t *s, uint_fast16_t cur, uint_fast16_t max) { (void)s; (void)cur; (void)max; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *s, vsf_timeout_tick_t to) { (void)s; (void)to; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_sync_increase(vsf_sync_t *s) { (void)s; return VSF_ERR_NONE; }

static int __g_cls_param;
static uint32_t __g_probe_cnt;
static void *__mock_cls_probe(vk_usbh_t *u, vk_usbh_dev_t *d, vk_usbh_ifs_parser_t *p) { (void)u; (void)d; (void)p; __g_probe_cnt++; return &__g_cls_param; }
static void __mock_cls_disconnect(vk_usbh_t *u, vk_usbh_dev_t *d, void *p) { (void)u; (void)d; (void)p; }

static const vk_usbh_dev_id_t __mock_dev_ids[] = {
    { .match_ifs_class = true, .bInterfaceClass = 0xFFu },
};

static const vk_usbh_class_drv_t __mock_cls_drv = {
    .name       = "cbmc_cls",
    .dev_id_num = 1u,
    .dev_ids    = __mock_dev_ids,
    .probe      = __mock_cls_probe,
    .disconnect = __mock_cls_disconnect,
};

#include "component/usb/host/vsf_usbh.c"

int main(void)
{
    uint8_t sym_type = __cbmc_nondet_u8();
    uint8_t sym_len = __cbmc_nondet_u8();
    uint16_t sym_total_len = __cbmc_nondet_u16();
    bool bad_hdr = (sym_type != USB_DT_CONFIG) || (sym_len < sizeof(struct usb_config_desc_t)) || (sym_total_len < sym_len);
    if (!bad_hdr) {
        sym_len = 9u;
        sym_total_len = 9u;
    }

    uint8_t cfg[9] = {
        sym_len, sym_type, (uint8_t)(sym_total_len & 0xFFu), (uint8_t)(sym_total_len >> 8),
        0u, 1u, 0u, 0x80u, 50u
    };

    struct usb_device_desc_t dev_desc = {
        .bLength = 18u,
        .bDescriptorType = USB_DT_DEVICE,
        .bNumConfigurations = 1u,
    };

    vk_usbh_dev_t dev = { 0 };
    dev.speed = USB_SPEED_HIGH;
    dev.devnum = 1u;

    vk_usbh_dev_parser_t parser = { 0 };
    parser.desc_device = &dev_desc;
    parser.desc_config = (struct usb_config_desc_t *)cfg;

    vk_usbh_t usbh = { 0 };
    vk_usbh_class_t cls = { 0 };
    cls.drv = &__mock_cls_drv;
    vsf_slist_init(&usbh.class_list);
    vk_usbh_register_class(&usbh, &cls);
    usbh.dev_new = &dev;
    usbh.parser = &parser;

    vsf_err_t err = __vk_usbh_parse_config(&usbh, &parser);

    if (bad_hdr) {
        __CPROVER_assert(err == VSF_ERR_FAIL, "non-USB_DT_CONFIG or invalid header returns VSF_ERR_FAIL");
        __CPROVER_assert(__cbmc_alloc_cnt == 0u, "no allocation on rejected config header");
        __CPROVER_assert(__g_probe_cnt == 0u, "class probe not called on rejected config");
    } else {
        __CPROVER_assert(__cbmc_alloc_cnt == 2u, "valid USB_DT_CONFIG header proceeds past validation");
        __vk_usbh_reset_parser(&parser);
        if (dev.ifs != NULL) {
            __vsf_cbmc_usbh_free(dev.ifs);
        }
        __CPROVER_assert(__cbmc_alloc_cnt == __cbmc_free_cnt, "no memory leak after parser reset");
    }
    return 0;
}
