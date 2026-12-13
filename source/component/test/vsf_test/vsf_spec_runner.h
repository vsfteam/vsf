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

#ifndef __VSF_SPEC_RUNNER_H__
#define __VSF_SPEC_RUNNER_H__

/*============================ INCLUDES ======================================*/

#include "./vsf_test.h"

#if (VSF_USE_TEST == ENABLED) && (VSF_TEST_CFG_SPEC_RUNNER == ENABLED)

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#ifndef VSF_SPEC_ENABLE_MAX_POLLS
#define VSF_SPEC_ENABLE_MAX_POLLS 1000u
#endif

#ifndef VSF_SPEC_DISABLE_MAX_POLLS
#define VSF_SPEC_DISABLE_MAX_POLLS 1000u
#endif

#ifndef VSF_SPEC_CLEANUP_TIMEOUT_MS
#define VSF_SPEC_CLEANUP_TIMEOUT_MS 50u
#endif

#ifndef VSF_SPEC_BUF_SIZE
#define VSF_SPEC_BUF_SIZE 256u
#endif

#ifndef VSF_SPEC_MAX_OPS
#define VSF_SPEC_MAX_OPS 24u
#endif

#ifndef VSF_SPEC_EVT_RING_CAP
#define VSF_SPEC_EVT_RING_CAP 16u
#endif

#ifndef VSF_SPEC_CFG_LOOP_MAX_COUNT
#define VSF_SPEC_CFG_LOOP_MAX_COUNT 1000u
#endif

#ifndef VSF_SPEC_CFG_MAX_WAIT_BUDGET_MS
#define VSF_SPEC_CFG_MAX_WAIT_BUDGET_MS 30000u
#endif

#ifndef VSF_SPEC_SYNC_DEFAULT_TIMEOUT_MS
#define VSF_SPEC_SYNC_DEFAULT_TIMEOUT_MS 2000u
#endif

#ifndef VSF_SPEC_SYNC_IDLE_WAIT_MS
#define VSF_SPEC_SYNC_IDLE_WAIT_MS 200u
#endif

#ifndef VSF_SPEC_SYNC_GUARD_MS
#define VSF_SPEC_SYNC_GUARD_MS 2u
#endif

#define VSF_SPEC_PRNG_DEFAULT_SEED  0xA5A55A5Au
#define VSF_SPEC_RX_CANARY_BYTE     0xC3u

#define VSF_SPEC_FLAG_ARG1_POOL     (1u << 0)
#define VSF_SPEC_FLAG_ARG0_SYM_LEN  (1u << 1)
#define VSF_SPEC_FLAG_ARG0_POOL     (1u << 2)
#define VSF_SPEC_FLAG_ARG0_REG      (1u << 3)
#define VSF_SPEC_FLAG_ARG1_REG      (1u << 4)
#define VSF_SPEC_FLAG_ARG0_SRC_MASK (VSF_SPEC_FLAG_ARG0_SYM_LEN | VSF_SPEC_FLAG_ARG0_POOL | VSF_SPEC_FLAG_ARG0_REG)
#define VSF_SPEC_FLAG_ARG1_SRC_MASK (VSF_SPEC_FLAG_ARG1_POOL | VSF_SPEC_FLAG_ARG1_REG)
#define VSF_SPEC_FLAG_RESERVED_MASK 0xE0u

#if !defined(__COMMON_TYPE_H__)
#ifndef VSF_ERR_NOT_READY
#define VSF_ERR_NOT_READY 1
#endif

#ifndef VSF_ERR_NONE
#define VSF_ERR_NONE 0
#endif

#ifndef VSF_ERR_NOT_ENOUGH_RESOURCES
#define VSF_ERR_NOT_ENOUGH_RESOURCES -6
#endif

#ifndef VSF_ERR_FAIL
#define VSF_ERR_FAIL -7
#endif

#ifndef VSF_ERR_INVALID_PARAMETER
#define VSF_ERR_INVALID_PARAMETER -8
#endif

#ifndef VSF_ERR_INVALID_RANGE
#define VSF_ERR_INVALID_RANGE -9
#endif

#ifndef VSF_ERR_BUSY
#define VSF_ERR_BUSY -20
#endif
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/

