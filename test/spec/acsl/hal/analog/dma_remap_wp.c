#define VSF_DMA_CFG_FUNCTION_RENAME DISABLED
#define VSF_REMAPPED_DMA_CFG_FUNCTION_RENAME DISABLED
#define __VSF_REMAPPED_DMA_CLASS_IMPLEMENT

#include "hal/vsf_hal.h"
#include "hal/utilities/remap/dma/vsf_remapped_dma.h"

extern unsigned char analog_dispatch_backend_state;

extern vsf_dma_t * vsf_remapped_dma_init_expected_dma;
extern vsf_dma_cfg_t * vsf_remapped_dma_init_expected_cfg_ptr;
extern unsigned char vsf_remapped_dma_init_observed;
extern vsf_err_t vsf_remapped_dma_init_backend_result;
/*@
    requires forwarded_dma: dma == vsf_remapped_dma_init_expected_dma;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_remapped_dma_init_expected_cfg_ptr;
    requires vsf_remapped_dma_init_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dma_init_observed;
    ensures called_once: vsf_remapped_dma_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dma_init_backend_result);
*/
extern vsf_err_t (vsf_dma_init)(vsf_dma_t * dma, vsf_dma_cfg_t * cfg_ptr);

/*@
    requires \valid_read(dma);
    requires \valid_read(dma->target);
    requires dma->target == vsf_remapped_dma_init_expected_dma;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_remapped_dma_init_expected_cfg_ptr;
    requires vsf_remapped_dma_init_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dma_init_observed;
    ensures called_once: vsf_remapped_dma_init_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dma_init_backend_result);
*/
vsf_err_t vsf_remapped_dma_init(vsf_remapped_dma_t * dma, vsf_dma_cfg_t * cfg_ptr);

extern vsf_dma_t * vsf_remapped_dma_fini_expected_dma;
extern unsigned char vsf_remapped_dma_fini_observed;
/*@
    requires forwarded_dma: dma == vsf_remapped_dma_fini_expected_dma;
    requires vsf_remapped_dma_fini_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dma_fini_observed;
    ensures called_once: vsf_remapped_dma_fini_observed == 1;
*/
extern void (vsf_dma_fini)(vsf_dma_t * dma);

/*@
    requires \valid_read(dma);
    requires \valid_read(dma->target);
    requires dma->target == vsf_remapped_dma_fini_expected_dma;
    requires vsf_remapped_dma_fini_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dma_fini_observed;
    ensures called_once: vsf_remapped_dma_fini_observed == 1;
*/
void vsf_remapped_dma_fini(vsf_remapped_dma_t * dma);

extern vsf_dma_t * vsf_remapped_dma_get_configuration_expected_dma;
extern vsf_dma_cfg_t * vsf_remapped_dma_get_configuration_expected_cfg_ptr;
extern unsigned char vsf_remapped_dma_get_configuration_observed;
extern vsf_err_t vsf_remapped_dma_get_configuration_backend_result;
/*@
    requires forwarded_dma: dma == vsf_remapped_dma_get_configuration_expected_dma;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_remapped_dma_get_configuration_expected_cfg_ptr;
    requires vsf_remapped_dma_get_configuration_observed == 0;
    requires \valid(cfg_ptr);
    assigns analog_dispatch_backend_state, vsf_remapped_dma_get_configuration_observed, *cfg_ptr;
    ensures called_once: vsf_remapped_dma_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dma_get_configuration_backend_result);
*/
extern vsf_err_t (vsf_dma_get_configuration)(vsf_dma_t * dma, vsf_dma_cfg_t * cfg_ptr);

/*@
    requires \valid_read(dma);
    requires \valid_read(dma->target);
    requires dma->target == vsf_remapped_dma_get_configuration_expected_dma;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_remapped_dma_get_configuration_expected_cfg_ptr;
    requires vsf_remapped_dma_get_configuration_observed == 0;
    requires \valid(cfg_ptr);
    assigns analog_dispatch_backend_state, vsf_remapped_dma_get_configuration_observed, *cfg_ptr;
    ensures called_once: vsf_remapped_dma_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dma_get_configuration_backend_result);
*/
vsf_err_t vsf_remapped_dma_get_configuration(vsf_remapped_dma_t * dma, vsf_dma_cfg_t * cfg_ptr);

