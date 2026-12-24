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

/*@ assigns \nothing; */
extern void *vsf_heap_malloc(unsigned int size);
/*@ assigns \nothing; */
extern void vsf_heap_free(void *buffer);

/*@ ghost extern unsigned int vsf_acsl_usbip_urb_sent; */

/*@ requires \valid(urb);
    assigns vsf_acsl_usbip_urb_sent;
    ensures vsf_acsl_usbip_urb_sent == \old(vsf_acsl_usbip_urb_sent) + 1;
*/
extern void __vk_usbip_server_backend_send_urb(vk_usbip_urb_t *urb);

/*@ requires \valid(this_ptr);
    requires \valid(node);
    requires \separated(this_ptr, node);
    assigns this_ptr->head, this_ptr->tail, node->prev, node->next;
    ensures node->prev == \null && node->next == \null;
*/
extern void __vsf_dlist_remove_imp(vsf_dlist_t *this_ptr, vsf_dlist_node_t *node);

#include "component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.c"