#define VSF_SPEC_STEP_RAW(_op, _flags, _a0, _a1) { (uint8_t)(_op), (uint8_t)(_flags), (uint16_t)(_a0), (uint32_t)(_a1) }
#define VSF_SPEC_STEP_INIT(_mode)                VSF_SPEC_STEP_RAW(VSF_SPEC_OP_INIT, 0u, 0u, (uint32_t)(_mode))
#define VSF_SPEC_STEP_FINI()                     VSF_SPEC_STEP_RAW(VSF_SPEC_OP_FINI, 0u, 0u, 0u)
#define VSF_SPEC_STEP_ENABLE()                   VSF_SPEC_STEP_RAW(VSF_SPEC_OP_ENABLE, 0u, 0u, 0u)
#define VSF_SPEC_STEP_DISABLE()                  VSF_SPEC_STEP_RAW(VSF_SPEC_OP_DISABLE, 0u, 0u, 0u)
#define VSF_SPEC_STEP_DISABLE_ONCE()             VSF_SPEC_STEP_RAW(VSF_SPEC_OP_DISABLE_ONCE, 0u, 0u, 0u)
#define VSF_SPEC_STEP_IRQ_ENABLE(_mask)          VSF_SPEC_STEP_RAW(VSF_SPEC_OP_IRQ_ENABLE, 0u, 0u, (uint32_t)(_mask))
#define VSF_SPEC_STEP_IRQ_DISABLE(_mask)         VSF_SPEC_STEP_RAW(VSF_SPEC_OP_IRQ_DISABLE, 0u, 0u, (uint32_t)(_mask))
#define VSF_SPEC_STEP_CAP_CHECK(_cap)            VSF_SPEC_STEP_RAW(VSF_SPEC_OP_CAP_CHECK, 0u, 0u, (uint32_t)(_cap))
#define VSF_SPEC_STEP_START_XFER(_len, _flg) \
    VSF_SPEC_STEP_RAW(VSF_SPEC_OP_START_XFER, 0u, (uint16_t)(_len), (uint32_t)(_flg))
#define VSF_SPEC_STEP_START_XFER_SYM(_sym_len, _flg) \
    VSF_SPEC_STEP_RAW(VSF_SPEC_OP_START_XFER, VSF_SPEC_FLAG_ARG0_SYM_LEN, (uint16_t)(_sym_len), (uint32_t)(_flg))
#define VSF_SPEC_STEP_CANCEL()              VSF_SPEC_STEP_RAW(VSF_SPEC_OP_CANCEL, 0u, 0u, 0u)
#define VSF_SPEC_STEP_EXPECT_CPL_EVENT(_ev) VSF_SPEC_STEP_RAW(VSF_SPEC_OP_EXPECT_CPL_EVENT, 0u, (uint16_t)(_ev), 0u)
#define VSF_SPEC_STEP_INJECT_ERR_EVENT(_ev) VSF_SPEC_STEP_RAW(VSF_SPEC_OP_INJECT_ERR_EVENT, 0u, (uint16_t)(_ev), 0u)
#define VSF_SPEC_STEP_WAIT_CB(_ms, _mask) VSF_SPEC_STEP_RAW(VSF_SPEC_OP_WAIT_CB, 0u, (uint16_t)(_ms), (uint32_t)(_mask))
#define VSF_SPEC_STEP_DELAY_MS(_ms)       VSF_SPEC_STEP_RAW(VSF_SPEC_OP_DELAY_MS, 0u, (uint16_t)(_ms), 0u)
#define VSF_SPEC_STEP_EXPECT_BUSY(_b)     VSF_SPEC_STEP_RAW(VSF_SPEC_OP_EXPECT_BUSY, 0u, (uint16_t)(_b), 0u)
#define VSF_SPEC_STEP_EXPECT_CB(_cnt)     VSF_SPEC_STEP_RAW(VSF_SPEC_OP_EXPECT_CB_CNT, 0u, (uint16_t)(_cnt), 0u)
#define VSF_SPEC_STEP_EXPECT_ERR(_err)    VSF_SPEC_STEP_RAW(VSF_SPEC_OP_EXPECT_ERR, 0u, 0u, (uint32_t)(int32_t)(_err))
#define VSF_SPEC_STEP_EXPECT_DATA(_len)   VSF_SPEC_STEP_RAW(VSF_SPEC_OP_EXPECT_DATA, 0u, (uint16_t)(_len), 0u)
#define VSF_SPEC_STEP_EXPECT_DATA_SYM(_sym_len) \
    VSF_SPEC_STEP_RAW(VSF_SPEC_OP_EXPECT_DATA, VSF_SPEC_FLAG_ARG0_SYM_LEN, (uint16_t)(_sym_len), 0u)
