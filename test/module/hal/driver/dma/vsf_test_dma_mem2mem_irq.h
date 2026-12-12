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

#ifndef __VSF_TEST_DMA_MEM2MEM_IRQ_H__
#define __VSF_TEST_DMA_MEM2MEM_IRQ_H__

/*============================ INCLUDES ======================================*/

#include "vsf.h"
#include "component/test/vsf_test/vsf_test.h"
#if defined(__has_include)
#   if __has_include("test_params_generated.h")
#       include "test_params_generated.h"
#   endif
#endif

/*============================ MACROS ========================================*/

#ifndef VSF_TEST_DMA_MEM2MEM_IRQ_CASE_COUNT
#   define VSF_TEST_DMA_MEM2MEM_IRQ_CASE_COUNT      1
#endif
#ifndef VSF_TEST_DMA_MEM2MEM_IRQ_SUITE_TIMEOUT_MS
#   define VSF_TEST_DMA_MEM2MEM_IRQ_SUITE_TIMEOUT_MS 10000u
#endif
#ifndef VSF_TEST_DMA_MEM2MEM_IRQ_MODE
#   define VSF_TEST_DMA_MEM2MEM_IRQ_MODE            (VSF_DMA_MEMORY_TO_MEMORY | VSF_DMA_SRC_ADDR_INCREMENT | VSF_DMA_DST_ADDR_INCREMENT | VSF_DMA_SRC_WIDTH_BYTES_4 | VSF_DMA_DST_WIDTH_BYTES_4)
#endif

#ifndef VSF_TEST_DMA_MEM2MEM_IRQ_PATTERN_BYTE
#   define VSF_TEST_DMA_MEM2MEM_IRQ_PATTERN_BYTE    0xA5
#endif

#ifndef VSF_TEST_DMA_MEM2MEM_IRQ_SPIN_COUNT
#   define VSF_TEST_DMA_MEM2MEM_IRQ_SPIN_COUNT      10000
#endif

#ifndef VSF_TEST_DMA_MEM2MEM_IRQ_PRIO
#   define VSF_TEST_DMA_MEM2MEM_IRQ_PRIO            vsf_arch_prio_invalid
#endif

#ifndef VSF_TEST_DMA_MEM2MEM_IRQ_BUF_SIZE
#   define VSF_TEST_DMA_MEM2MEM_IRQ_BUF_SIZE        32
#endif

#ifndef VSF_TEST_DMA_MEM2MEM_IRQ_PARAMS_INIT
#   define VSF_TEST_DMA_MEM2MEM_IRQ_PARAMS_INIT     { .idx = 0, .expect_pass = true }
#endif

/*============================ TYPES =========================================*/

#if VSF_TEST_DMA_MEM2MEM_IRQ_ENABLE == ENABLED
typedef struct vsf_test_dma_mem2mem_irq_data_t {
    volatile bool irq_fired;
} vsf_test_dma_mem2mem_irq_data_t;
#endif

typedef struct vsf_test_dma_mem2mem_irq_params_t {
    uint8_t idx;
    bool    expect_pass;
} vsf_test_dma_mem2mem_irq_params_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_test_suite_t vsf_test_dma_mem2mem_irq;

/*============================ PROTOTYPES ====================================*/

extern void vsf_test_dma_mem2mem_irq_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

#endif /* __VSF_TEST_DMA_MEM2MEM_IRQ_H__ */
/* EOF */
