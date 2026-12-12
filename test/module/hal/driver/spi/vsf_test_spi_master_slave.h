/*****************************************************************************
 *   Copyright(C)2009-2026 by VSF Team                                       *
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
 ****************************************************************************/

#ifndef __VSF_TEST_SPI_MASTER_SLAVE_H__
#define __VSF_TEST_SPI_MASTER_SLAVE_H__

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

#ifndef VSF_TEST_SPI_MASTER_SLAVE_ENABLE
#if defined(VSF_TEST_SPI_ENABLE) && (VSF_TEST_SPI_ENABLE == DISABLED)
#define VSF_TEST_SPI_MASTER_SLAVE_ENABLE DISABLED
#elif defined(VSF_HAL_USE_SPI) && (VSF_HAL_USE_SPI == ENABLED)
#define VSF_TEST_SPI_MASTER_SLAVE_ENABLE ENABLED
#else
#define VSF_TEST_SPI_MASTER_SLAVE_ENABLE DISABLED
#endif
#endif

#ifndef VSF_TEST_SPI_MASTER_SLAVE_CASE_COUNT
#define VSF_TEST_SPI_MASTER_SLAVE_CASE_COUNT 1
#endif

#ifndef VSF_TEST_SPI_MASTER_SLAVE_SUITE_TIMEOUT_MS
#define VSF_TEST_SPI_MASTER_SLAVE_SUITE_TIMEOUT_MS 10000u
#endif

#ifndef VSF_TEST_SPI_MASTER_SLAVE_MAX_DATA_LEN
#define VSF_TEST_SPI_MASTER_SLAVE_MAX_DATA_LEN 64u
#endif

#ifndef VSF_TEST_SPI_MASTER_SLAVE_FRAMES
#define VSF_TEST_SPI_MASTER_SLAVE_FRAMES 4u
#endif

#ifndef VSF_TEST_SPI_MASTER_SLAVE_CLOCK_HZ
#define VSF_TEST_SPI_MASTER_SLAVE_CLOCK_HZ 1000000u
#endif

#ifndef VSF_TEST_SPI_MASTER_SLAVE_PRIO
#define VSF_TEST_SPI_MASTER_SLAVE_PRIO vsf_arch_prio_highest
#endif

#ifndef VSF_TEST_SPI_MASTER_SLAVE_TIMEOUT_MS
#define VSF_TEST_SPI_MASTER_SLAVE_TIMEOUT_MS 2000u
#endif

#ifndef VSF_TEST_SPI_MASTER_SLAVE_PARAMS_INIT
#define VSF_TEST_SPI_MASTER_SLAVE_PARAMS_INIT \
    { .idx = 0, .mode = VSF_SPI_MODE_0, .clock_hz = VSF_TEST_SPI_MASTER_SLAVE_CLOCK_HZ, .data_len = 32u }
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

#if (VSF_TEST_SPI_MASTER_SLAVE_ENABLE == ENABLED) && (VSF_HAL_USE_SPI == ENABLED)
typedef struct vsf_test_spi_pair_t {
    vsf_spi_t *master;
    vsf_spi_t *slave;
} vsf_test_spi_pair_t;

typedef struct vsf_test_spi_master_slave_data_t {
    volatile bool master_rx_cpl;
    volatile bool slave_rx_cpl;
    uint8_t master_tx[VSF_TEST_SPI_MASTER_SLAVE_MAX_DATA_LEN];
    uint8_t master_rx[VSF_TEST_SPI_MASTER_SLAVE_MAX_DATA_LEN];
    uint8_t slave_tx[VSF_TEST_SPI_MASTER_SLAVE_MAX_DATA_LEN];
    uint8_t slave_rx[VSF_TEST_SPI_MASTER_SLAVE_MAX_DATA_LEN];
} vsf_test_spi_master_slave_data_t;
#endif

typedef struct vsf_test_spi_master_slave_params_t {
    uint8_t idx;
    uint32_t mode;
    uint32_t clock_hz;
    uint16_t data_len;
} vsf_test_spi_master_slave_params_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_test_suite_t vsf_test_spi_master_slave;

/*============================ PROTOTYPES ====================================*/

extern void vsf_test_spi_master_slave_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv);

#ifdef __cplusplus
}
#endif

#endif /* __VSF_TEST_SPI_MASTER_SLAVE_H__ */
/* EOF */
