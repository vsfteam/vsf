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

#ifndef __VSF_TEST_HAL_SPEC_SYNC_H__
#define __VSF_TEST_HAL_SPEC_SYNC_H__

/*============================ INCLUDES ======================================*/

#include "hal/driver/driver.h"
#include "component/test/vsf_test/vsf_spec_runner.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct vsf_board_sync_line_t {
    uint16_t line_id;
    uint8_t idle_level;
    uint8_t port_idx;
    void *gpio;
    uint64_t pin_mask;
    void *exti;
    uint64_t exti_mask;
} vsf_board_sync_line_t;

typedef struct vsf_spec_sync_state_t {
    const vsf_board_sync_line_t *line;
    uint16_t line_id;
    uint8_t armed;
    uint8_t idle_level;
    uint8_t active_level;
    volatile uint8_t last_level;
    volatile uint8_t self_driving;
    uint8_t has_consumed_active;
    volatile uint32_t active_edge_seq;
    volatile uint32_t idle_edge_seq;
    uint32_t consumed_active_seq;
    uint32_t consumed_idle_seq;
} vsf_spec_sync_state_t;

typedef struct vsf_spec_sync_ctx_t vsf_spec_sync_ctx_t;

typedef struct vsf_spec_sync_hw_ops_t {
    bool (*arm)(const vsf_board_sync_line_t *line, vsf_spec_sync_ctx_t *sync_ctx);
    void (*disarm)(const vsf_board_sync_line_t *line);
    bool (*set_output)(const vsf_board_sync_line_t *line, uint8_t level);
    void (*set_input)(const vsf_board_sync_line_t *line);
    uint8_t (*read_level)(const vsf_board_sync_line_t *line);
    void (*irq_clear)(const vsf_board_sync_line_t *line);
} vsf_spec_sync_hw_ops_t;

struct vsf_spec_sync_ctx_t {
    const vsf_board_sync_line_t *lines;
    uint16_t line_count;
    const vsf_spec_sync_hw_ops_t *hw_ops;
    const vsf_test_t *engine;
    vsf_spec_sync_state_t sync;
};

/*============================ GLOBAL VARIABLES ==============================*/

#if (VSF_HAL_USE_GPIO == ENABLED) && (VSF_HAL_USE_EXTI == ENABLED)
extern const vsf_spec_sync_hw_ops_t vsf_test_hal_spec_sync_hw_ops;
extern const vsf_spec_ops_t vsf_test_hal_spec_sync_ops;
extern const vsf_test_suite_t vsf_test_hal_spec_gpio_sync;
#endif

/*============================ PROTOTYPES ====================================*/

extern void vsf_spec_sync_init(vsf_spec_sync_ctx_t *ctx, const vsf_test_t *engine);
extern void vsf_spec_sync_attach(vsf_spec_sync_ctx_t *ctx, vsf_spec_runner_t *runner);
extern void vsf_spec_sync_set_lines(vsf_spec_sync_ctx_t *ctx, const vsf_board_sync_line_t *lines, uint16_t count);
extern const vsf_board_sync_line_t *vsf_board_get_sync_lines(uint16_t *count_out);
extern const vsf_board_sync_line_t *vsf_spec_sync_find_line(const vsf_spec_sync_ctx_t *ctx, uint16_t line_id);
extern void vsf_spec_sync_set_hw_ops(vsf_spec_sync_ctx_t *ctx, const vsf_spec_sync_hw_ops_t *hw_ops);
extern void vsf_spec_sync_sample_level(vsf_spec_sync_ctx_t *ctx, uint8_t cur_level);
extern void vsf_spec_sync_on_exti_isr(vsf_spec_sync_ctx_t *ctx);
extern void vsf_spec_sync_disarm(vsf_spec_state_t *state, void *sync_target);
extern void vsf_spec_exec_signal_peer(vsf_test_ctx_t *ctx, const vsf_spec_ops_t *ops, const vsf_spec_case_t *spec_case,
                                      uint16_t step_idx, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step,
                                      void *sync_target);
extern void vsf_spec_exec_wait_peer(vsf_test_ctx_t *ctx, const vsf_spec_ops_t *ops, const vsf_spec_case_t *spec_case,
                                    uint16_t step_idx, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step,
                                    void *sync_target);

#ifdef __cplusplus
}
#endif

#endif /* __VSF_TEST_HAL_SPEC_SYNC_H__ */
