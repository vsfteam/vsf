/* @acsl-json {"description": "MUSB FDRC HCD init null guard & bounded reset timeout WP/RTE + revert-source mutants", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/component/usb/cfg"], "wp_args": ["-acsl-import", "test/spec/acsl/component/usb/driver/otg/musb/fdrc/musb_fdrc_hcd_contracts.acsl", "-wp-rte", "-wp-no-volatile", "-wp-model", "Typed+cast"], "functions": ["__vk_musb_fdrc_hcd_init_evthandler", "__vk_musb_fdrc_hcd_evthandler"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "revert_reset_timeout", "file": "source/component/usb/driver/otg/musb/fdrc/vsf_musb_fdrc_hcd.c", "old": "            } else if (musb->reset_retry < VSF_MUSB_FDRC_HCD_RESET_RETRY_MAX) {\n                musb->reset_retry++;\n                goto delay_another_100ms;\n            } else {\n                if (musb->dev != NULL) {\n                    vk_usbh_disconnect_device((vk_usbh_t *)musb->hcd, musb->dev);\n                    musb->dev = NULL;\n                }\n                reg->Common->FAddr = 0;\n                musb->state = MUSB_FDRC_HCD_STATE_WAIT_CONNECT;\n                reg->Common->IntrUSBE = MUSB_INTRUSBE_CONN;\n                break;\n            }", "new": "            } else {\n                // some device need a really long delay\n                // TODO: add a timeout here\n                goto delay_another_100ms;\n            }"}, {"name": "revert_init_null_guard", "file": "source/component/usb/driver/otg/musb/fdrc/vsf_musb_fdrc_hcd.c", "old": "    vk_musb_fdrc_hcd_t *musb = NULL;\n    vk_musb_fdrc_hcd_param_t *param;\n    vk_musb_fdrc_reg_t *reg = NULL;\n\n    VSF_USB_ASSERT(hcd != NULL);\n    if (hcd->priv != NULL) {\n        musb = hcd->priv;\n        reg = &musb->reg;\n    }\n    param = hcd->param;\n\n    switch (evt) {\n    case VSF_EVT_INIT:\n        hcd->rh_speed = USB_SPEED_FULL;\n        musb = hcd->priv = vsf_usbh_malloc(sizeof(*musb));\n        if (NULL == musb) {\n            VSF_USB_ASSERT(false);\n            return VSF_ERR_NOT_ENOUGH_RESOURCES;\n        }\n        memset(musb, 0, sizeof(*musb));\n        musb->hcd = hcd;\n\n        {\n            usb_hc_ip_cfg_t cfg = {\n                .priority       = param->priority,\n                .irqhandler     = __vk_musb_fdrc_hcd_isrhandler,\n                .param          = musb,\n            };\n            param->op->Init(&cfg);\n        }\n        {\n            vk_musb_fdrc_hc_ip_info_t info;\n            param->op->GetInfo(&info.use_as__usb_hc_ip_info_t);\n            musb->reg.info = info.use_as__vk_musb_fdrc_reg_info_t;\n#if defined(VSF_MUSB_FDRC_NO_EP_IDX) || defined(VSF_MUSB_FDRC_NO_HWFIFO)\n            musb->reg.__cur_ep = 0;\n#endif\n            reg = &musb->reg;\n            vk_musb_fdrc_fifo_init(reg);\n            musb->epnum = info.ep_num;\n            // ep0 is reserved for control transfer\n            musb->ep_out_mask = musb->ep_in_mask = (0xFFFF & ~((1 << musb->epnum) - 1)) | 1;\n        }\n\n        // POWER MUST be cleared in param->op->Init\n//        reg->Common->Power = 0;\n        vk_musb_fdrc_interrupt_init(reg);\n        reg->Common->IntrUSBE = MUSB_INTRUSBE_CONN;\n        reg->Common->IntrTx1E = 1 << 0;      // enable ep0 interrupt\n        reg->Common->DevCtl = MUSB_DEVCTL_SESSION | MUSB_DEVCTL_HOSTREQ;\n        musb->state = MUSB_FDRC_HCD_STATE_WAIT_HOSTMODE;\n        // fall through\n    case VSF_EVT_TIMER:\n        VSF_USB_ASSERT((musb != NULL) && (reg != NULL) && (MUSB_FDRC_HCD_STATE_WAIT_HOSTMODE == musb->state));\n        if ((NULL == musb) || (NULL == reg)) {\n            return VSF_ERR_FAIL;\n        }", "new": "    vk_musb_fdrc_hcd_t *musb;\n    vk_musb_fdrc_hcd_param_t *param;\n    vk_musb_fdrc_reg_t *reg;\n\n    VSF_USB_ASSERT(hcd != NULL);\n    if (hcd->priv != NULL) {\n        musb = hcd->priv;\n        reg = &musb->reg;\n    }\n    param = hcd->param;\n\n    switch (evt) {\n    case VSF_EVT_INIT:\n        hcd->rh_speed = USB_SPEED_FULL;\n        musb = hcd->priv = vsf_usbh_malloc(sizeof(*musb));\n        if (NULL == musb) {\n            VSF_USB_ASSERT(false);\n            return VSF_ERR_NOT_ENOUGH_RESOURCES;\n        }\n        memset(musb, 0, sizeof(*musb));\n        musb->hcd = hcd;\n\n        {\n            usb_hc_ip_cfg_t cfg = {\n                .priority       = param->priority,\n                .irqhandler     = __vk_musb_fdrc_hcd_isrhandler,\n                .param          = musb,\n            };\n            param->op->Init(&cfg);\n        }\n        {\n            vk_musb_fdrc_hc_ip_info_t info;\n            param->op->GetInfo(&info.use_as__usb_hc_ip_info_t);\n            musb->reg.info = info.use_as__vk_musb_fdrc_reg_info_t;\n#if defined(VSF_MUSB_FDRC_NO_EP_IDX) || defined(VSF_MUSB_FDRC_NO_HWFIFO)\n            musb->reg.__cur_ep = 0;\n#endif\n            reg = &musb->reg;\n            vk_musb_fdrc_fifo_init(reg);\n            musb->epnum = info.ep_num;\n            // ep0 is reserved for control transfer\n            musb->ep_out_mask = musb->ep_in_mask = (0xFFFF & ~((1 << musb->epnum) - 1)) | 1;\n        }\n\n        // POWER MUST be cleared in param->op->Init\n//        reg->Common->Power = 0;\n        vk_musb_fdrc_interrupt_init(reg);\n        reg->Common->IntrUSBE = MUSB_INTRUSBE_CONN;\n        reg->Common->IntrTx1E = 1 << 0;      // enable ep0 interrupt\n        reg->Common->DevCtl = MUSB_DEVCTL_SESSION | MUSB_DEVCTL_HOSTREQ;\n        musb->state = MUSB_FDRC_HCD_STATE_WAIT_HOSTMODE;\n        // fall through\n    case VSF_EVT_TIMER:\n        VSF_USB_ASSERT(MUSB_FDRC_HCD_STATE_WAIT_HOSTMODE == musb->state);"}], "unit": "component_musb_fdrc_hcd"} */
#define VSF_USE_KERNEL                              ENABLED
#define VSF_USR_SWI_NUM                             1
#define VSF_OS_CFG_PRIORITY_NUM                     1
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE                 DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC                 ENABLED
#define VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE          ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER            ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL         DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE     DISABLED
#define VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY     DISABLED
#define VSF_OS_CFG_EVTQ_BITSIZE                     3
#define VSF_KERNEL_USE_SIMPLE_SHELL                 ENABLED
#define VSF_USE_USB                                 ENABLED
#define VSF_USE_USB_HOST                            ENABLED
#define VSF_USBH_USE_HCD_MUSB_FDRC                  ENABLED
#define VSF_USBH_CFG_ENABLE_ROOT_HUB                DISABLED
#define VSF_USBH_CFG_ISO_EN                         DISABLED
#define VSF_MUSB_FDRC_DYNAMIC_FIFO                  1
#define VSF_HAL_USE_USBD                            DISABLED
#define VSF_HAL_USE_USBH                            ENABLED
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT_HCD__
#define __VSF_USBH_CLASS_IMPLEMENT_HUB__