extern vsf_dma_t * vsf_remapped_dma_capability_expected_dma;
extern unsigned char vsf_remapped_dma_capability_observed;
extern vsf_dma_capability_t vsf_remapped_dma_capability_backend_result;
/*@
    requires forwarded_dma: dma == vsf_remapped_dma_capability_expected_dma;
    requires vsf_remapped_dma_capability_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dma_capability_observed;
    ensures called_once: vsf_remapped_dma_capability_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dma_capability_backend_result);
*/
extern vsf_dma_capability_t (vsf_dma_capability)(vsf_dma_t * dma);

/*@
    requires \valid_read(dma);
    requires \valid_read(dma->target);
    requires dma->target == vsf_remapped_dma_capability_expected_dma;
    requires vsf_remapped_dma_capability_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dma_capability_observed;
    ensures called_once: vsf_remapped_dma_capability_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dma_capability_backend_result);
*/
vsf_dma_capability_t vsf_remapped_dma_capability(vsf_remapped_dma_t * dma);

extern vsf_dma_t * vsf_remapped_dma_channel_acquire_expected_dma;
extern vsf_dma_channel_hint_t * vsf_remapped_dma_channel_acquire_expected_channel_hint_ptr;
extern unsigned char vsf_remapped_dma_channel_acquire_observed;
extern vsf_err_t vsf_remapped_dma_channel_acquire_backend_result;
/*@
    requires forwarded_dma: dma == vsf_remapped_dma_channel_acquire_expected_dma;
    requires forwarded_channel_hint_ptr: channel_hint_ptr == vsf_remapped_dma_channel_acquire_expected_channel_hint_ptr;
    requires vsf_remapped_dma_channel_acquire_observed == 0;
    requires \valid(channel_hint_ptr);
    assigns analog_dispatch_backend_state, vsf_remapped_dma_channel_acquire_observed, *channel_hint_ptr;
    ensures called_once: vsf_remapped_dma_channel_acquire_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dma_channel_acquire_backend_result);
*/
extern vsf_err_t (vsf_dma_channel_acquire)(vsf_dma_t * dma, vsf_dma_channel_hint_t * channel_hint_ptr);

/*@
    requires \valid_read(dma);
    requires \valid_read(dma->target);
    requires dma->target == vsf_remapped_dma_channel_acquire_expected_dma;
    requires forwarded_channel_hint_ptr: channel_hint_ptr == vsf_remapped_dma_channel_acquire_expected_channel_hint_ptr;
    requires vsf_remapped_dma_channel_acquire_observed == 0;
    requires \valid(channel_hint_ptr);
    assigns analog_dispatch_backend_state, vsf_remapped_dma_channel_acquire_observed, *channel_hint_ptr;
    ensures called_once: vsf_remapped_dma_channel_acquire_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dma_channel_acquire_backend_result);
*/
vsf_err_t vsf_remapped_dma_channel_acquire(vsf_remapped_dma_t * dma, vsf_dma_channel_hint_t * channel_hint_ptr);

extern vsf_dma_t * vsf_remapped_dma_channel_release_expected_dma;
extern uint8_t vsf_remapped_dma_channel_release_expected_channel;
extern unsigned char vsf_remapped_dma_channel_release_observed;
/*@
    requires forwarded_dma: dma == vsf_remapped_dma_channel_release_expected_dma;
    requires forwarded_channel: channel == vsf_remapped_dma_channel_release_expected_channel;
    requires vsf_remapped_dma_channel_release_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dma_channel_release_observed;
    ensures called_once: vsf_remapped_dma_channel_release_observed == 1;
*/
extern void (vsf_dma_channel_release)(vsf_dma_t * dma, uint8_t channel);

/*@
    requires \valid_read(dma);
    requires \valid_read(dma->target);
    requires dma->target == vsf_remapped_dma_channel_release_expected_dma;
    requires forwarded_channel: channel == vsf_remapped_dma_channel_release_expected_channel;
    requires vsf_remapped_dma_channel_release_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dma_channel_release_observed;
    ensures called_once: vsf_remapped_dma_channel_release_observed == 1;
*/
void vsf_remapped_dma_channel_release(vsf_remapped_dma_t * dma, uint8_t channel);

