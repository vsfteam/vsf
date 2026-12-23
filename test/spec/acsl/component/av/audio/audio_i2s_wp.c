#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#define __VSF_AUDIO_CLASS_IMPLEMENT
#define __VSF_AUDIO_I2S_CLASS_INHERIT__
#define __VSF_EDA_CLASS_INHERIT__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "hal/vsf_hal.h"
#include "service/vsf_service.h"
#include "component/av/vsf_av.h"
#include "component/av/audio/driver/i2s/vsf_audio_i2s.h"

/*@ ghost extern uint32_t vsf_acsl_stream_data_size; */
/*@ ghost extern uint32_t vsf_acsl_stream_free_size; */
/*@ ghost extern uint8_t vsf_acsl_i2s_rx_init_called; */
/*@ ghost extern uint32_t vsf_acsl_i2s_rx_data_rate; */
/*@ ghost extern uint32_t vsf_acsl_i2s_rx_hw_rate; */
/*@ ghost extern uint8_t vsf_acsl_i2s_tx_init_called; */
/*@ ghost extern uint32_t vsf_acsl_i2s_tx_data_rate; */
/*@ ghost extern uint32_t vsf_acsl_i2s_tx_hw_rate; */

/*@
  assigns \nothing;
  ensures \result == vsf_acsl_stream_data_size;
*/
extern uint_fast32_t vsf_stream_get_data_size(vsf_stream_t *stream);

/*@
  assigns \nothing;
  ensures \result == vsf_acsl_stream_free_size;
*/
extern uint_fast32_t vsf_stream_get_free_size(vsf_stream_t *stream);

/*@
  requires \valid(ptr);
  assigns *ptr;
  ensures *ptr == \null;
  ensures \result == 0u;
*/
extern uint_fast32_t vsf_stream_get_wbuf(vsf_stream_t *stream, uint8_t **ptr);

/*@
  requires \valid(ptr);
  assigns *ptr;
  ensures *ptr == \null;
  ensures \result == 0u;
*/
extern uint_fast32_t vsf_stream_get_rbuf(vsf_stream_t *stream, uint8_t **ptr);

/*@
  requires buf == \null;
  assigns \nothing;
  ensures \result == 0u;
*/
extern uint_fast32_t vsf_stream_read(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size);

/*@
  requires \valid(i2s_ptr) && \valid_read(cfg_ptr);
  assigns vsf_acsl_i2s_rx_init_called, vsf_acsl_i2s_rx_data_rate, vsf_acsl_i2s_rx_hw_rate;
  ensures vsf_acsl_i2s_rx_init_called == 1u;
  ensures vsf_acsl_i2s_rx_data_rate == cfg_ptr->data_sample_rate;
  ensures vsf_acsl_i2s_rx_hw_rate == cfg_ptr->hw_sample_rate;
  ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_i2s_rx_init(vsf_i2s_t *i2s_ptr, vsf_i2s_cfg_t *cfg_ptr);

/*@
  requires \valid(i2s_ptr);
  assigns \nothing;
  ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_i2s_rx_start(vsf_i2s_t *i2s_ptr);

/*@
  requires \valid(i2s_ptr);
  assigns \nothing;
*/
extern void vsf_i2s_rx_fini(vsf_i2s_t *i2s_ptr);

/*@
  requires \valid(i2s_ptr) && \valid_read(cfg_ptr);
  assigns vsf_acsl_i2s_tx_init_called, vsf_acsl_i2s_tx_data_rate, vsf_acsl_i2s_tx_hw_rate;
  ensures vsf_acsl_i2s_tx_init_called == 1u;
  ensures vsf_acsl_i2s_tx_data_rate == cfg_ptr->data_sample_rate;
  ensures vsf_acsl_i2s_tx_hw_rate == cfg_ptr->hw_sample_rate;
  ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_i2s_tx_init(vsf_i2s_t *i2s_ptr, vsf_i2s_cfg_t *cfg_ptr);

/*@
  requires \valid(i2s_ptr);
  assigns \nothing;
  ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_i2s_tx_start(vsf_i2s_t *i2s_ptr);

/*@
  requires \valid(i2s_ptr);
  assigns \nothing;
*/
extern void vsf_i2s_tx_fini(vsf_i2s_t *i2s_ptr);

#include "component/av/audio/driver/i2s/vsf_audio_i2s.c"

uint16_t vsf_acsl_audio_rate_roundtrip(uint16_t r)
{
    uint32_t hz = VSF_AUDIO_SAMPLE_RATE_TO_HZ(r);
    return VSF_AUDIO_HZ_TO_SAMPLE_RATE(hz);
}
