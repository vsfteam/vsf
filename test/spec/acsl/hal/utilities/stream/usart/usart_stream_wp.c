#define VSF_USART_CFG_FUNCTION_RENAME DISABLED
#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#define __VSF_USART_STREAM_CLASS_IMPLEMENT

#include "hal/vsf_hal.h"
#include "hal/utilities/stream/usart/vsf_usart_stream.h"

vsf_usart_t *acsl_expected_usart;
vsf_usart_cfg_t *acsl_expected_cfg;
vsf_err_t acsl_usart_init_ret;
unsigned int acsl_usart_init_calls;
unsigned int acsl_usart_irq_enable_calls;
vsf_usart_irq_mask_t acsl_usart_irq_enable_mask;
unsigned int acsl_usart_enable_calls;
unsigned int acsl_usart_enable_remaining_ongoing;
unsigned int acsl_stream_connect_tx_calls;
unsigned int acsl_stream_connect_rx_calls;

#include "hal/utilities/stream/usart/vsf_usart_stream.c"