#include "vsf_acsl_usb_cfg.h"
#undef VSF_USB_ASSERT
#define VSF_USB_ASSERT(__EXPR) ((void)0)

#include "component/usb/driver/otg/musb/fdrc/vsf_musb_fdrc_hcd.h"
#include "component/usb/driver/otg/musb/fdrc/__vsf_musb_fdrc_common.h"

/*@ ghost extern unsigned int vsf_acsl_timer_set_cnt; */
/*@ ghost extern unsigned int vsf_acsl_disconnect_cnt; */
/*@ ghost extern unsigned int vsf_acsl_new_dev_cnt; */
extern void *vsf_acsl_musb_hcd;

/*@ requires ptr != \null;
    assigns \result \from ptr, vsf_acsl_musb_hcd;
    ensures \result == vsf_acsl_musb_hcd;
*/
extern void *vsf_acsl_container_teda(const void *ptr);

#undef vsf_container_of
#define vsf_container_of(__ptr, __type, __member)                               \
    ((__type *)_Generic((__ptr),                                                \
        vsf_eda_t *: vsf_acsl_container_teda(__ptr),                            \
        default: ((char *)(__ptr) - __builtin_offsetof(__type, __member))))

/*@ assigns \nothing; */
extern void *vsf_heap_malloc(uint_fast32_t size);
/*@ assigns \nothing; */
extern void vsf_heap_free(void *buffer);

