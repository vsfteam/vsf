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

#ifndef __VSF_TEST_KERNEL_SPEC_H__
#define __VSF_TEST_KERNEL_SPEC_H__

/*============================ INCLUDES ======================================*/

#include "component/test/vsf_test/vsf_spec_runner.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef enum vsf_kernel_spec_queue_op_t {
    VSF_KERNEL_QUEUE_OP_SEND = 1u,
    VSF_KERNEL_QUEUE_OP_RECV = 2u,
    VSF_KERNEL_QUEUE_OP_WAITER_SEND = 3u,
    VSF_KERNEL_QUEUE_OP_WAITER_RECV = 4u,
    VSF_KERNEL_QUEUE_OP_SEND_ISR = 5u,
    VSF_KERNEL_QUEUE_OP_RECV_ISR = 6u,
    VSF_KERNEL_QUEUE_OP_SET_REJECT_DEQ = 7u,
    VSF_KERNEL_QUEUE_OP_SET_REJECT_ENQ = 8u,
    VSF_KERNEL_QUEUE_OP_WAIT_DONE = 9u,
    VSF_KERNEL_QUEUE_OP_ADVANCE_MS = 10u,
    VSF_KERNEL_QUEUE_OP_EXPECT_CNT = 11u,
    VSF_KERNEL_QUEUE_OP_EXPECT_REASON = 12u,
    VSF_KERNEL_QUEUE_OP_EXPECT_CPL_CNT = 13u,
    VSF_KERNEL_QUEUE_OP_EXPECT_RETRY_CNT = 14u,
    VSF_KERNEL_QUEUE_OP_SEND_AND_STEAL = 15u,
} vsf_kernel_spec_queue_op_t;

typedef enum vsf_kernel_spec_timer_op_t {
    VSF_KERNEL_TIMER_OP_ADD_MS = 1u,
    VSF_KERNEL_TIMER_OP_ADD_ISR_MS = 2u,
    VSF_KERNEL_TIMER_OP_REMOVE_ISR = 3u,
    VSF_KERNEL_TIMER_OP_SET_REARM = 4u,
    VSF_KERNEL_TIMER_OP_ADVANCE_MS = 5u,
    VSF_KERNEL_TIMER_OP_WAIT_FIRE = 6u,
    VSF_KERNEL_TIMER_OP_EXPECT_FIRE_CNT = 7u,
} vsf_kernel_spec_timer_op_t;

/*============================ GLOBAL VARIABLES ==============================*/

extern const vsf_spec_ops_t vsf_test_kernel_eda_queue_ops;
extern const vsf_spec_ops_t vsf_test_kernel_cb_timer_ops;

extern const vsf_test_suite_t vsf_test_kernel_spec_eda_queue;
extern const vsf_test_suite_t vsf_test_kernel_spec_cb_timer;

/*============================ PROTOTYPES ====================================*/

extern void vsf_test_kernel_spec_register(vsf_test_t *engine);

#ifdef __cplusplus
}
#endif

#endif /* __VSF_TEST_KERNEL_SPEC_H__ */