extern vsf_dma_t * vsf_remapped_dma_channel_config_expected_dma;
extern uint8_t vsf_remapped_dma_channel_config_expected_channel;
extern vsf_dma_channel_cfg_t * vsf_remapped_dma_channel_config_expected_cfg_ptr;
extern unsigned char vsf_remapped_dma_channel_config_observed;
extern vsf_err_t vsf_remapped_dma_channel_config_backend_result;
/*@
    requires forwarded_dma: dma == vsf_remapped_dma_channel_config_expected_dma;
    requires forwarded_channel: channel == vsf_remapped_dma_channel_config_expected_channel;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_remapped_dma_channel_config_expected_cfg_ptr;
    requires vsf_remapped_dma_channel_config_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dma_channel_config_observed;
    ensures called_once: vsf_remapped_dma_channel_config_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dma_channel_config_backend_result);
*/
extern vsf_err_t (vsf_dma_channel_config)(vsf_dma_t * dma, uint8_t channel, vsf_dma_channel_cfg_t * cfg_ptr);

/*@
    requires \valid_read(dma);
    requires \valid_read(dma->target);
    requires dma->target == vsf_remapped_dma_channel_config_expected_dma;
    requires forwarded_channel: channel == vsf_remapped_dma_channel_config_expected_channel;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_remapped_dma_channel_config_expected_cfg_ptr;
    requires vsf_remapped_dma_channel_config_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dma_channel_config_observed;
    ensures called_once: vsf_remapped_dma_channel_config_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dma_channel_config_backend_result);
*/
vsf_err_t vsf_remapped_dma_channel_config(vsf_remapped_dma_t * dma, uint8_t channel, vsf_dma_channel_cfg_t * cfg_ptr);

extern vsf_dma_t * vsf_remapped_dma_channel_get_configuration_expected_dma;
extern uint8_t vsf_remapped_dma_channel_get_configuration_expected_channel;
extern vsf_dma_channel_cfg_t * vsf_remapped_dma_channel_get_configuration_expected_cfg_ptr;
extern unsigned char vsf_remapped_dma_channel_get_configuration_observed;
extern vsf_err_t vsf_remapped_dma_channel_get_configuration_backend_result;
/*@
    requires forwarded_dma: dma == vsf_remapped_dma_channel_get_configuration_expected_dma;
    requires forwarded_channel: channel == vsf_remapped_dma_channel_get_configuration_expected_channel;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_remapped_dma_channel_get_configuration_expected_cfg_ptr;
    requires vsf_remapped_dma_channel_get_configuration_observed == 0;
    requires \valid(cfg_ptr);
    assigns analog_dispatch_backend_state, vsf_remapped_dma_channel_get_configuration_observed, *cfg_ptr;
    ensures called_once: vsf_remapped_dma_channel_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dma_channel_get_configuration_backend_result);
*/
extern vsf_err_t (vsf_dma_channel_get_configuration)(vsf_dma_t * dma, uint8_t channel, vsf_dma_channel_cfg_t * cfg_ptr);

/*@
    requires \valid_read(dma);
    requires \valid_read(dma->target);
    requires dma->target == vsf_remapped_dma_channel_get_configuration_expected_dma;
    requires forwarded_channel: channel == vsf_remapped_dma_channel_get_configuration_expected_channel;
    requires forwarded_cfg_ptr: cfg_ptr == vsf_remapped_dma_channel_get_configuration_expected_cfg_ptr;
    requires vsf_remapped_dma_channel_get_configuration_observed == 0;
    requires \valid(cfg_ptr);
    assigns analog_dispatch_backend_state, vsf_remapped_dma_channel_get_configuration_observed, *cfg_ptr;
    ensures called_once: vsf_remapped_dma_channel_get_configuration_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dma_channel_get_configuration_backend_result);
*/
vsf_err_t vsf_remapped_dma_channel_get_configuration(vsf_remapped_dma_t * dma, uint8_t channel, vsf_dma_channel_cfg_t * cfg_ptr);

