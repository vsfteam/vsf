/* @acsl-json {"unit": "component_usbip_dcd_in_snapshot", "description": "USB/IP DCD IN buffer snapshot, zero-length/NULL guard, and reset/fini cleanup WP/RTE + mutants", "mode": "wp", "wp_args": ["-acsl-import", "test/spec/acsl/component/usb/driver/dcd/usbip_dcd/usbip_dcd_in_snapshot_contracts.acsl", "-wp-rte", "-rte-no-pointer-call", "-wp-model", "Typed+cast"], "functions": ["__vk_usbip_usbd_ep_snap", "__vk_usbip_usbd_ep_snap_free", "vk_usbip_usbd_fini", "vk_usbip_usbd_reset", "vk_usbip_usbd_ep_transfer_send"], "provers": "qed,alt-ergo,z3", "timeout": 15, "mutants": [{"name": "revert_in_snapshot", "file": "source/component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.c", "old": "    dcd_ep->transfer.mem.buffer = (0 == size) ? buffer : dcd_ep->snap.buffer;", "new": "    dcd_ep->transfer.mem.buffer = buffer;"}, {"name": "snap_zero_len_memcpy", "file": "source/component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.c", "old": "static bool __vk_usbip_usbd_ep_snap(vk_usbip_dcd_ep_t *dcd_ep, const uint8_t *buffer, uint_fast32_t size)\n{\n    if (0 == size) {\n        return true;\n    }", "new": "static bool __vk_usbip_usbd_ep_snap(vk_usbip_dcd_ep_t *dcd_ep, const uint8_t *buffer, uint_fast32_t size)\n{"}, {"name": "reset_skip_snap_free", "file": "source/component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.c", "old": "void vk_usbip_usbd_reset(vk_usbip_dcd_t *usbd, usb_dc_cfg_t *cfg)\n{\n    for (uint_fast8_t i = 0; i < dimof(usbd->ep_out); i++) {\n        __vk_usbip_usbd_ep_snap_free(&usbd->ep_out[i]);\n        __vk_usbip_usbd_ep_snap_free(&usbd->ep_in[i]);\n    }", "new": "void vk_usbip_usbd_reset(vk_usbip_dcd_t *usbd, usb_dc_cfg_t *cfg)\n{\n    for (uint_fast8_t i = 0; i < dimof(usbd->ep_out); i++) {\n        (void)i;\n    }"}, {"name": "fini_skip_snap_free", "file": "source/component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.c", "old": "void vk_usbip_usbd_fini(vk_usbip_dcd_t *usbd)\n{\n    if (NULL == usbd) {\n        return;\n    }\n    for (uint_fast8_t i = 0; i < dimof(usbd->ep_out); i++) {\n        __vk_usbip_usbd_ep_snap_free(&usbd->ep_out[i]);\n        __vk_usbip_usbd_ep_snap_free(&usbd->ep_in[i]);\n    }\n}", "new": "void vk_usbip_usbd_fini(vk_usbip_dcd_t *usbd)\n{\n    if (NULL == usbd) {\n        return;\n    }\n    for (uint_fast8_t i = 0; i < dimof(usbd->ep_out); i++) {\n        (void)i;\n    }\n}"}]} */
#define VSF_ACSL_SERVICE
#define VSF_USE_KERNEL                              ENABLED
#define VSF_OS_CFG_PRIORITY_NUM                     1
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE                 ENABLED
#define VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE          ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER            ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL         DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE     DISABLED
#define VSF_USE_USB                                 ENABLED
#define VSF_USE_USB_DEVICE                          ENABLED
#define VSF_USBD_CFG_USE_EDA                        ENABLED
#define VSF_USBD_CFG_EDA_PRIORITY                   vsf_prio_0
#define VSF_USBD_USE_DCD_USBIP                      ENABLED
#define VSF_USBIP_DCD_CFG_BACKEND                   VSF_USBIP_DCD_CFG_BACKEND_POSIX
#define VSF_USBIP_DCD_CFG_STATISTICS                DISABLED
#define VSF_USBIP_SERVER_CFG_DEBUG                  DISABLED
#define VSF_USBIP_SERVER_CFG_DEBUG_URB              DISABLED
#define VSF_USBIP_SERVER_CFG_DEBUG_TRAFFIC          DISABLED
#define VSF_USB_ASSERT(...)                         VSF_ASSERT(__VA_ARGS__)
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBIP_DCD_CLASS_IMPLEMENT

#include "component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.h"

/*@ ghost extern uint8_t vsf_acsl_snap_pool[4096]; */

/*@ requires 0 < size <= 4096;
    assigns \nothing;
    ensures \result == \null ||
            (\valid((uint8_t *)\result + (0 .. size - 1)) &&
             (uint8_t *)\result == &vsf_acsl_snap_pool[0]);
*/
extern void *vsf_heap_malloc(uint_fast32_t size);

/*@ assigns \nothing; */
extern void vsf_heap_free(void *buffer);

/*@ requires \valid(this_ptr);
    requires \valid(node);
    requires \separated(this_ptr, node);
    assigns this_ptr->head, this_ptr->tail, node->prev, node->next;
    ensures node->prev == \null && node->next == \null;
*/
extern void __vsf_dlist_remove_imp(vsf_dlist_t *this_ptr, vsf_dlist_node_t *node);

/*@ assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_eda_post_msg(vsf_eda_t *this_ptr, void *msg);

#include "component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.c"
