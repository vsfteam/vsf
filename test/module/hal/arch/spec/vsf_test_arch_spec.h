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

#ifndef __VSF_TEST_ARCH_SPEC_H__
#define __VSF_TEST_ARCH_SPEC_H__

/*============================ INCLUDES ======================================*/

#include "hal/driver/driver.h"
#include "component/test/vsf_test/vsf_spec_runner.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#define VSF_ARCH_SPEC_TRACE_CAP 16u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef enum vsf_arch_spec_custom_op_t {
    VSF_ARCH_SPEC_OP_CAP_PRIGROUP = 1u,
    VSF_ARCH_SPEC_OP_SWI_PREEMPT_SWEEP = 2u,
    VSF_ARCH_SPEC_OP_SWI_NON_PREEMPT = 3u,
    VSF_ARCH_SPEC_OP_SWI_NESTING_3LVL = 4u,
    VSF_ARCH_SPEC_OP_BASEPRI_SWEEP = 5u,
    VSF_ARCH_SPEC_OP_CRIT_PROTECT_INT = 6u,
    VSF_ARCH_SPEC_OP_EDA_CALLBACK_TIMER = 7u,
    VSF_ARCH_SPEC_OP_SYSTIMER_MONOTONIC_FREQ = 8u,
    VSF_ARCH_SPEC_OP_BAREMETAL_SYSTIMER_SET = 9u,
    VSF_ARCH_SPEC_OP_SYSTIMER_WRAP_EXPIRED = 10u,
    VSF_ARCH_SPEC_OP_BOOT_RESET_PERSIST = 11u,
    VSF_ARCH_SPEC_OP_BOOT_RESET_HANDOVER = 12u,
    VSF_ARCH_SPEC_OP_BOOT_RESET_MID_XFER = 13u,
} vsf_arch_spec_custom_op_t;

typedef enum vsf_arch_spec_trace_kind_t {
    VSF_ARCH_SPEC_TRACE_ENTER = 1u,
    VSF_ARCH_SPEC_TRACE_EXIT = 2u,
} vsf_arch_spec_trace_kind_t;

typedef struct vsf_arch_spec_trace_evt_t {
    uint8_t kind;
    uint8_t id;
    uint8_t prio;
    uint8_t depth;
} vsf_arch_spec_trace_evt_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_spec_ops_t vsf_test_arch_spec_ops;
extern const vsf_test_suite_t vsf_test_arch_spec;

/*============================ PROTOTYPES ====================================*/

extern bool vsf_arch_spec_verify_preempt(const vsf_arch_spec_trace_evt_t *evts, size_t count, uint8_t low_id,
                                         uint8_t high_id);
extern bool vsf_arch_spec_verify_non_preempt(const vsf_arch_spec_trace_evt_t *evts, size_t count, uint8_t first_id,
                                             uint8_t second_id);
extern bool vsf_arch_spec_verify_nesting_3level(const vsf_arch_spec_trace_evt_t *evts, size_t count, uint8_t id0,
                                                uint8_t id1, uint8_t id2);

#ifdef __cplusplus
}
#endif

#endif /* __VSF_TEST_ARCH_SPEC_H__ */