extern vsf_dma_t * vsf_remapped_dma_channel_start_expected_dma;
extern uint8_t vsf_remapped_dma_channel_start_expected_channel;
extern vsf_dma_addr_t vsf_remapped_dma_channel_start_expected_src_address;
extern vsf_dma_addr_t vsf_remapped_dma_channel_start_expected_dst_address;
extern uint32_t vsf_remapped_dma_channel_start_expected_count;
extern unsigned char vsf_remapped_dma_channel_start_observed;
extern vsf_err_t vsf_remapped_dma_channel_start_backend_result;
/*@
    requires forwarded_dma: dma == vsf_remapped_dma_channel_start_expected_dma;
    requires forwarded_channel: channel == vsf_remapped_dma_channel_start_expected_channel;
    requires forwarded_src_address: src_address == vsf_remapped_dma_channel_start_expected_src_address;
    requires forwarded_dst_address: dst_address == vsf_remapped_dma_channel_start_expected_dst_address;
    requires forwarded_count: count == vsf_remapped_dma_channel_start_expected_count;
    requires vsf_remapped_dma_channel_start_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dma_channel_start_observed;
    ensures called_once: vsf_remapped_dma_channel_start_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dma_channel_start_backend_result);
*/
extern vsf_err_t (vsf_dma_channel_start)(vsf_dma_t * dma, uint8_t channel, vsf_dma_addr_t src_address, vsf_dma_addr_t dst_address, uint32_t count);

/*@
    requires \valid_read(dma);
    requires \valid_read(dma->target);
    requires dma->target == vsf_remapped_dma_channel_start_expected_dma;
    requires forwarded_channel: channel == vsf_remapped_dma_channel_start_expected_channel;
    requires forwarded_src_address: src_address == vsf_remapped_dma_channel_start_expected_src_address;
    requires forwarded_dst_address: dst_address == vsf_remapped_dma_channel_start_expected_dst_address;
    requires forwarded_count: count == vsf_remapped_dma_channel_start_expected_count;
    requires vsf_remapped_dma_channel_start_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dma_channel_start_observed;
    ensures called_once: vsf_remapped_dma_channel_start_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dma_channel_start_backend_result);
*/
vsf_err_t vsf_remapped_dma_channel_start(vsf_remapped_dma_t * dma, uint8_t channel, vsf_dma_addr_t src_address, vsf_dma_addr_t dst_address, uint32_t count);

extern vsf_dma_t * vsf_remapped_dma_channel_sg_config_desc_expected_dma;
extern uint8_t vsf_remapped_dma_channel_sg_config_desc_expected_channel;
extern vsf_dma_isr_t vsf_remapped_dma_channel_sg_config_desc_expected_isr;
extern vsf_dma_channel_sg_desc_t * vsf_remapped_dma_channel_sg_config_desc_expected_desc_ptr;
extern uint32_t vsf_remapped_dma_channel_sg_config_desc_expected_count;
extern unsigned char vsf_remapped_dma_channel_sg_config_desc_observed;
extern vsf_err_t vsf_remapped_dma_channel_sg_config_desc_backend_result;
/*@
    requires forwarded_dma: dma == vsf_remapped_dma_channel_sg_config_desc_expected_dma;
    requires forwarded_channel: channel == vsf_remapped_dma_channel_sg_config_desc_expected_channel;
    requires forwarded_isr: isr == vsf_remapped_dma_channel_sg_config_desc_expected_isr;
    requires forwarded_desc_ptr: desc_ptr == vsf_remapped_dma_channel_sg_config_desc_expected_desc_ptr;
    requires forwarded_count: count == vsf_remapped_dma_channel_sg_config_desc_expected_count;
    requires vsf_remapped_dma_channel_sg_config_desc_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dma_channel_sg_config_desc_observed;
    ensures called_once: vsf_remapped_dma_channel_sg_config_desc_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dma_channel_sg_config_desc_backend_result);
*/
extern vsf_err_t (vsf_dma_channel_sg_config_desc)(vsf_dma_t * dma, uint8_t channel, vsf_dma_isr_t isr, vsf_dma_channel_sg_desc_t * desc_ptr, uint32_t count);

