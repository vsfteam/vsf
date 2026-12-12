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

#ifndef __VSF_TEST_SPI_LOOPBACK_H__
#define __VSF_TEST_SPI_LOOPBACK_H__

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

#ifndef VSF_TEST_SPI_LOOPBACK_ENABLE
#if defined(VSF_TEST_SPI_ENABLE) && (VSF_TEST_SPI_ENABLE == DISABLED)
#define VSF_TEST_SPI_LOOPBACK_ENABLE DISABLED
#elif defined(VSF_HAL_USE_SPI) && (VSF_HAL_USE_SPI == ENABLED)
#define VSF_TEST_SPI_LOOPBACK_ENABLE ENABLED
#else
#define VSF_TEST_SPI_LOOPBACK_ENABLE DISABLED
#endif
#endif

#ifndef VSF_TEST_SPI_LOOPBACK_MAX_DATA_LEN
#define VSF_TEST_SPI_LOOPBACK_MAX_DATA_LEN 256
#endif

#ifndef VSF_TEST_SPI_LOOPBACK_CASE_COUNT
#define VSF_TEST_SPI_LOOPBACK_CASE_COUNT 1
#endif

#ifndef VSF_TEST_SPI_LOOPBACK_SUITE_TIMEOUT_MS
#define VSF_TEST_SPI_LOOPBACK_SUITE_TIMEOUT_MS 5000u
#endif

#ifndef VSF_TEST_SPI_LOOPBACK_PATTERN_BYTE
#define VSF_TEST_SPI_LOOPBACK_PATTERN_BYTE 0xA5
#endif

#ifndef VSF_TEST_SPI_LOOPBACK_PRIO
#define VSF_TEST_SPI_LOOPBACK_PRIO vsf_arch_prio_1
#endif

#ifndef VSF_TEST_SPI_LOOPBACK_PARAMS_INIT
#define VSF_TEST_SPI_LOOPBACK_PARAMS_INIT { .idx = 0, .mode = 0, .clock_hz = 1000000, .data_len = 64 }
#endif

/*============================ TYPES =========================================*/

typedef struct vsf_test_spi_loopback_params_t {
    uint8_t idx;
    uint32_t mode;
    uint32_t clock_hz;
    uint16_t data_len;
} vsf_test_spi_loopback_params_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_test_suite_t vsf_test_spi_loopback;

/*============================ PROTOTYPES ====================================*/

extern void vsf_test_spi_loopback_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

#ifdef __cplusplus
}
#endif

#endif /* __VSF_TEST_SPI_LOOPBACK_H__ */
/* EOF */