#define VSF_SPEC_STEP_EXPECT_TX_CNT(_len) VSF_SPEC_STEP_RAW(VSF_SPEC_OP_EXPECT_TX_CNT, 0u, (uint16_t)(_len), 0u)
#define VSF_SPEC_STEP_EXPECT_TX_CNT_SYM(_sym_len) \
    VSF_SPEC_STEP_RAW(VSF_SPEC_OP_EXPECT_TX_CNT, VSF_SPEC_FLAG_ARG0_SYM_LEN, (uint16_t)(_sym_len), 0u)
#define VSF_SPEC_STEP_CUSTOM(_sub, _val) VSF_SPEC_STEP_RAW(VSF_SPEC_OP_CUSTOM, 0u, (uint16_t)(_sub), (uint32_t)(_val))
#define VSF_SPEC_STEP_SET_PATTERN(_pat)  VSF_SPEC_STEP_RAW(VSF_SPEC_OP_SET_PATTERN, 0u, 0u, (uint32_t)(_pat))
#define VSF_SPEC_STEP_FLASH_ERASE_SECTOR(_off) \
    VSF_SPEC_STEP_RAW(VSF_SPEC_OP_FLASH_ERASE_SECTOR, 0u, 0u, (uint32_t)(_off))
#define VSF_SPEC_STEP_FLASH_WRITE(_len, _off) \
    VSF_SPEC_STEP_RAW(VSF_SPEC_OP_FLASH_WRITE, 0u, (uint16_t)(_len), (uint32_t)(_off))
#define VSF_SPEC_STEP_FLASH_WRITE_SYM(_sym_len, _off) \
    VSF_SPEC_STEP_RAW(VSF_SPEC_OP_FLASH_WRITE, VSF_SPEC_FLAG_ARG0_SYM_LEN, (uint16_t)(_sym_len), (uint32_t)(_off))
#define VSF_SPEC_STEP_FLASH_READ(_len, _off) \
    VSF_SPEC_STEP_RAW(VSF_SPEC_OP_FLASH_READ, 0u, (uint16_t)(_len), (uint32_t)(_off))
#define VSF_SPEC_STEP_FLASH_READ_SYM(_sym_len, _off) \
    VSF_SPEC_STEP_RAW(VSF_SPEC_OP_FLASH_READ, VSF_SPEC_FLAG_ARG0_SYM_LEN, (uint16_t)(_sym_len), (uint32_t)(_off))
#define VSF_SPEC_STEP_SET_SEED(_seed) VSF_SPEC_STEP_RAW(VSF_SPEC_OP_SET_SEED, 0u, 0u, (uint32_t)(_seed))
#define VSF_SPEC_STEP_RAND_RANGE(_reg, _pool_idx) \
    VSF_SPEC_STEP_RAW(VSF_SPEC_OP_RAND_RANGE, VSF_SPEC_FLAG_ARG1_POOL, (uint16_t)(_reg), (uint32_t)(_pool_idx))
#define VSF_SPEC_STEP_LOOP_BEGIN(_count) VSF_SPEC_STEP_RAW(VSF_SPEC_OP_LOOP_BEGIN, 0u, (uint16_t)(_count), 0u)
#define VSF_SPEC_STEP_LOOP_END()         VSF_SPEC_STEP_RAW(VSF_SPEC_OP_LOOP_END, 0u, 0u, 0u)
#define VSF_SPEC_STEP_SIGNAL_PEER(_line_id, _hold_ms) \
    VSF_SPEC_STEP_RAW(VSF_SPEC_OP_SIGNAL_PEER, 0u, (uint16_t)(_line_id), (uint32_t)(_hold_ms))
#define VSF_SPEC_STEP_WAIT_PEER(_line_id, _timeout_ms) \
    VSF_SPEC_STEP_RAW(VSF_SPEC_OP_WAIT_PEER, 0u, (uint16_t)(_line_id), (uint32_t)(_timeout_ms))

#define VSF_SPEC_SUITE_DEFINE(_sym, _name, _tags, _cap, _ops, _cases) \
    static const vsf_spec_suite_desc_t __##_sym##_desc = {            \
        .ops        = &(_ops),                                        \
        .cases      = (_cases),                                       \
        .case_count = (uint16_t)dimof(_cases),                        \
        .cap_tag    = (_cap),                                         \
    };                                                                \
    const vsf_test_suite_t _sym = {                                   \
        .name          = (_name),                                     \
        .tags          = (_tags),                                     \
        .cap_req       = (_cap),                                      \
        .exec_mode     = VSF_TEST_EXEC_SYNC,                          \
        .case_count    = (uint16_t)dimof(_cases),                     \
        .params_stride = 0u,                                          \
        .params_table  = &__##_sym##_desc,                            \
        .run_fn        = vsf_spec_suite_run,                          \
    };                                                                \
    VSF_TEST_SUITE_REGISTER(_sym)