/*@
    requires \valid_read(dma);
    requires \valid_read(dma->target);
    requires dma->target == vsf_remapped_dma_channel_sg_config_desc_expected_dma;
    requires forwarded_channel: channel == vsf_remapped_dma_channel_sg_config_desc_expected_channel;
    requires forwarded_isr: isr == vsf_remapped_dma_channel_sg_config_desc_expected_isr;
    requires forwarded_desc_ptr: desc_ptr == vsf_remapped_dma_channel_sg_config_desc_expected_desc_ptr;
    requires forwarded_count: count == vsf_remapped_dma_channel_sg_config_desc_expected_count;
    requires vsf_remapped_dma_channel_sg_config_desc_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dma_channel_sg_config_desc_observed;
    ensures called_once: vsf_remapped_dma_channel_sg_config_desc_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dma_channel_sg_config_desc_backend_result);
*/
vsf_err_t vsf_remapped_dma_channel_sg_config_desc(vsf_remapped_dma_t * dma, uint8_t channel, vsf_dma_isr_t isr, vsf_dma_channel_sg_desc_t * desc_ptr, uint32_t count);

extern vsf_dma_t * vsf_remapped_dma_channel_sg_start_expected_dma;
extern uint8_t vsf_remapped_dma_channel_sg_start_expected_channel;
extern unsigned char vsf_remapped_dma_channel_sg_start_observed;
extern vsf_err_t vsf_remapped_dma_channel_sg_start_backend_result;
/*@
    requires forwarded_dma: dma == vsf_remapped_dma_channel_sg_start_expected_dma;
    requires forwarded_channel: channel == vsf_remapped_dma_channel_sg_start_expected_channel;
    requires vsf_remapped_dma_channel_sg_start_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dma_channel_sg_start_observed;
    ensures called_once: vsf_remapped_dma_channel_sg_start_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dma_channel_sg_start_backend_result);
*/
extern vsf_err_t (vsf_dma_channel_sg_start)(vsf_dma_t * dma, uint8_t channel);

/*@
    requires \valid_read(dma);
    requires \valid_read(dma->target);
    requires dma->target == vsf_remapped_dma_channel_sg_start_expected_dma;
    requires forwarded_channel: channel == vsf_remapped_dma_channel_sg_start_expected_channel;
    requires vsf_remapped_dma_channel_sg_start_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dma_channel_sg_start_observed;
    ensures called_once: vsf_remapped_dma_channel_sg_start_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dma_channel_sg_start_backend_result);
*/
vsf_err_t vsf_remapped_dma_channel_sg_start(vsf_remapped_dma_t * dma, uint8_t channel);

extern vsf_dma_t * vsf_remapped_dma_channel_cancel_expected_dma;
extern uint8_t vsf_remapped_dma_channel_cancel_expected_channel;
extern unsigned char vsf_remapped_dma_channel_cancel_observed;
extern vsf_err_t vsf_remapped_dma_channel_cancel_backend_result;
/*@
    requires forwarded_dma: dma == vsf_remapped_dma_channel_cancel_expected_dma;
    requires forwarded_channel: channel == vsf_remapped_dma_channel_cancel_expected_channel;
    requires vsf_remapped_dma_channel_cancel_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dma_channel_cancel_observed;
    ensures called_once: vsf_remapped_dma_channel_cancel_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dma_channel_cancel_backend_result);
*/
extern vsf_err_t (vsf_dma_channel_cancel)(vsf_dma_t * dma, uint8_t channel);

/*@
    requires \valid_read(dma);
    requires \valid_read(dma->target);
    requires dma->target == vsf_remapped_dma_channel_cancel_expected_dma;
    requires forwarded_channel: channel == vsf_remapped_dma_channel_cancel_expected_channel;
    requires vsf_remapped_dma_channel_cancel_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dma_channel_cancel_observed;
    ensures called_once: vsf_remapped_dma_channel_cancel_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dma_channel_cancel_backend_result);
*/
vsf_err_t vsf_remapped_dma_channel_cancel(vsf_remapped_dma_t * dma, uint8_t channel);

extern vsf_dma_t * vsf_remapped_dma_channel_get_transferred_count_expected_dma;
extern uint8_t vsf_remapped_dma_channel_get_transferred_count_expected_channel;
extern unsigned char vsf_remapped_dma_channel_get_transferred_count_observed;
extern uint32_t vsf_remapped_dma_channel_get_transferred_count_backend_result;
/*@
    requires forwarded_dma: dma == vsf_remapped_dma_channel_get_transferred_count_expected_dma;
    requires forwarded_channel: channel == vsf_remapped_dma_channel_get_transferred_count_expected_channel;
    requires vsf_remapped_dma_channel_get_transferred_count_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dma_channel_get_transferred_count_observed;
    ensures called_once: vsf_remapped_dma_channel_get_transferred_count_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dma_channel_get_transferred_count_backend_result);
*/
extern uint32_t (vsf_dma_channel_get_transferred_count)(vsf_dma_t * dma, uint8_t channel);

