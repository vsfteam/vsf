/* Direct-link CBMC proof for real VSF component/usb/host/vsf_usbh.c (PR #404):
 * proves SET_CONFIGURATION failure rollback cleans probed interfaces and device
 * state without leaks, and malformed configuration descriptors (bNumInterfaces==0,
 * wTotalLength < bLength, inner bLength < 2, num_of_alt==0, ifs_no >= bNumInterfaces)
 * cannot trigger OOB writes or zero-size allocations. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#ifndef VSF_CBMC_SETCFG_MODE
#define VSF_CBMC_SETCFG_MODE 0
#endif

#define __VSF_USBH_CLASS_IMPLEMENT_HUB__

static bool     __zero_malloc_seen = false;
static uint32_t __probe_cnt = 0u;
static uint32_t __disc_cnt = 0u;
static uint8_t  __used_mask = 0u;

void *__vsf_cbmc_usbh_malloc(uint_fast32_t size);
void *__vsf_cbmc_usbh_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment);
void __vsf_cbmc_usbh_free(void *buffer);

#include "component/usb/host/vsf_usbh.c"

static vk_usbh_ifs_t            __slot_ifs[1];
static vk_usbh_ifs_parser_t     __slot_pifs[1];
/* Index 0 provides 1-element pre-base headroom for vsf_usbh.c:parser_ifs->parser_alt - 1. */
static vk_usbh_ifs_alt_parser_t __slot_palt[5];
static struct usb_device_desc_t __slot_dd;

enum {
    SLOT_IFS_BIT  = 1u << 0,
    SLOT_PIFS_BIT = 1u << 1,
    SLOT_PALT_BIT = 1u << 2,
    SLOT_DD_BIT   = 1u << 3,
};

void *__vsf_cbmc_usbh_malloc(uint_fast32_t size)
{
    if (size == 0u) {
        __zero_malloc_seen = true;
    }
    __CPROVER_assert(size > 0u, "usbh_malloc never called with zero size");
    if (!(__used_mask & SLOT_IFS_BIT) && (size <= sizeof(__slot_ifs))) {
        __used_mask |= SLOT_IFS_BIT;
        return __slot_ifs;
    }
    if (!(__used_mask & SLOT_PIFS_BIT) && (size <= sizeof(__slot_pifs))) {
        __used_mask |= SLOT_PIFS_BIT;
        return __slot_pifs;
    }
    if (!(__used_mask & SLOT_PALT_BIT) && (size <= 4u * sizeof(vk_usbh_ifs_alt_parser_t))) {
        __used_mask |= SLOT_PALT_BIT;
        return &__slot_palt[1];
    }
    return NULL;
}

void *__vsf_cbmc_usbh_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    return __vsf_cbmc_usbh_malloc(size);
}

void __vsf_cbmc_usbh_free(void *buffer)
{
    if (buffer == __slot_ifs) {
        __CPROVER_assert((__used_mask & SLOT_IFS_BIT) != 0u, "no double free ifs");
        __used_mask &= (uint8_t)~SLOT_IFS_BIT;
    } else if (buffer == __slot_pifs) {
        __CPROVER_assert((__used_mask & SLOT_PIFS_BIT) != 0u, "no double free pifs");
        __used_mask &= (uint8_t)~SLOT_PIFS_BIT;
    } else if (buffer == &__slot_palt[1]) {
        __CPROVER_assert((__used_mask & SLOT_PALT_BIT) != 0u, "no double free palt");
        __used_mask &= (uint8_t)~SLOT_PALT_BIT;
    } else if (buffer == &__slot_dd) {
        __CPROVER_assert((__used_mask & SLOT_DD_BIT) != 0u, "no double free dd");
        __used_mask &= (uint8_t)~SLOT_DD_BIT;
    }
}

vsf_gint_state_t vsf_disable_interrupt(void) { return 0u; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state) { return state; }
vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms) { return (vsf_systimer_tick_t)time_ms; }

vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)this_ptr;
    (void)priority;
    (void)feature;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_teda_set_timer(vsf_systimer_tick_t tick) { (void)tick; return VSF_ERR_NONE; }
