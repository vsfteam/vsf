/* @acsl-json {"unit": "hal_usart_stream", "description": "USART stream init error early-return and enable fsm_rt_cpl polling WP/RTE + mutants", "mode": "wp", "cpp_args": ["-DVSF_ACSL_USART_STREAM=1", "-Isource/hal/utilities/stream/usart"], "wp_args": ["-acsl-import-keep-unused-symbols", "-acsl-import", "test/spec/acsl/hal/utilities/stream/usart/usart_stream_contracts.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["vsf_usart_stream_init"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "usart_stream_skip_init_err_check", "file": "source/hal/utilities/stream/usart/vsf_usart_stream.c", "old": "    vsf_err_t err = vsf_usart_init(usart_stream->usart, cfg);\n    if (err != VSF_ERR_NONE) {\n        return err;\n    }", "new": "    vsf_usart_init(usart_stream->usart, cfg);"}, {"name": "usart_stream_single_shot_enable", "file": "source/hal/utilities/stream/usart/vsf_usart_stream.c", "old": "    while (fsm_rt_cpl != vsf_usart_enable(usart_stream->usart));", "new": "    while (fsm_rt_cpl != vsf_usart_enable(usart_stream->usart)) { break; }"}]} */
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
