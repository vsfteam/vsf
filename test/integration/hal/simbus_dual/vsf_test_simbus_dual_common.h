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

#ifndef __VSF_TEST_SIMBUS_DUAL_COMMON_H__
#define __VSF_TEST_SIMBUS_DUAL_COMMON_H__

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal.h"
#include "hal/driver/vsf/simbus/vsf_sim_bus_hal.h"
#include "component/test/vsf_test/vsf_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct vsf_simbus_dual_irq_log_t {
    uint32_t count;
    uint32_t accum_mask;
    uint32_t last_mask;
} vsf_simbus_dual_irq_log_t;

typedef struct vsf_simbus_dual_rig_t {
    vsf_sim_bus_shm_t shm;
    vsf_sim_bus_ipc_t ipc_a;
    vsf_sim_bus_ipc_t ipc_b;
    vsf_sim_spi_t spi_a;
    vsf_sim_spi_t spi_b;
    vsf_sim_i2c_t i2c_a;
    vsf_sim_i2c_t i2c_b;
    vsf_sim_usart_t usart_a;
    vsf_sim_usart_t usart_b;
    vsf_simbus_dual_irq_log_t irq_a;
    vsf_simbus_dual_irq_log_t irq_b;
} vsf_simbus_dual_rig_t;

typedef struct vsf_simbus_dual_itf_ctx_t {
    vsf_simbus_dual_rig_t *rig;
    uint8_t buf_a_tx[64];
    uint8_t buf_a_rx[64];
    uint8_t buf_b_tx[64];
    uint8_t buf_b_rx[64];
    uint16_t comb_addr;
    uint16_t comb_tx_len;
    uint16_t comb_rx_len;
} vsf_simbus_dual_itf_ctx_t;

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ PROTOTYPES ====================================*/

extern void __simbus_dual_spi_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);
extern void __simbus_dual_i2c_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);
extern void __simbus_dual_usart_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);

extern void __simbus_dual_spi_itf_init(vsf_simbus_dual_rig_t *rig);
extern void __simbus_dual_spi_itf_step(vsf_simbus_dual_itf_ctx_t *ctx, const char *op, const char *line);
extern void __simbus_dual_i2c_itf_init(vsf_simbus_dual_rig_t *rig);
extern void __simbus_dual_i2c_itf_step(vsf_simbus_dual_itf_ctx_t *ctx, const char *op, const char *line);
extern void __simbus_dual_usart_itf_init(vsf_simbus_dual_rig_t *rig);
extern void __simbus_dual_usart_itf_step(vsf_simbus_dual_itf_ctx_t *ctx, const char *peer, const char *op,
                                         const char *line);

/*============================ IMPLEMENTATION ================================*/

static inline void __simbus_dual_irq_log_record(vsf_simbus_dual_irq_log_t *log, uint32_t irq_mask)
{
    log->count++;
    log->last_mask = irq_mask;
    log->accum_mask |= irq_mask;
}

static inline void __simbus_dual_rig_init(vsf_simbus_dual_rig_t *rig)
{
    memset(rig, 0, sizeof(*rig));
    VSF_TEST_ASSERT_ERR_NONE(vsf_sim_bus_ipc_init_loopback(&rig->ipc_a, &rig->ipc_b, &rig->shm));
    VSF_TEST_ASSERT_ERR_NONE(vsf_sim_spi_bind(&rig->spi_a, &rig->ipc_a, 0u));
    VSF_TEST_ASSERT_ERR_NONE(vsf_sim_spi_bind(&rig->spi_b, &rig->ipc_b, 0u));
    VSF_TEST_ASSERT_ERR_NONE(vsf_sim_i2c_bind(&rig->i2c_a, &rig->ipc_a, 0u));
    VSF_TEST_ASSERT_ERR_NONE(vsf_sim_i2c_bind(&rig->i2c_b, &rig->ipc_b, 0u));
    VSF_TEST_ASSERT_ERR_NONE(vsf_sim_usart_bind(&rig->usart_a, &rig->ipc_a, 0u));
    VSF_TEST_ASSERT_ERR_NONE(vsf_sim_usart_bind(&rig->usart_b, &rig->ipc_b, 0u));
}

static inline vsf_simbus_dual_rig_t *__simbus_dual_rig_alloc(void)
{
    vsf_simbus_dual_rig_t *rig = (vsf_simbus_dual_rig_t *)calloc(1u, sizeof(vsf_simbus_dual_rig_t));
    VSF_TEST_ASSERT(rig != NULL);
    __simbus_dual_rig_init(rig);
    return rig;
}

static inline void __simbus_dual_rig_free(vsf_simbus_dual_rig_t *rig)
{
    if (rig == NULL) {
        return;
    }
    vsf_sim_bus_ipc_close(&rig->ipc_b);
    vsf_sim_bus_ipc_close(&rig->ipc_a);
    free(rig);
}

#endif /* __VSF_TEST_SIMBUS_DUAL_COMMON_H__ */
