/******************************************************************************
 *   Copyright(C)2009-2024 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
 *  You may obtain a copy of the License at                                  *
 *                                                                           *
 *     http://www.apache.org/licenses/LICENSE-2.0                            *
 *                                                                           *
 *  Unless required by applicable law or agreed to in writing, software      *
 *  distributed under the License is distributed on an "AS IS" BASIS,        *
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. *
 *  See the License for the specific language governing permissions and      *
 *  limitations under the License.                                           *
 *                                                                           *
 *****************************************************************************/

#ifndef __TEST_USART_REQUEST_TX_IRQ_H__
#define __TEST_USART_REQUEST_TX_IRQ_H__

#include "vsf.h"
#   include "component/test/vsf_test/vsf_test.h"
#if defined(__has_include)
#   if __has_include("test_params_generated.h")
#       include "test_params_generated.h"
#   endif
#endif

/*============================ MACROS ========================================*/

#ifndef VSF_TEST_USART_REQUEST_TX_IRQ_BUF_SIZE
#   define VSF_TEST_USART_REQUEST_TX_IRQ_BUF_SIZE        256
#endif
#ifndef VSF_TEST_USART_REQUEST_TX_IRQ_PRIO
#   define VSF_TEST_USART_REQUEST_TX_IRQ_PRIO       vsf_arch_prio_highest
#endif


/*============================ TYPES =========================================*/

#if VSF_TEST_USART_REQUEST_TX_IRQ_ENABLE == ENABLED
typedef struct {
    volatile bool req_tx_cpl;
    volatile uint32_t req_tx_irq_count;
} vsf_test_usart_request_tx_irq_data_t;
#endif

#ifndef VSF_TEST_USART_REQUEST_TX_IRQ_DEFAULT_BAUDRATE
#   define VSF_TEST_USART_REQUEST_TX_IRQ_DEFAULT_BAUDRATE 115200
#endif

#ifndef VSF_TEST_USART_REQUEST_TX_IRQ_CASE_COUNT
#   define VSF_TEST_USART_REQUEST_TX_IRQ_CASE_COUNT       1
#endif

#ifndef VSF_TEST_USART_REQUEST_TX_IRQ_SUITE_TIMEOUT_MS
#   define VSF_TEST_USART_REQUEST_TX_IRQ_SUITE_TIMEOUT_MS 5000u
#endif

#ifndef VSF_TEST_USART_REQUEST_TX_IRQ_PARAMS_INIT
#   define VSF_TEST_USART_REQUEST_TX_IRQ_PARAMS_INIT      { .idx = 0, .refill_target = 8 }
#endif

/*============================ TYPES =========================================*/

typedef struct vsf_test_usart_request_tx_irq_params_t {
    uint8_t  idx;
    uint32_t refill_target;
} vsf_test_usart_request_tx_irq_params_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_test_suite_t vsf_test_usart_request_tx_irq;

/*============================ PROTOTYPES ====================================*/

extern void vsf_test_usart_request_tx_irq_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

#ifdef __cplusplus
}
#endif

#endif /* __TEST_USART_REQUEST_TX_IRQ_H__ */
/* EOF */
