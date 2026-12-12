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

#ifndef __VSF_TEST_DMA_SCATTER_GATHER_H__
#define __VSF_TEST_DMA_SCATTER_GATHER_H__

/*============================ INCLUDES ======================================*/

#include "vsf.h"
#include "component/test/vsf_test/vsf_test.h"
#if defined(__has_include)
#if __has_include("test_params_generated.h")
#include "test_params_generated.h"
#endif
#endif

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#ifndef VSF_TEST_DMA_SCATTER_GATHER_ENABLE
#if defined(VSF_TEST_DMA_ENABLE) && (VSF_TEST_DMA_ENABLE == DISABLED)
#define VSF_TEST_DMA_SCATTER_GATHER_ENABLE DISABLED
#elif defined(VSF_HAL_USE_DMA) && (VSF_HAL_USE_DMA == ENABLED)
#define VSF_TEST_DMA_SCATTER_GATHER_ENABLE ENABLED
#else
#define VSF_TEST_DMA_SCATTER_GATHER_ENABLE DISABLED
#endif
#endif

#ifndef VSF_TEST_DMA_SCATTER_GATHER_CASE_COUNT
#define VSF_TEST_DMA_SCATTER_GATHER_CASE_COUNT 3
#endif
#ifndef VSF_TEST_DMA_SCATTER_GATHER_SUITE_TIMEOUT_MS
#define VSF_TEST_DMA_SCATTER_GATHER_SUITE_TIMEOUT_MS 15000u
#endif
#ifndef VSF_TEST_DMA_SCATTER_GATHER_MODE
#define VSF_TEST_DMA_SCATTER_GATHER_MODE \
    (VSF_DMA_MEMORY_TO_MEMORY | VSF_DMA_SRC_ADDR_INCREMENT | VSF_DMA_DST_ADDR_INCREMENT | VSF_DMA_SRC_WIDTH_BYTE_1)
#endif

#ifndef VSF_TEST_DMA_SCATTER_GATHER_PATTERN_BYTE
#define VSF_TEST_DMA_SCATTER_GATHER_PATTERN_BYTE 0xA5
#endif

#ifndef VSF_TEST_DMA_SCATTER_GATHER_SPIN_COUNT
#define VSF_TEST_DMA_SCATTER_GATHER_SPIN_COUNT 100000
#endif

#ifndef VSF_TEST_DMA_SCATTER_GATHER_BUF_SIZE
#define VSF_TEST_DMA_SCATTER_GATHER_BUF_SIZE 64
#endif

#ifndef VSF_TEST_DMA_SCATTER_GATHER_SEGMENT_COUNT
#define VSF_TEST_DMA_SCATTER_GATHER_SEGMENT_COUNT 4
#endif

#ifndef VSF_TEST_DMA_SCATTER_GATHER_SEGMENT_TOTAL
#define VSF_TEST_DMA_SCATTER_GATHER_SEGMENT_TOTAL (VSF_TEST_DMA_SCATTER_GATHER_SEGMENT_COUNT * 2)
#endif

#ifndef VSF_TEST_DMA_SCATTER_GATHER_PARAMS_INIT
#define VSF_TEST_DMA_SCATTER_GATHER_PARAMS_INIT                           \
    { .idx = 0, .expect_pass = true }, { .idx = 1, .expect_pass = true }, \
    {                                                                     \
        .idx = 2, .expect_pass = true                                     \
    }
#endif

/*============================ TYPES =========================================*/

#if (VSF_TEST_DMA_SCATTER_GATHER_ENABLE == ENABLED) && (VSF_HAL_USE_DMA == ENABLED)
typedef struct vsf_test_dma_scatter_gather_data_t {
    uint8_t sg_src_buf[VSF_TEST_DMA_SCATTER_GATHER_BUF_SIZE * VSF_TEST_DMA_SCATTER_GATHER_SEGMENT_TOTAL];
    uint8_t sg_dst_buf[VSF_TEST_DMA_SCATTER_GATHER_BUF_SIZE * VSF_TEST_DMA_SCATTER_GATHER_SEGMENT_TOTAL];
    volatile bool sg_done;
} vsf_test_dma_scatter_gather_data_t;
#endif

typedef struct vsf_test_dma_scatter_gather_params_t {
    uint8_t idx;
    bool expect_pass;
} vsf_test_dma_scatter_gather_params_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_test_suite_t vsf_test_dma_scatter_gather;

/*============================ PROTOTYPES ====================================*/

extern void vsf_test_dma_scatter_gather_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

#ifdef __cplusplus
}
#endif

#endif /* __VSF_TEST_DMA_SCATTER_GATHER_H__ */
/* EOF */