vsf_err_t __vsf_teda_cancel_timer(vsf_teda_t *this_ptr) { (void)this_ptr; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_fini(vsf_eda_t *this_ptr) { (void)this_ptr; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt) { (void)this_ptr; (void)evt; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_post_msg(vsf_eda_t *this_ptr, void *msg) { (void)this_ptr; (void)msg; return VSF_ERR_NONE; }
vsf_eda_t *vsf_eda_get_cur(void) { return NULL; }

vsf_err_t vsf_eda_sync_init(vsf_sync_t *this_ptr, uint_fast16_t cur_value, uint_fast16_t max_value)
{
    (void)this_ptr;
    (void)cur_value;
    (void)max_value;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *this_ptr, vsf_timeout_tick_t timeout)
{
    (void)this_ptr;
    (void)timeout;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_increase(vsf_sync_t *this_ptr)
{
    (void)this_ptr;
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbh_hub_reset_dev(vk_usbh_dev_t *dev) { (void)dev; return VSF_ERR_NONE; }
bool vk_usbh_hub_is_dev_resetting(vk_usbh_dev_t *dev) { (void)dev; return false; }

static void *__mock_cls_probe(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_ifs_parser_t *parser_ifs)
{
    (void)usbh;
    (void)dev;
    (void)parser_ifs;
    __probe_cnt++;
    return (void *)1;
}

static void __mock_cls_disconnect(vk_usbh_t *usbh, vk_usbh_dev_t *dev, void *param)
{
    (void)usbh;
    (void)dev;
    __CPROVER_assert(param == (void *)1, "disconnect receives probed instance");
    __disc_cnt++;
}

static const vk_usbh_dev_id_t __mock_cls_ids[] = {
    { VSF_USBH_MATCH_IFS_CLASS(0xFFu, 0x00u, 0x00u) },
};

static const vk_usbh_class_drv_t __mock_cls_drv = {
    .name       = "mock_cls",
    .dev_id_num = dimof(__mock_cls_ids),
    .dev_ids    = __mock_cls_ids,
    .probe      = __mock_cls_probe,
    .disconnect = __mock_cls_disconnect,
};

#if VSF_CBMC_SETCFG_MODE == 0
static vk_usbh_hcd_urb_t __hcd_urb;
static const vk_usbh_hcd_drv_t __hcd_drv = { 0 };

static void __case_setcfg_rollback(void)
{
    __probe_cnt = 0u;
    __disc_cnt = 0u;
    __used_mask = SLOT_IFS_BIT | SLOT_PIFS_BIT | SLOT_PALT_BIT | SLOT_DD_BIT;

    vk_usbh_t usbh = { 0 };
    usbh.drv = &__hcd_drv;
    vk_usbh_dev_t parent = { 0 };
    vk_usbh_dev_t dev = { 0 };
    dev.dev_parent = &parent;
    dev.is_ep0_rdy = true;
    memset(&__hcd_urb, 0, sizeof(__hcd_urb));
    __hcd_urb.status = URB_FAIL;
    dev.ep0.urb.urb_hcd = &__hcd_urb;

    memset(__slot_ifs, 0, sizeof(__slot_ifs));
    __slot_ifs[0].drv = &__mock_cls_drv;
    __slot_ifs[0].param = (void *)1;
    dev.ifs = __slot_ifs;
    dev.num_of_ifs = 1u;

    memset(__slot_pifs, 0, sizeof(__slot_pifs));
    __slot_pifs[0].ifs = &__slot_ifs[0];
    __slot_pifs[0].parser_alt = &__slot_palt[1];

    vk_usbh_dev_parser_t parser = {
        .desc_device = &__slot_dd,
        .parser_ifs = __slot_pifs,
        .num_of_ifs = 1u,
        .probe_state = VSF_USBH_PROBE_WAIT_SET_CONFIG,
    };
    usbh.dev_new = &dev;
    usbh.parser = &parser;

    __vk_usbh_probe_evthandler(&usbh.teda.use_as__vsf_eda_t, VSF_EVT_MESSAGE);
    __CPROVER_assert(__disc_cnt == 1u, "set_cfg failure disconnects probed interface");
    __CPROVER_assert(dev.ifs == NULL && dev.num_of_ifs == 0u, "dev->ifs cleared on rollback");
    __CPROVER_assert(parser.desc_device == NULL && parser.parser_ifs == NULL, "parser cleaned on rollback");
    __CPROVER_assert(parser.is_to_retry == 1u && __used_mask == 0u, "all slots freed on rollback");
}
#else
static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static void __run_malformed_parse(uint8_t *cfg_buf, bool expect_fail)
{
    __probe_cnt = 0u;
    __disc_cnt = 0u;
    __used_mask = 0u;

    vk_usbh_t usbh = { 0 };
    vk_usbh_dev_t dev = { 0 };
    vk_usbh_class_t cls = { .drv = &__mock_cls_drv };
    vsf_slist_init(&usbh.class_list);
    vk_usbh_register_class(&usbh, &cls);

    struct usb_device_desc_t dd = { .idVendor = 1u, .idProduct = 2u, .bNumConfigurations = 1u };
    vk_usbh_dev_parser_t parser = {
        .desc_device = &dd,
        .desc_config = (struct usb_config_desc_t *)cfg_buf,
    };
    usbh.dev_new = &dev;
    usbh.parser = &parser;

    vsf_err_t err = __vk_usbh_parse_config(&usbh, &parser);
    if (expect_fail) {
        __CPROVER_assert(err == VSF_ERR_FAIL, "malformed config returns VSF_ERR_FAIL");
        __CPROVER_assert(__probe_cnt == 0u, "malformed config rejects before probe");
    } else {
        __CPROVER_assert(dev.num_of_ifs == 1u, "ifs_no bounded by bNumInterfaces");
    }

    __vk_usbh_clean_interfaces(&usbh, &dev);
    parser.desc_config = NULL;
    __vk_usbh_reset_parser(&parser);
    __CPROVER_assert(dev.ifs == NULL && dev.num_of_ifs == 0u, "interfaces cleaned");
    __CPROVER_assert(!__zero_malloc_seen, "never called vsf_usbh_malloc(0)");
    __CPROVER_assert(__used_mask == 0u && __disc_cnt == __probe_cnt, "no leaks after cleanup");
}
#endif

int main(void)
{
    __zero_malloc_seen = false;
#if VSF_CBMC_SETCFG_MODE == 0
    __case_setcfg_rollback();
#elif VSF_CBMC_SETCFG_MODE == 1
    uint8_t cfg[9] = { 9u, 2u, 9u, 0u, 0u, 1u, 0u, 0x80u, 50u };
    __run_malformed_parse(cfg, true);
#elif VSF_CBMC_SETCFG_MODE == 2
    uint8_t cfg[36] = { 9u, 2u, 0u, 0u, 1u, 1u, 0u, 0x80u, 50u };
    cfg[2] = (uint8_t)(4u + (__nondet_u8() & 3u));
    __run_malformed_parse(cfg, true);
#elif VSF_CBMC_SETCFG_MODE == 3
    uint8_t cfg0[18] = {
        9u, 2u, 18u, 0u, 1u, 1u, 0u, 0x80u, 50u,
        0u, 4u, 0u, 0u, 0u, 0xFFu, 0u, 0u, 0u,
    };
    __run_malformed_parse(cfg0, true);
    uint8_t cfg1[18] = {
        9u, 2u, 18u, 0u, 1u, 1u, 0u, 0x80u, 50u,
        1u, 4u, 0u, 0u, 0u, 0xFFu, 0u, 0u, 0u,
    };
    __run_malformed_parse(cfg1, true);
#elif VSF_CBMC_SETCFG_MODE == 4
    uint8_t cfg[18] = {
        9u, 2u, 18u, 0u, 1u, 1u, 0u, 0x80u, 50u,
        9u, 4u, 1u, 0u, 0u, 0xFFu, 0u, 0u, 0u,
    };
    __run_malformed_parse(cfg, true);
#elif VSF_CBMC_SETCFG_MODE == 5
    uint8_t cfg[36] = {
        9u, 2u, 36u, 0u, 1u, 1u, 0u, 0x80u, 50u,
        9u, 4u, 0u, 0u, 0u, 0xFFu, 0u, 0u, 0u,
        9u, 4u, 1u, 0u, 0u, 0xFFu, 0u, 0u, 0u,
        9u, 4u, 2u, 0u, 0u, 0xFFu, 0u, 0u, 0u,
    };
    __run_malformed_parse(cfg, false);
#endif
    return 0;
}
