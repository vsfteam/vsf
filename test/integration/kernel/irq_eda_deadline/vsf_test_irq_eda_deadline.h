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

#ifndef __VSF_TEST_IRQ_EDA_DEADLINE_H__
#define __VSF_TEST_IRQ_EDA_DEADLINE_H__

/*============================ INCLUDES ======================================*/

#include "component/test/vsf_test/vsf_test.h"

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef void (*vsf_irq_eda_deadline_irq_cb_t)(void *ctx, uint32_t seq, uint64_t arrival_us, uint64_t isr_post_us);
typedef void (*vsf_irq_eda_deadline_mid_cb_t)(void *ctx);

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_test_suite_t vsf_test_kernel_irq_eda_deadline;

/*============================ PROTOTYPES ====================================*/

extern void irq_eda_deadline_host_boot(void);
extern void irq_eda_deadline_host_pump(void);

extern void irq_eda_deadline_sim_reset(uint32_t total_frames, uint32_t period_us, uint32_t isr_cost_us,
                                       vsf_irq_eda_deadline_irq_cb_t irq_cb, void *irq_ctx);
extern void irq_eda_deadline_sim_config_mid(bool enabled, uint32_t first_arrival_us, uint32_t period_us,
                                            uint32_t total_jobs, vsf_irq_eda_deadline_mid_cb_t mid_cb, void *mid_ctx);
extern void irq_eda_deadline_sim_run_until_done(bool (*is_done_fn)(void *ctx), void *ctx);
extern void irq_eda_deadline_sim_work_us(uint32_t work_us);
extern uint64_t irq_eda_deadline_sim_now_us(void);
extern uint64_t irq_eda_deadline_ref_now_us(void);
extern uint64_t irq_eda_deadline_dut_now_us(void);

extern uint32_t irq_eda_deadline_pool_total(void);
extern uint32_t irq_eda_deadline_pool_free(void);
extern uint32_t irq_eda_deadline_pool_min_free(void);

#ifdef __cplusplus
}
#endif

#endif /* __VSF_TEST_IRQ_EDA_DEADLINE_H__ */