/*============================ TYPES =========================================*/

typedef enum vsf_spec_op_t {
    VSF_SPEC_OP_INIT = 0,
    VSF_SPEC_OP_FINI = 1,
    VSF_SPEC_OP_ENABLE = 2,
    VSF_SPEC_OP_DISABLE = 3,
    VSF_SPEC_OP_DISABLE_ONCE = 4,
    VSF_SPEC_OP_IRQ_ENABLE = 5,
    VSF_SPEC_OP_IRQ_DISABLE = 6,
    VSF_SPEC_OP_CAP_CHECK = 7,
    VSF_SPEC_OP_START_XFER = 8,
    VSF_SPEC_OP_CANCEL = 9,
    VSF_SPEC_OP_EXPECT_CPL_EVENT = 10,
    VSF_SPEC_OP_INJECT_ERR_EVENT = 11,
    VSF_SPEC_OP_WAIT_CB = 12,
    VSF_SPEC_OP_DELAY_MS = 13,
    VSF_SPEC_OP_EXPECT_BUSY = 14,
    VSF_SPEC_OP_EXPECT_CB_CNT = 15,
    VSF_SPEC_OP_EXPECT_ERR = 16,
    VSF_SPEC_OP_EXPECT_DATA = 17,
    VSF_SPEC_OP_EXPECT_TX_CNT = 18,
    VSF_SPEC_OP_CUSTOM = 19,
    VSF_SPEC_OP_SET_PATTERN = 20,
    VSF_SPEC_OP_FLASH_ERASE_SECTOR = 21,
    VSF_SPEC_OP_FLASH_WRITE = 22,
    VSF_SPEC_OP_FLASH_READ = 23,
    VSF_SPEC_OP_SET_SEED = 24,
    VSF_SPEC_OP_RAND_RANGE = 25,
    VSF_SPEC_OP_LOOP_BEGIN = 26,
    VSF_SPEC_OP_LOOP_END = 27,
    VSF_SPEC_OP_SIGNAL_PEER = 28,
    VSF_SPEC_OP_WAIT_PEER = 29,
} vsf_spec_op_t;

typedef enum vsf_spec_sim_event_t {
    VSF_SPEC_SIM_NONE = 0,
    VSF_SPEC_SIM_CPL = 1,
    VSF_SPEC_SIM_ERR = 2,
    VSF_SPEC_SIM_RX = 3,
} vsf_spec_sim_event_t;

typedef enum vsf_spec_sym_len_t {
    VSF_SPEC_LEN_1 = 0x0001u,
    VSF_SPEC_LEN_FIFO = 0x0002u,
    VSF_SPEC_LEN_FIFO_PLUS1 = 0x0003u,
    VSF_SPEC_LEN_MAX = 0x0004u,
} vsf_spec_sym_len_t;

typedef enum vsf_spec_role_t {
    VSF_SPEC_ROLE_MASTER = 0,
    VSF_SPEC_ROLE_SLAVE = 1,
} vsf_spec_role_t;

typedef enum vsf_spec_pat_t {
    VSF_SPEC_PAT_DEFAULT = 0,
    VSF_SPEC_PAT_MASTER = 1,
    VSF_SPEC_PAT_SLAVE = 2,
    VSF_SPEC_PAT_INC = 3,
    VSF_SPEC_PAT_BYTE_BASE = 0x100,
} vsf_spec_pat_t;

typedef struct vsf_spec_step_t {
    uint8_t op;
    uint8_t flags;
    uint16_t arg0;
    uint32_t arg1;
} vsf_spec_step_t;

#ifndef __cplusplus
_Static_assert(sizeof(vsf_spec_step_t) == 8u, "vsf_spec_step_t must be 8 bytes");
#endif

typedef struct vsf_spec_resolved_step_t {
    uint8_t op;
    uint8_t flags;
    uint32_t arg0;
    uint32_t arg1;
} vsf_spec_resolved_step_t;

typedef struct vsf_spec_case_t {
    const char *name;
    const vsf_spec_step_t *steps;
    uint16_t step_count;
    uint16_t pool_count;
    const uint32_t *pool;
} vsf_spec_case_t;