/*@ assigns \nothing;
    ensures \result == time_ms;
*/
extern vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms);

/*@ requires vsf_acsl_timer_set_cnt < 0xFFFFFFFFu;
    assigns vsf_acsl_timer_set_cnt;
    ensures vsf_acsl_timer_set_cnt == \old(vsf_acsl_timer_set_cnt) + 1;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_teda_set_timer(vsf_systimer_tick_t tick);

/*@ assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_teda_cancel_timer(void);

/*@ assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t __vsf_eda_init(vsf_eda_t *pthis, vsf_prio_t priority, vsf_eda_feature_t feature);

/*@ assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_eda_post_evt(vsf_eda_t *pthis, vsf_evt_t evt);

/*@ assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_eda_post_msg(vsf_eda_t *pthis, void *msg);

/*@ assigns \nothing; */
extern void *vsf_eda_get_cur_msg(void);

/*@ assigns \nothing; */
extern vsf_sched_lock_status_t vsf_forced_sched_lock(void);
/*@ assigns \nothing; */
extern void vsf_forced_sched_unlock(vsf_sched_lock_status_t state);
/*@ assigns \nothing; */
extern int_fast8_t vsf_ffs32(uint_fast32_t value);
/*@ assigns \nothing; */
extern int_fast8_t vsf_ffz32(uint_fast32_t value);

/*@ assigns \nothing; */
extern void vk_usbh_hcd_urb_free_buffer(vk_usbh_hcd_urb_t *urb);
/*@ assigns \nothing; */
extern void vk_usbh_hcd_urb_complete(vk_usbh_hcd_urb_t *urb);

/*@ requires vsf_acsl_new_dev_cnt < 0xFFFFFFFFu;
    assigns vsf_acsl_new_dev_cnt;
    ensures vsf_acsl_new_dev_cnt == \old(vsf_acsl_new_dev_cnt) + 1;
*/
extern vk_usbh_dev_t *vk_usbh_new_device(vk_usbh_t *usbh, enum usb_device_speed_t speed,
                                         vk_usbh_dev_t *dev_hub, uint_fast8_t idx);

/*@ requires vsf_acsl_disconnect_cnt < 0xFFFFFFFFu;
    assigns vsf_acsl_disconnect_cnt;
    ensures vsf_acsl_disconnect_cnt == \old(vsf_acsl_disconnect_cnt) + 1;
*/
extern void vk_usbh_disconnect_device(vk_usbh_t *usbh, vk_usbh_dev_t *dev);

/*@ assigns \nothing; */
extern uint_fast8_t vk_musb_fdrc_set_ep(vk_musb_fdrc_reg_t *reg, uint_fast8_t ep);
/*@ assigns \nothing; */
extern void vk_musb_fdrc_set_mask(volatile uint8_t *reg, uint_fast8_t ep);
/*@ assigns \nothing; */
extern void vk_musb_fdrc_clear_mask(volatile uint8_t *reg, uint_fast8_t ep);
/*@ assigns \nothing; */
extern uint16_t vk_musb_fdrc_get_mask(volatile uint8_t *reg);
/*@ assigns \nothing; */
extern void vk_musb_fdrc_interrupt_init(vk_musb_fdrc_reg_t *reg);
/*@ assigns \nothing; */
extern void vk_musb_fdrc_fifo_init(vk_musb_fdrc_reg_t *reg);
/*@ assigns \nothing; */
extern uint_fast16_t vk_musb_fdrc_rx_fifo_size(vk_musb_fdrc_reg_t *reg, uint_fast8_t ep);
/*@ assigns \nothing; */
extern uint16_t vk_musb_fdrc_set_fifo(vk_musb_fdrc_reg_t *reg, uint_fast8_t ep, usb_ep_type_t type,
                                      uint16_t pos, uint_fast16_t size, uint_fast8_t size_msk);
/*@ assigns \nothing; */
extern void vk_musb_fdrc_read_fifo(vk_musb_fdrc_reg_t *reg, uint_fast8_t ep, uint8_t *buffer, uint_fast16_t size);
/*@ assigns \nothing; */
extern void vk_musb_fdrc_write_fifo(vk_musb_fdrc_reg_t *reg, uint_fast8_t ep, uint8_t *buffer, uint_fast16_t size);

#include "component/usb/driver/otg/musb/fdrc/vsf_musb_fdrc_hcd.c"

void *vsf_acsl_musb_hcd = NULL;
