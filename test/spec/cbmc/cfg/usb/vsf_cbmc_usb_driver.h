#ifndef __VSF_HEADER_ONLY_SHOW_ARCH_INFO__
#ifndef VSF_CBMC_VSF_USB_DRIVER_H
#define VSF_CBMC_VSF_USB_DRIVER_H

#include "hal/driver/common/template/vsf_template_usb.h"

#if defined(VSF_CBMC_USE_USBD_STREAM)
typedef struct cbmc_dcd_obj_t {
    uint8_t dummy;
} cbmc_dcd_obj_t;
extern cbmc_dcd_obj_t g_cbmc_dcd_obj;
extern vsf_err_t cbmc_dcd_init(cbmc_dcd_obj_t *obj, usb_dc_cfg_t *cfg);
extern void cbmc_dcd_fini(cbmc_dcd_obj_t *obj);
extern void cbmc_dcd_reset(cbmc_dcd_obj_t *obj, usb_dc_cfg_t *cfg);
extern void cbmc_dcd_connect(cbmc_dcd_obj_t *obj);
extern void cbmc_dcd_disconnect(cbmc_dcd_obj_t *obj);
extern void cbmc_dcd_wakeup(cbmc_dcd_obj_t *obj, bool set);
extern void cbmc_dcd_set_address(cbmc_dcd_obj_t *obj, uint_fast8_t addr);
extern void cbmc_dcd_get_setup(cbmc_dcd_obj_t *obj, uint8_t *buffer);
extern void cbmc_dcd_status_stage(cbmc_dcd_obj_t *obj, bool is_in);
extern vsf_err_t cbmc_dcd_ep_add(cbmc_dcd_obj_t *obj, uint_fast8_t ep, usb_ep_type_t type, uint_fast16_t size);
extern uint_fast8_t cbmc_dcd_ep_get_feature(cbmc_dcd_obj_t *obj, uint_fast8_t ep, uint_fast8_t feature);
extern uint_fast16_t cbmc_dcd_ep_get_size(cbmc_dcd_obj_t *obj, uint_fast8_t ep);
extern bool cbmc_dcd_ep_is_stalled(cbmc_dcd_obj_t *obj, uint_fast8_t ep);
extern vsf_err_t cbmc_dcd_ep_set_stall(cbmc_dcd_obj_t *obj, uint_fast8_t ep);
extern vsf_err_t cbmc_dcd_ep_clear_stall(cbmc_dcd_obj_t *obj, uint_fast8_t ep);
extern uint_fast32_t cbmc_dcd_ep_get_data_size(cbmc_dcd_obj_t *obj, uint_fast8_t ep);
extern vsf_err_t cbmc_dcd_ep_transaction_read_buffer(cbmc_dcd_obj_t *obj, uint_fast8_t ep, uint8_t *buf, uint_fast16_t size);
extern vsf_err_t cbmc_dcd_ep_transaction_write_buffer(cbmc_dcd_obj_t *obj, uint_fast8_t ep, uint8_t *buf, uint_fast16_t size);
extern vsf_err_t cbmc_dcd_ep_transaction_set_data_size(cbmc_dcd_obj_t *obj, uint_fast8_t ep, uint_fast16_t size);
extern vsf_err_t cbmc_dcd_ep_transaction_enable_out(cbmc_dcd_obj_t *obj, uint_fast8_t ep);
extern vsf_err_t cbmc_dcd_ep_transfer_send(cbmc_dcd_obj_t *obj, uint_fast8_t ep, uint8_t *buf, uint_fast32_t size, bool zlp);
extern vsf_err_t cbmc_dcd_ep_transfer_recv(cbmc_dcd_obj_t *obj, uint_fast8_t ep, uint8_t *buf, uint_fast32_t size);
#endif

#endif
#endif