/*@
    requires \valid_read(dma);
    requires \valid_read(dma->target);
    requires dma->target == vsf_remapped_dma_channel_get_transferred_count_expected_dma;
    requires forwarded_channel: channel == vsf_remapped_dma_channel_get_transferred_count_expected_channel;
    requires vsf_remapped_dma_channel_get_transferred_count_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dma_channel_get_transferred_count_observed;
    ensures called_once: vsf_remapped_dma_channel_get_transferred_count_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dma_channel_get_transferred_count_backend_result);
*/
uint32_t vsf_remapped_dma_channel_get_transferred_count(vsf_remapped_dma_t * dma, uint8_t channel);

extern vsf_dma_t * vsf_remapped_dma_channel_status_expected_dma;
extern uint8_t vsf_remapped_dma_channel_status_expected_channel;
extern unsigned char vsf_remapped_dma_channel_status_observed;
extern vsf_dma_channel_status_t vsf_remapped_dma_channel_status_backend_result;
/*@
    requires forwarded_dma: dma == vsf_remapped_dma_channel_status_expected_dma;
    requires forwarded_channel: channel == vsf_remapped_dma_channel_status_expected_channel;
    requires vsf_remapped_dma_channel_status_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dma_channel_status_observed;
    ensures called_once: vsf_remapped_dma_channel_status_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dma_channel_status_backend_result);
*/
extern vsf_dma_channel_status_t (vsf_dma_channel_status)(vsf_dma_t * dma, uint8_t channel);

/*@
    requires \valid_read(dma);
    requires \valid_read(dma->target);
    requires dma->target == vsf_remapped_dma_channel_status_expected_dma;
    requires forwarded_channel: channel == vsf_remapped_dma_channel_status_expected_channel;
    requires vsf_remapped_dma_channel_status_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dma_channel_status_observed;
    ensures called_once: vsf_remapped_dma_channel_status_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dma_channel_status_backend_result);
*/
vsf_dma_channel_status_t vsf_remapped_dma_channel_status(vsf_remapped_dma_t * dma, uint8_t channel);

extern vsf_dma_t * vsf_remapped_dma_ctrl_expected_dma;
extern vsf_dma_ctrl_t vsf_remapped_dma_ctrl_expected_ctrl;
extern void * vsf_remapped_dma_ctrl_expected_param;
extern unsigned char vsf_remapped_dma_ctrl_observed;
extern vsf_err_t vsf_remapped_dma_ctrl_backend_result;
/*@
    requires forwarded_dma: dma == vsf_remapped_dma_ctrl_expected_dma;
    requires forwarded_ctrl: ctrl == vsf_remapped_dma_ctrl_expected_ctrl;
    requires forwarded_param: param == vsf_remapped_dma_ctrl_expected_param;
    requires vsf_remapped_dma_ctrl_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dma_ctrl_observed;
    ensures called_once: vsf_remapped_dma_ctrl_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dma_ctrl_backend_result);
*/
extern vsf_err_t (vsf_dma_ctrl)(vsf_dma_t * dma, vsf_dma_ctrl_t ctrl, void * param);

/*@
    requires \valid_read(dma);
    requires \valid_read(dma->target);
    requires dma->target == vsf_remapped_dma_ctrl_expected_dma;
    requires forwarded_ctrl: ctrl == vsf_remapped_dma_ctrl_expected_ctrl;
    requires forwarded_param: param == vsf_remapped_dma_ctrl_expected_param;
    requires vsf_remapped_dma_ctrl_observed == 0;
    assigns analog_dispatch_backend_state, vsf_remapped_dma_ctrl_observed;
    ensures called_once: vsf_remapped_dma_ctrl_observed == 1;
    ensures forwarded_result: \result == \old(vsf_remapped_dma_ctrl_backend_result);
*/
vsf_err_t vsf_remapped_dma_ctrl(vsf_remapped_dma_t * dma, vsf_dma_ctrl_t ctrl, void * param);

#include "hal/utilities/remap/dma/vsf_remapped_dma.c"
