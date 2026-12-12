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

#ifndef __VSF_SPEC_SEQ_H__
#define __VSF_SPEC_SEQ_H__

/*============================ INCLUDES ======================================*/

#include "./vsf_spec_runner.h"

#if (VSF_USE_TEST == ENABLED) && (VSF_TEST_CFG_SPEC_RUNNER == ENABLED) && (VSF_TEST_CFG_SPEC_SEQ == ENABLED)

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#ifndef VSF_SPEC_SEQ_MAX_STEPS
#define VSF_SPEC_SEQ_MAX_STEPS 128u
#endif

#ifndef VSF_SPEC_SEQ_MAX_POOL
#define VSF_SPEC_SEQ_MAX_POOL 32u
#endif

#ifndef VSF_SPEC_SEQ_NAME_MAX
#define VSF_SPEC_SEQ_NAME_MAX 32u
#endif

#ifndef VSF_SPEC_SEQ_KV_MAX
#define VSF_SPEC_SEQ_KV_MAX 256u
#endif

#define VSF_SPEC_SEQ_CRC_INIT          0xFFFFu
#define VSF_SPEC_SEQ_CRC_POLY          0x1021u
#define VSF_SPEC_SEQ_WIRE_VERSION      2u
#define VSF_SPEC_SEQ_HEADER_WIRE_BYTES 5u
#define VSF_SPEC_SEQ_STEP_WIRE_BYTES   8u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef enum vsf_spec_seq_state_t {
    VSF_SPEC_SEQ_STATE_IDLE = 0,
    VSF_SPEC_SEQ_STATE_LOADING = 1,
    VSF_SPEC_SEQ_STATE_READY = 2,
    VSF_SPEC_SEQ_STATE_RUNNING = 3,
    VSF_SPEC_SEQ_STATE_LOCKED_ERR = 4,
} vsf_spec_seq_state_t;

typedef struct vsf_spec_seq_t {
    vsf_test_t *engine;
    vsf_spec_runner_t *runner;
    vsf_spec_seq_state_t state;
    char domain[VSF_SPEC_SEQ_NAME_MAX];
    char inst_name[VSF_SPEC_SEQ_NAME_MAX];
    const vsf_test_inst_t *inst;
    const vsf_spec_ops_t *ops;
    vsf_spec_step_t steps[VSF_SPEC_SEQ_MAX_STEPS];
    uint32_t pool[VSF_SPEC_SEQ_MAX_POOL];
    uint16_t total_steps;
    uint16_t loaded_steps;
    uint16_t loaded_pool;
    uint16_t expected_crc16;
    uint16_t computed_crc16;
    char kv_buf[VSF_SPEC_SEQ_KV_MAX];
} vsf_spec_seq_t;

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ PROTOTYPES ====================================*/

extern void vsf_spec_seq_init(vsf_spec_seq_t *seq, vsf_test_t *test, vsf_spec_runner_t *runner);
extern void vsf_spec_seq_mount(vsf_spec_seq_t *seq, vsf_test_t *test, vsf_spec_runner_t *runner);
extern uint16_t vsf_spec_seq_crc16_update(uint16_t crc, const uint8_t *data, size_t len);
extern uint16_t vsf_spec_seq_crc16_calc(const uint8_t *data, size_t len);
extern void vsf_spec_seq_encode_header_le(uint16_t step_count, uint16_t pool_count,
                                          uint8_t out_bytes[VSF_SPEC_SEQ_HEADER_WIRE_BYTES]);
extern void vsf_spec_seq_encode_u32_le(uint32_t word, uint8_t out_bytes[4]);
extern void vsf_spec_seq_encode_step_le(const vsf_spec_step_t *step, uint8_t out_bytes[VSF_SPEC_SEQ_STEP_WIRE_BYTES]);
extern uint16_t vsf_spec_seq_calc_payload_crc16(const vsf_spec_step_t *steps, uint16_t step_count, const uint32_t *pool,
                                                uint16_t pool_count);
extern bool vsf_spec_seq_shell_cmd(vsf_test_t *engine, const char *cmd, char *cursor, void *user_ptr);
extern void vsf_spec_seq_on_overflow(vsf_test_t *engine, void *user_ptr);
extern vsf_spec_seq_state_t vsf_spec_seq_get_state(const vsf_spec_seq_t *seq);
extern bool vsf_spec_seq_is_locked(const vsf_spec_seq_t *seq);

#ifdef __cplusplus
}
#endif

#endif /* VSF_USE_TEST == ENABLED && VSF_TEST_CFG_SPEC_RUNNER == ENABLED && VSF_TEST_CFG_SPEC_SEQ == ENABLED */
#endif /* __VSF_SPEC_SEQ_H__ */
