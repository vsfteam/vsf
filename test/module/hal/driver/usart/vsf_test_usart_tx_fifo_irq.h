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

#ifndef __TEST_USART_TX_FIFO_IRQ_H__
#define __TEST_USART_TX_FIFO_IRQ_H__

#include "vsf.h"
#   include "component/test/vsf_test/vsf_test.h"
#if defined(__has_include)
#   if __has_include("test_params_generated.h")
#       include "test_params_generated.h"
#   endif
#endif

/*============================ MACROS ========================================*/

#ifndef VSF_TEST_USART_TX_FIFO_IRQ_BUF_SIZE
#   define VSF_TEST_USART_TX_FIFO_IRQ_BUF_SIZE        256
#endif
#ifndef VSF_TEST_USART_TX_FIFO_IRQ_PRIO
#   define VSF_TEST_USART_TX_FIFO_IRQ_PRIO          vsf_arch_prio_highest
#endif


#ifndef VSF_TEST_USART_TX_FIFO_IRQ_POLL_MAX_ITER
#   define VSF_TEST_USART_TX_FIFO_IRQ_POLL_MAX_ITER   5000
#endif

/*============================ TYPES =========================================*/

#if VSF_TEST_USART_TX_FIFO_IRQ_ENABLE == ENABLED
typedef struct {
    volatile uint32_t isr_count;
    uint_fast16_t remaining;
    const uint8_t *src;
    volatile bool done;
} vsf_test_usart_tx_fifo_irq_data_t;
#endif

#ifndef VSF_TEST_USART_TX_FIFO_IRQ_DEFAULT_BAUDRATE
#   define VSF_TEST_USART_TX_FIFO_IRQ_DEFAULT_BAUDRATE 115200
#endif

#ifndef VSF_TEST_USART_TX_FIFO_IRQ_CASE_COUNT
#   define VSF_TEST_USART_TX_FIFO_IRQ_CASE_COUNT       1
#endif

#ifndef VSF_TEST_USART_TX_FIFO_IRQ_SUITE_TIMEOUT_MS
#   define VSF_TEST_USART_TX_FIFO_IRQ_SUITE_TIMEOUT_MS 5000u
#endif

#ifndef VSF_TEST_USART_TX_FIFO_IRQ_PARAMS_INIT
#   define VSF_TEST_USART_TX_FIFO_IRQ_PARAMS_INIT      { .idx = 0, .refill_target = 4 }
#endif

/*============================ TYPES =========================================*/

typedef struct vsf_test_usart_tx_fifo_irq_params_t {
    uint8_t  idx;
    uint32_t refill_target;
} vsf_test_usart_tx_fifo_irq_params_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_test_suite_t vsf_test_usart_tx_fifo_irq;

/*============================ PROTOTYPES ====================================*/

extern void vsf_test_usart_tx_fifo_irq_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

#ifdef __cplusplus
}
#endif

#endif /* __TEST_USART_TX_FIFO_IRQ_H__ */
/* EOF */