typedef struct vsf_spec_runner_t vsf_spec_runner_t;

typedef struct vsf_spec_state_t {
    uint8_t tx_buf[VSF_SPEC_BUF_SIZE] VSF_CAL_ALIGN(16);
    uint8_t rx_buf[VSF_SPEC_BUF_SIZE] VSF_CAL_ALIGN(16);
    uint8_t rx_expect_buf[VSF_SPEC_BUF_SIZE] VSF_CAL_ALIGN(16);
    uint32_t regs[4];
    uint32_t prng_initial_seed;
    uint32_t prng_state;
    uint32_t prng_iter;
    uint32_t last_read_len;
    vsf_err_t last_err;
    volatile uint32_t cb_cnt;
    volatile uint32_t cb_mask_accum;
    volatile uint32_t evt_ring[VSF_SPEC_EVT_RING_CAP];
    volatile uint8_t evt_head;
    volatile uint8_t evt_tail;
    volatile uint8_t evt_count;
    volatile uint8_t evt_overflow;
    volatile uint32_t cb_in_flight;
    uint32_t xfer_gen;
    uint32_t active_gen;
    uint32_t tx_len;
    uint32_t rx_len;
    uint32_t actual_tx_cnt;
    uint32_t actual_rx_cnt;
    uint32_t role;
    uint32_t spi_mode;
    uint32_t clock_hz;
    uint32_t wait_ms;
    uint32_t irq_mask_enabled;
    uint64_t armed_ts_us;
    uint64_t cov_bitmap;
    vsf_test_ctx_t *runner;
    vsf_spec_runner_t *spec_runner;
    volatile uint8_t busy;
    uint8_t allow_sync_cb;
    uint8_t loopback;
    uint8_t inited;
    uint8_t enabled;
    volatile uint8_t xfer_active;
    uint8_t aux_acquired;
    uint8_t cleanup_timed_out;
    uint8_t prng_used;
    uint32_t loop_iter;
    uint8_t loop_used;
    uint8_t buf_offset;
    uint8_t rx_canary_armed;
    uint8_t custom_buf[8];
    void *user_ptr;
} vsf_spec_state_t;

typedef struct vsf_spec_ops_t {
    const char *periph_name;
    vsf_err_t (*exec_step)(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step,
                           const char **skip_reason);
    bool (*cleanup)(void *inst_ptr, vsf_spec_state_t *state, uint32_t timeout_ms);
    void (*sync_xfer_cnt)(void *inst_ptr, vsf_spec_state_t *state);
} vsf_spec_ops_t;

typedef struct vsf_spec_suite_desc_t {
    const vsf_spec_ops_t *ops;
    const vsf_spec_case_t *cases;
    uint16_t case_count;
    const char *cap_tag;
} vsf_spec_suite_desc_t;

typedef void (*vsf_spec_sim_hook_t)(const char *periph_name, void *inst_ptr, uint32_t event_type);
typedef void (*vsf_spec_peer_fn_t)(vsf_test_ctx_t *ctx, const vsf_spec_ops_t *ops, const vsf_spec_case_t *spec_case,
                                   uint16_t step_idx, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step,
                                   void *sync_target);
typedef void (*vsf_spec_sync_disarm_fn_t)(vsf_spec_state_t *state, void *sync_target);
typedef bool (*vsf_spec_validate_ext_fn_t)(const vsf_spec_step_t *steps, uint16_t step_count, const uint32_t *pool,
                                           uint16_t pool_count, void *ext_ctx, const char **err_reason);
typedef void (*vsf_spec_case_begin_fn_t)(void *ext_ctx);

struct vsf_spec_runner_t {
    const vsf_spec_ops_t *ops[VSF_SPEC_MAX_OPS];
    uint16_t ops_count;
    vsf_spec_sim_hook_t sim_hook;
    uint32_t max_wait_budget_ms;
    bool pool_locked;
    vsf_spec_state_t *state;
    vsf_spec_peer_fn_t signal_peer;
    vsf_spec_peer_fn_t wait_peer;
    vsf_spec_sync_disarm_fn_t sync_disarm;
    void *sync_target;
    vsf_spec_validate_ext_fn_t validate_ext;
    vsf_spec_case_begin_fn_t on_case_begin;
    void *ext_ctx;
};

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ PROTOTYPES ====================================*/

