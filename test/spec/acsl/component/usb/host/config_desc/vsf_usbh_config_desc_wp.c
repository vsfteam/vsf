/* @acsl-json {"unit": "component_usbh_config_desc", "description": "USB host configuration descriptor type and header bounds WP/RTE + wrong-type acceptance mutant", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/component/usb/host/config_desc"], "wp_args": ["-acsl-import", "test/spec/acsl/component/usb/host/config_desc/vsf_usbh_config_desc.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["__vk_usbh_parse_config"], "provers": "qed,alt-ergo,z3", "timeout": 20, "mutants": [{"name": "usbh_parse_config_wrong_type_none", "file": "source/component/usb/host/vsf_usbh.c", "old": "    if (    (desc_header->bDescriptorType != USB_DT_CONFIG)\n        ||  (desc_header->bLength < sizeof(*desc_config))\n        ||  (size < desc_header->bLength)) {\n        return VSF_ERR_FAIL;\n    }", "new": "    if (desc_header->bDescriptorType != USB_DT_CONFIG) {\n        return VSF_ERR_NONE;\n    }"}]} */
#define __OOC_DEBUG__ 1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___
#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT
#define __VSF_USBH_CLASS_IMPLEMENT_HUB__

#include "./vsf_usr_cfg.h"
#include "component/usb/host/vsf_usbh.h"

/*@ ghost int vsf_acsl_cfg_alloc_cnt = 0; */

static uint8_t __acsl_cfg_buf_a[256];
static uint8_t __acsl_cfg_buf_b[256];
static uint8_t __acsl_cfg_turn = 0;

/*@ assigns \nothing; */
static void *__vsf_acsl_memset(void *dst, int c, size_t n)
{
    (void)c;
    (void)n;
    return dst;
}
#define memset __vsf_acsl_memset

/*@ assigns vsf_acsl_cfg_alloc_cnt, __acsl_cfg_turn;
    ensures \result == \null || \result == (void *)__acsl_cfg_buf_a || \result == (void *)__acsl_cfg_buf_b;
    ensures \result == \null || size == 0 || \valid((char *)\result + (0 .. size - 1));
    ensures size <= sizeof(__acsl_cfg_buf_a) ==> \result != \null;
    ensures \result == \null ==> vsf_acsl_cfg_alloc_cnt == \old(vsf_acsl_cfg_alloc_cnt);
*/
void *__vsf_acsl_usbh_malloc(uint_fast32_t size)
{
    if (size > sizeof(__acsl_cfg_buf_a)) {
        return NULL;
    }
    /*@ ghost vsf_acsl_cfg_alloc_cnt++; */
    __acsl_cfg_turn ^= 1u;
    return __acsl_cfg_turn ? __acsl_cfg_buf_a : __acsl_cfg_buf_b;
}

/*@ assigns vsf_acsl_cfg_alloc_cnt, __acsl_cfg_turn;
    ensures \result == \null || \result == (void *)__acsl_cfg_buf_a || \result == (void *)__acsl_cfg_buf_b;
    ensures \result == \null || size == 0 || \valid((char *)\result + (0 .. size - 1));
    ensures size <= sizeof(__acsl_cfg_buf_a) ==> \result != \null;
*/
void *__vsf_acsl_usbh_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    return __vsf_acsl_usbh_malloc(size);
}

/*@ assigns \nothing; */
void __vsf_acsl_usbh_free(void *buffer) { (void)buffer; }
/*@ assigns \nothing; */
vsf_gint_state_t vsf_disable_interrupt(void) { return 0u; }
/*@ assigns \nothing; */
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t s) { return s; }
/*@ assigns \nothing; */
vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t ms) { return (vsf_systimer_tick_t)ms; }
/*@ assigns \nothing; */
vsf_err_t __vsf_eda_init(vsf_eda_t *e, vsf_prio_t p, vsf_eda_feature_t f) { (void)e; (void)p; (void)f; return VSF_ERR_NONE; }
/*@ assigns \nothing; */
vsf_err_t vsf_eda_fini(vsf_eda_t *e) { (void)e; return VSF_ERR_NONE; }
/*@ assigns \nothing; */
vsf_err_t vsf_teda_set_timer(vsf_systimer_tick_t t) { (void)t; return VSF_ERR_NONE; }
/*@ assigns \nothing; */
vsf_err_t __vsf_teda_cancel_timer(vsf_teda_t *t) { (void)t; return VSF_ERR_NONE; }
/*@ assigns \nothing; */
vsf_err_t vsf_eda_post_evt(vsf_eda_t *e, vsf_evt_t ev) { (void)e; (void)ev; return VSF_ERR_NONE; }
/*@ assigns \nothing; */
vsf_err_t vsf_eda_post_msg(vsf_eda_t *e, void *m) { (void)e; (void)m; return VSF_ERR_NONE; }
/*@ assigns \nothing; */
vsf_eda_t *vsf_eda_get_cur(void) { return NULL; }
/*@ assigns \nothing; */
vsf_err_t vsf_eda_sync_init(vsf_sync_t *s, uint_fast16_t cur, uint_fast16_t max) { (void)s; (void)cur; (void)max; return VSF_ERR_NONE; }
/*@ assigns \nothing; */
vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *s, vsf_timeout_tick_t to) { (void)s; (void)to; return VSF_ERR_NONE; }
/*@ assigns \nothing; */
vsf_err_t vsf_eda_sync_increase(vsf_sync_t *s) { (void)s; return VSF_ERR_NONE; }
/*@ assigns \nothing; */
int_fast32_t __vsf_bitmap_ffz(uintalu_t *bitmap_ptr, int_fast32_t bit_size) { (void)bitmap_ptr; (void)bit_size; return 1; }

#include "component/usb/host/vsf_usbh.c"
