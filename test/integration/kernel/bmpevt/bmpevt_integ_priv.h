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

#ifndef __BMPEVT_INTEG_PRIV_H__
#define __BMPEVT_INTEG_PRIV_H__

#define __VSF_EDA_CLASS_INHERIT__

#include "vsf.h"
#include "component/test/vsf_test/vsf_test.h"

#ifdef __WIN__
#   ifndef WIN32_LEAN_AND_MEAN
#       define WIN32_LEAN_AND_MEAN
#   endif
#   include <windows.h>
#else
#   include <pthread.h>
#   include <unistd.h>
#endif

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define EVT_BIT0        (1u << 0)
#define EVT_BIT1        (1u << 1)
#define EVT_BIT2        (1u << 2)
#define EVT_BIT3        (1u << 3)
#define EVT_BIT31       (1u << 31)

typedef enum bmpevt_cmd_t {
    BMPEVT_CMD_NONE = 0,
    BMPEVT_CMD_AND_OR_AUTORESET,
    BMPEVT_CMD_SELECTIVE_CANCEL,
    BMPEVT_CMD_REAL_TIMER_CANCEL0,
    BMPEVT_CMD_POLLING_RESCUE,
    BMPEVT_CMD_PEND_WHILE_POLLING,
    BMPEVT_CMD_ADAPTERS_AND_BRIDGE,
    BMPEVT_CMD_QUIT,
} bmpevt_cmd_t;

typedef struct integ_waiter_t {
    vsf_teda_t teda;
    vsf_bmpevt_t *bmpevt;
    vsf_bmpevt_pender_t pender;
    vsf_timeout_tick_t timeout;
    bool defer_until_user_evt;
    vsf_err_t pend_err;
    int get_cnt;
    int cancel_cnt;
    int timeout_cnt;
    int pending_cnt;
    int done;
    vsf_sync_reason_t last_reason;
    void (*on_pre_timer_poll)(struct integ_waiter_t *ctx);
    void *user_arg;
} integ_waiter_t;

typedef struct integ_sim_adapter_t {
    implement(vsf_bmpevt_adapter_t)
    int init_cnt;
    int reset_cnt;
} integ_sim_adapter_t;

typedef struct case0_result_t {
    int early_and_get;
    int early_and_pending;
    int early_and_done;
    int and_get;
    int and_done;
    vsf_err_t post_autoreset_b0;
    vsf_err_t post_autoreset_b1;
    int or_get;
    int or_done;
    vsf_err_t b2_before_reset;
    vsf_err_t b2_after_reset;
} case0_result_t;

typedef struct case1_result_t {
    int w0_cancel_mid;
    int w0_done_mid;
    int w1_cancel_mid;
    int w1_done_mid;
    int w2_cancel_mid;
    int w2_done_mid;
    int w0_get;
    int w0_done;
    int w2_get;
    int w2_done;
    int c0_cancel;
    int c0_done;
    int c1_cancel;
    int c1_done;
} case1_result_t;

typedef struct case2_result_t {
    int t_short_timeout;
    int t_short_get;
    int t_short_done;
    int t_long_get;
    int t_long_timeout;
    int t_long_done;
    vsf_err_t timeout0_cancelled_err;
    vsf_err_t imm_pend_err;
    int imm_get;
    int imm_done;
} case2_result_t;

typedef struct case3_result_t {
    int w0_cancel;
    int w0_done;
    int w1_get;
    int w1_done;
    vsf_err_t w_after_pend_err;
    int w_after_done;
    int t0_timeout;
    int t0_done;
    int t1_get;
    int t1_done;
    vsf_err_t t_after_pend_err;
    int t_after_done;
} case3_result_t;

typedef struct case4_result_t {
    int w0_get_mid;
    int w1_get_mid;
    vsf_err_t w_late_pend_err;
    int w_late_get;
    int w_late_done;
    vsf_err_t w_after_pend_err;
    int w_after_done;
    int w0_cancel_end;
    int w1_cancel_end;
} case4_result_t;

typedef struct case5_result_t {
    int adp0_init;
    int adp31_init;
    int adp0_reset;
    int adp31_reset;
    int sw0_get;
    int sw0_done;
    int sw1_before_get;
    int sw1_before_done;
    int sw1_after_get;
    int sw1_after_done;
    int pw0_get;
    int pw0_done;
    int pw1_get;
    int pw1_done;
} case5_result_t;

typedef struct bmpevt_integ_state_t {
    vsf_teda_t coord;
#ifdef __WIN__
    CRITICAL_SECTION lock;
    HANDLE thread;
#else
    pthread_mutex_t lock;
    pthread_t thread;
#endif
    volatile bool booted;
    volatile bool stopped;
    volatile bmpevt_cmd_t active_cmd;
    volatile bool cmd_pending;
    volatile bool cmd_ack;
    uint8_t step;
    uint16_t retry_cnt;
    case0_result_t res0;
    case1_result_t res1;
    case2_result_t res2;
    case3_result_t res3;
    case4_result_t res4;
    case5_result_t res5;
} bmpevt_integ_state_t;

extern bmpevt_integ_state_t g_integ;

int integ_start_waiter(integ_waiter_t *ctx, vsf_bmpevt_t *bmpevt, uint32_t mask,
                       uint8_t op, vsf_timeout_tick_t timeout, bool defer_user_evt);
void integ_finish_cmd(void);
void integ_step_case0(void);
void integ_step_case1(void);
void integ_step_case2(void);
void integ_step_case3(void);
void integ_step_case4(void);
void integ_step_case5(void);

#endif /* __BMPEVT_INTEG_PRIV_H__ */