extern void vsf_spec_runner_init(vsf_spec_runner_t *runner, vsf_spec_state_t *state);
extern void vsf_spec_register_sim_hook(vsf_spec_runner_t *runner, vsf_spec_sim_hook_t hook);
extern bool vsf_spec_is_mock(const vsf_spec_runner_t *runner);
extern bool vsf_spec_register_ops(vsf_spec_runner_t *runner, const vsf_spec_ops_t *ops);
extern const vsf_spec_ops_t *vsf_spec_find_ops(const vsf_spec_runner_t *runner, const char *periph_name);
extern void vsf_spec_set_sync_callbacks(vsf_spec_runner_t *runner, vsf_spec_peer_fn_t signal_peer,
                                        vsf_spec_peer_fn_t wait_peer, vsf_spec_sync_disarm_fn_t sync_disarm,
                                        void *sync_target);

extern void *vsf_spec_find_inst(vsf_test_ctx_t *ctx, const char *cap_tag, uint16_t index);
extern const char *vsf_spec_op_name(uint8_t op);
extern bool vsf_spec_parse_op(const char *name, vsf_spec_op_t *op_out);
extern bool vsf_spec_validate_step(const vsf_spec_step_t *step, const uint32_t *pool, uint16_t pool_count,
                                   const char **err_reason);
extern bool vsf_spec_validate_steps(const vsf_spec_runner_t *runner, const vsf_spec_step_t *steps, uint16_t step_count,
                                    const uint32_t *pool, uint16_t pool_count, const char **err_reason);
extern bool vsf_spec_validate_case(const vsf_spec_runner_t *runner, const vsf_spec_case_t *spec_case,
                                   const char **err_reason);
extern bool vsf_spec_resolve_step(const vsf_spec_step_t *step, const uint32_t *pool, uint16_t pool_count,
                                  vsf_spec_state_t *state, vsf_spec_resolved_step_t *out);
extern void vsf_spec_run_case(vsf_spec_runner_t *runner, vsf_test_ctx_t *ctx, const vsf_spec_ops_t *ops, void *inst_ptr,
                              const vsf_spec_case_t *spec_case);
extern void vsf_spec_suite_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst_arg, const char *kv);
extern void vsf_spec_on_irq(vsf_spec_state_t *state, uint32_t event_mask, bool clear_busy);

extern bool vsf_spec_is_pool_locked(const vsf_spec_runner_t *runner);

extern uintptr_t vsf_spec_irq_lock(const vsf_test_t *eng);
extern void vsf_spec_irq_unlock(const vsf_test_t *eng, uintptr_t state);
extern void vsf_spec_wdt_feed(vsf_test_ctx_t *ctx);
extern void vsf_spec_delay_with_wdt(vsf_test_ctx_t *ctx, uint32_t ms);

extern uint32_t vsf_spec_resolve_sym_len(uint32_t raw_len, uint8_t flags, uint32_t fifo_depth, uint32_t align_size,
                                         uint32_t max_len);

extern uint32_t vsf_spec_parse_role(const char *val, uint32_t def_role);
extern uint32_t vsf_spec_parse_spi_mode(const char *val, uint32_t def_mode);
extern void vsf_spec_fill_pattern(uint8_t *buf, size_t len, const char *pat_str, uint32_t def_pat);
extern void vsf_spec_fill_pattern_u32(uint8_t *buf, size_t len, uint32_t pat);

/*============================ IMPLEMENTATION ================================*/

static inline void vsf_spec_runner_attach(vsf_spec_runner_t *runner, vsf_test_t *test)
{
    VSF_ASSERT(runner != NULL);
    VSF_ASSERT(test != NULL);
    test->user_data = runner;
}

static inline vsf_spec_runner_t *vsf_spec_runner_from_ctx(const vsf_test_ctx_t *ctx)
{
    if ((ctx != NULL) && (ctx->engine != NULL)) {
        return (vsf_spec_runner_t *)ctx->engine->user_data;
    }
    return NULL;
}

static inline vsf_err_t vsf_spec_map_fsm_rt(int32_t rt)
{
    if (rt == 0) {
        return VSF_ERR_NONE;
    }
    if (rt < 0) {
        return VSF_ERR_BUSY;
    }
    return VSF_ERR_NOT_READY;
}

#ifdef __cplusplus
}
#endif

#endif /* VSF_USE_TEST == ENABLED && VSF_TEST_CFG_SPEC_RUNNER == ENABLED */
#endif /* __VSF_SPEC_RUNNER_H__ */
