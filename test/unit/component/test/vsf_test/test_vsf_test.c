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

/*============================ INCLUDES ======================================*/

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if !defined(VSF_TEST_CFG_STANDALONE) || (VSF_TEST_CFG_STANDALONE != 1)
#include "vsf.h"
#endif
#include "component/test/vsf_test/vsf_spec_seq.h"
#include "component/test/vsf_test/vsf_test.h"
#include "component/test/vsf_test/vsf_test_perf.h"

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct mock_param_t {
    uint32_t magic;
    uint16_t channel;
    uint32_t default_baud;
} mock_param_t;

typedef struct unit_mock_env_t {
    const char *rx_input;
    size_t rx_pos;
    size_t rx_len;
    char out_buf[16384];
    size_t out_len;
    uint64_t uptime_us;
    uint32_t wdt_init_calls;
    uint32_t wdt_feed_calls;
    vsf_test_reset_reason_t reset_reason;
    vsf_test_persist_record_t persist_rec;
    bool persist_valid;
} unit_mock_env_t;

typedef struct unit_spec_dev_t {
    uint32_t init_calls;
    uint32_t fini_calls;
    uint32_t enable_calls;
    uint32_t disable_calls;
    uint32_t custom_calls;
    uint32_t custom_after_fail_calls;
    uint32_t last_arg0;
    uint32_t last_arg1;
    uint8_t fail_cleanup;
    vsf_spec_state_t *last_state;
} unit_spec_dev_t;

/*============================ PROTOTYPES ====================================*/

static int __mock_port_write(void *target, const void *buf, uint32_t len);
static int __mock_port_read_byte(void *target, uint8_t *ch_out);
static uint64_t __mock_port_uptime_us(void *target);
static void __mock_port_delay_ms(void *target, uint32_t ms);
static void __mock_port_wdt_init(void *target, uint32_t timeout_ms);
static void __mock_port_wdt_feed(void *target);
static vsf_test_reset_reason_t __mock_port_reset_reason(void *target);
static bool __mock_port_persist_load(void *target, vsf_test_persist_record_t *out);
static bool __mock_port_persist_save(void *target, const vsf_test_persist_record_t *rec);
static void __mock_port_persist_clear(void *target);
static void __mock_port_hw_config(void *target, const char *cap_tag, const void *inst, bool init);

/*============================ LOCAL VARIABLES ===============================*/

static unit_mock_env_t s_default_env;

static uint32_t s_hw_cfg_init_calls = 0u;
static uint32_t s_hw_cfg_fini_calls = 0u;
static const void *s_hw_cfg_last_init_inst = NULL;
static const void *s_hw_cfg_last_fini_inst = NULL;
static const void *s_last_run_inst = NULL;

static uint32_t s_ext_cmd_calls = 0u;
static uint32_t s_ext_overflow_calls = 0u;
static char s_ext_last_cmd[32];
static char s_ext_last_arg[64];
static void *s_ext_last_user_ptr = NULL;

static const vsf_test_port_t s_mock_port = {
    .target = &s_default_env,
    .write = __mock_port_write,
    .read_byte = __mock_port_read_byte,
    .uptime_us = __mock_port_uptime_us,
    .delay_ms = __mock_port_delay_ms,
    .wdt_init = __mock_port_wdt_init,
    .wdt_feed = __mock_port_wdt_feed,
    .reset_reason = __mock_port_reset_reason,
    .reboot = NULL,
    .persist_load = __mock_port_persist_load,
    .persist_save = __mock_port_persist_save,
    .persist_clear = __mock_port_persist_clear,
    .hw_config = __mock_port_hw_config,
    .board_profile = "board=unit-mock flash_kb=512 sram_kb=128 ram_boot=1",
};

static uint32_t s_seen_magic[8];
static uint16_t s_seen_channel[8];
static uint8_t s_seen_case_idx[8];
static int s_seen_count = 0;

static long s_last_baud = -1;
static long s_last_custom_mode = -1;
static char s_last_mode[32];
static uint32_t s_last_struct_magic = 0u;
static bool s_setup_called = false;
static bool s_teardown_called = false;

static int s_dummy_usart = 0;
static int s_dummy_usart1 = 1;
static const vsf_test_inst_t s_usart_inst = {
    .cap_tag = "hal.usart",
    .name = "usart0",
    .handle = &s_dummy_usart,
};
static const vsf_test_inst_t s_usart_inst1 = {
    .cap_tag = "hal.usart",
    .name = "usart1",
    .handle = &s_dummy_usart1,
};

static const mock_param_t s_multi_params[3] = {
    { .magic = 0x11111111u, .channel = 10u, .default_baud = 115200u },
    { .magic = 0x22222222u, .channel = 20u, .default_baud = 230400u },
    { .magic = 0x33333333u, .channel = 30u, .default_baud = 460800u },
};

static const mock_param_t s_usart_params[2] = {
    { .magic = 0xCAFE0001u, .channel = 1u, .default_baud = 115200u },
    { .magic = 0xCAFE0002u, .channel = 2u, .default_baud = 9600u },
};

static vsf_test_t s_test;

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static void __mock_reset(const char *input, bool clear_persist)
{
    s_default_env.rx_input = input;
    s_default_env.rx_pos = 0u;
    s_default_env.rx_len = (input != NULL) ? strlen(input) : 0u;
    s_default_env.out_len = 0u;
    s_default_env.out_buf[0] = '\0';
    s_default_env.uptime_us = 1000u;
    s_default_env.wdt_init_calls = 0u;
    s_default_env.wdt_feed_calls = 0u;
    s_hw_cfg_init_calls = 0u;
    s_hw_cfg_fini_calls = 0u;
    s_hw_cfg_last_init_inst = NULL;
    s_hw_cfg_last_fini_inst = NULL;
    s_last_run_inst = NULL;
    s_ext_cmd_calls = 0u;
    s_ext_overflow_calls = 0u;
    s_ext_last_cmd[0] = '\0';
    s_ext_last_arg[0] = '\0';
    s_ext_last_user_ptr = NULL;
    s_seen_count = 0;
    s_default_env.reset_reason = VSF_TEST_RESET_COLD;
    if (clear_persist) {
        memset(&s_default_env.persist_rec, 0, sizeof(s_default_env.persist_rec));
        s_default_env.persist_valid = false;
    }
}

static int __mock_port_write(void *target, const void *buf, uint32_t len)
{
    if ((target == NULL) || (buf == NULL) || (len == 0u)) {
        return 0;
    }
    unit_mock_env_t *env = (unit_mock_env_t *)target;
    size_t avail = sizeof(env->out_buf) - 1u - env->out_len;
    size_t copy_len = ((size_t)len < avail) ? (size_t)len : avail;
    if (copy_len > 0u) {
        memcpy(env->out_buf + env->out_len, buf, copy_len);
        env->out_len += copy_len;
        env->out_buf[env->out_len] = '\0';
    }
    return (int)len;
}

static int __mock_port_read_byte(void *target, uint8_t *ch_out)
{
    unit_mock_env_t *env = (unit_mock_env_t *)target;
    if ((env == NULL) || (ch_out == NULL) || (env->rx_input == NULL) || (env->rx_pos >= env->rx_len)) {
        return -1;
    }
    *ch_out = (uint8_t)env->rx_input[env->rx_pos++];
    return 1;
}

static uint64_t __mock_port_uptime_us(void *target)
{
    unit_mock_env_t *env = (unit_mock_env_t *)target;
    env->uptime_us += 250u;
    return env->uptime_us;
}

static void __mock_port_delay_ms(void *target, uint32_t ms)
{
    unit_mock_env_t *env = (unit_mock_env_t *)target;
    env->uptime_us += (uint64_t)ms * 1000ULL;
}

static void __mock_port_wdt_init(void *target, uint32_t timeout_ms)
{
    VSF_UNUSED_PARAM(timeout_ms);
    ((unit_mock_env_t *)target)->wdt_init_calls++;
}

static void __mock_port_wdt_feed(void *target)
{
    ((unit_mock_env_t *)target)->wdt_feed_calls++;
}

static vsf_test_reset_reason_t __mock_port_reset_reason(void *target)
{
    return ((unit_mock_env_t *)target)->reset_reason;
}

static bool __mock_port_persist_load(void *target, vsf_test_persist_record_t *out)
{
    unit_mock_env_t *env = (unit_mock_env_t *)target;
    if ((env == NULL) || !env->persist_valid || (out == NULL)) {
        return false;
    }
    *out = env->persist_rec;
    return true;
}

static bool __mock_port_persist_save(void *target, const vsf_test_persist_record_t *rec)
{
    unit_mock_env_t *env = (unit_mock_env_t *)target;
    if ((env == NULL) || (rec == NULL)) {
        return false;
    }
    env->persist_rec = *rec;
    env->persist_valid = true;
    return true;
}

static void __mock_port_persist_clear(void *target)
{
    unit_mock_env_t *env = (unit_mock_env_t *)target;
    memset(&env->persist_rec, 0, sizeof(env->persist_rec));
    env->persist_valid = false;
}

static void __mock_port_hw_config(void *target, const char *cap_tag, const void *inst, bool init)
{
    VSF_UNUSED_PARAM(target);
    VSF_UNUSED_PARAM(cap_tag);
    if (init) {
        s_hw_cfg_init_calls++;
        s_hw_cfg_last_init_inst = inst;
    } else {
        s_hw_cfg_fini_calls++;
        s_hw_cfg_last_fini_inst = inst;
    }
}

static bool __mock_ext_cmd_fn(vsf_test_t *eng, const char *cmd, char *args, void *user_ptr)
{
    VSF_UNUSED_PARAM(eng);
    s_ext_cmd_calls++;
    s_ext_last_user_ptr = user_ptr;
    snprintf(s_ext_last_cmd, sizeof(s_ext_last_cmd), "%s", (cmd != NULL) ? cmd : "");
    snprintf(s_ext_last_arg, sizeof(s_ext_last_arg), "%s", (args != NULL) ? args : "");
    return strcmp(cmd, "custom_sub") == 0;
}

static void __mock_ext_overflow_fn(vsf_test_t *eng, void *user_ptr)
{
    VSF_UNUSED_PARAM(eng);
    s_ext_overflow_calls++;
    s_ext_last_user_ptr = user_ptr;
}

static uint32_t __test_crc32(const void *data, size_t len)
{
    const uint8_t *bytes = (const uint8_t *)data;
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0u; i < len; i++) {
        crc ^= bytes[i];
        for (uint8_t b = 0u; b < 8u; b++) {
            uint32_t mask = (uint32_t)(-(int32_t)(crc & 1u));
            crc = (crc >> 1u) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

static void __multi_case_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);
    const mock_param_t *p = (const mock_param_t *)runner->params;
    assert(p != NULL);
    assert(s_seen_count < 8);
    s_seen_case_idx[s_seen_count] = (uint8_t)case_idx;
    s_seen_magic[s_seen_count] = p->magic;
    s_seen_channel[s_seen_count] = p->channel;
    s_seen_count++;
}

static const vsf_test_suite_t s_multi_suite = {
    .name = "multi_case",
    .tags = "unit,multi",
    .cap_req = NULL,
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = 3u,
    .params_stride = sizeof(mock_param_t),
    .params_table = s_multi_params,
    .run_fn = __multi_case_run,
};

static bool __usart_setup(vsf_test_ctx_t *runner, const void *inst)
{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(inst);
    s_setup_called = true;
    return true;
}

static void __usart_teardown(vsf_test_ctx_t *runner, const void *inst)
{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(inst);
    s_teardown_called = true;
}

static void __usart_kv_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(kv);
    s_last_run_inst = inst;

    const mock_param_t *p = (const mock_param_t *)runner->params;
    assert(p != NULL);
    s_last_struct_magic = p->magic;
    s_last_baud = vsf_test_param_get_int("baudrate", (long)p->default_baud);
    s_last_custom_mode = vsf_test_param_get_int("custom_mode", 0x55L);
    const char *m = vsf_test_param_get("mode", "");
    snprintf(s_last_mode, sizeof(s_last_mode), "%s", m);

    VSF_TEST_STEP("kv_parsed", "baud=%ld", s_last_baud);
    VSF_TEST_METRIC("baud", "%ld", s_last_baud);

    if (vsf_test_param_get_int("force_fail", 0) == 1) {
        VSF_TEST_ASSERT_EQ(1, 2);
    }
    if (vsf_test_param_get_int("force_skip", 0) == 1) {
        VSF_TEST_SKIP("no_loopback");
    }
}

static const vsf_test_suite_t s_usart_tx_suite = {
    .name = "usart_tx",
    .tags = "hal,usart",
    .cap_req = "hal.usart",
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = 2u,
    .params_stride = sizeof(mock_param_t),
    .params_table = s_usart_params,
    .setup = __usart_setup,
    .run_fn = __usart_kv_run,
    .teardown = __usart_teardown,
};

static void __assert_suite_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        uint8_t a[4] = { 1u, 2u, 3u, 4u };
        uint8_t b[4] = { 1u, 2u, 3u, 4u };
        VSF_TEST_ASSERT(true);
        VSF_TEST_ASSERT_EQ(42, 42);
        VSF_TEST_ASSERT_NE(42, 43);
        VSF_TEST_ASSERT_HEX_EQ(0xA5u, 0xA5u);
        VSF_TEST_ASSERT_RANGE(50, 0, 100);
        VSF_TEST_ASSERT_MEM_EQ(a, b, sizeof(a));
        VSF_TEST_ASSERT_ERR_NONE(VSF_ERR_NONE);
    } else if (case_idx == 1u) {
        VSF_TEST_SKIP("missing_fixture");
    } else {
        uint8_t a[4] = { 1u, 2u, 3u, 4u };
        uint8_t b[4] = { 1u, 2u, 9u, 4u };
        VSF_TEST_ASSERT_MEM_EQ(a, b, sizeof(a));
    }
}

static const vsf_test_suite_t s_assert_suite = {
    .name = "assert_check",
    .tags = "unit,assert",
    .cap_req = NULL,
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = 3u,
    .run_fn = __assert_suite_run,
};

static void __register_test_suites(vsf_test_t *eng)
{
    assert(vsf_test_register_suite(eng, &s_multi_suite));
    assert(vsf_test_register_suite(eng, &s_usart_tx_suite));
    assert(vsf_test_register_suite(eng, &s_assert_suite));
    assert(vsf_test_register_inst(eng, &s_usart_inst));
}

static void __test_multi_case_stride(void)
{
    __mock_reset(NULL, true);
    vsf_test_init(&s_test, &s_mock_port);
    __register_test_suites(&s_test);

    assert(s_default_env.wdt_init_calls == 1u);
    assert(s_test.suite_count >= 3u);

    s_seen_count = 0;
    for (uint16_t i = 0u; i < 3u; i++) {
        vsf_test_result_t r = vsf_test_run_suite_case(&s_test, &s_multi_suite, i, NULL, NULL);
        assert(r == VSF_TEST_RESULT_PASS);
    }
    assert(s_seen_count == 3);
    assert((s_seen_case_idx[0] == 0u) && (s_seen_magic[0] == 0x11111111u) && (s_seen_channel[0] == 10u));
    assert((s_seen_case_idx[1] == 1u) && (s_seen_magic[1] == 0x22222222u) && (s_seen_channel[1] == 20u));
    assert((s_seen_case_idx[2] == 2u) && (s_seen_magic[2] == 0x33333333u) && (s_seen_channel[2] == 30u));

    s_seen_count = 0;
    vsf_test_run_summary_t sum = { 0 };
    vsf_test_run_suite(&s_test, &s_multi_suite, NULL, &sum);
    assert((sum.total == 3u) && (sum.pass == 3u) && (sum.fail == 0u) && (sum.skip == 0u));
    assert(s_seen_count == 3);
}

static void __test_suite_config_and_kv_merge(void)
{
    __mock_reset(NULL, true);
    vsf_test_init(&s_test, &s_mock_port);
    __register_test_suites(&s_test);

    vsf_test_config_suite(&s_test, "usart_tx", "baudrate=115200,mode=7e1");
    assert(s_test.suite_config_count == 1u);
    assert(strcmp(vsf_test_get_suite_config(&s_test, "usart_tx"), "baudrate=115200,mode=7e1") == 0);
    assert(strcmp(vsf_test_get_suite_config(&s_test, "usart_tx_2"), "") == 0);

    vsf_test_config_suite(&s_test, "usart_tx", "baudrate=2000000,mode=8n1");
    assert(s_test.suite_config_count == 1u);
    assert(strcmp(vsf_test_get_suite_config(&s_test, "usart_tx"), "baudrate=2000000,mode=8n1") == 0);

    vsf_test_result_t r = vsf_test_run_suite_case(&s_test, &s_usart_tx_suite, 1u, &s_usart_inst, NULL);
    assert(r == VSF_TEST_RESULT_PASS);
    assert(s_last_struct_magic == 0xCAFE0002u);
    assert(s_last_baud == 2000000L);
    assert(strcmp(s_last_mode, "8n1") == 0);
    assert(s_last_custom_mode == 0x55L);
    assert(strstr(s_default_env.out_buf, "@VT STEP suite=usart_tx case=1 name=kv_parsed baud=2000000") != NULL);
    assert(strstr(s_default_env.out_buf, "@VT METRIC suite=usart_tx case=1 key=baud val=2000000") != NULL);

    r = vsf_test_run_suite_case(&s_test, &s_usart_tx_suite, 0u, &s_usart_inst, "baudrate=921600,custom_mode=0x10");
    assert(r == VSF_TEST_RESULT_PASS);
    assert(s_last_struct_magic == 0xCAFE0001u);
    assert(s_last_baud == 921600L);
    assert(strcmp(s_last_mode, "8n1") == 0);
    assert(s_last_custom_mode == 0x10L);
}

static void __test_assertions_and_skip(void)
{
    __mock_reset(NULL, true);
    vsf_test_init(&s_test, &s_mock_port);
    __register_test_suites(&s_test);

    vsf_test_run_summary_t sum = { 0 };
    vsf_test_run_filter(&s_test, "assert_check", NULL, &sum);
    assert(sum.total == 3u);
    assert(sum.pass == 1u);
    assert(sum.skip == 1u);
    assert(sum.fail == 1u);
    assert(strstr(s_default_env.out_buf, "@VT PASS suite=assert_check case=0") != NULL);
    assert(strstr(s_default_env.out_buf, "@VT SKIP suite=assert_check case=1") != NULL);
    assert(strstr(s_default_env.out_buf, "reason=missing_fixture") != NULL);
    assert(strstr(s_default_env.out_buf, "@VT ASSERT_FAIL suite=assert_check case=2") != NULL);
    assert(strstr(s_default_env.out_buf, "@VT FAIL suite=assert_check case=2") != NULL);
    assert(strstr(s_default_env.out_buf, "@VT DONE total=3 pass=1 fail=1 skip=1 fault=0") != NULL);
}

static void __test_shell_and_cli_protocol(void)
{
    const char *script =
        "vt info\n"
        "vt list tag:hal\n"
        "vt cases usart_tx\n"
        "vt config usart_tx baudrate=2000000,mode=8n1\n"
        "vt run usart_tx#1 baudrate=460800\n"
        "vt run usart_tx#0 force_fail=1\n";

    __mock_reset(script, true);
    vsf_test_init(&s_test, &s_mock_port);
    __register_test_suites(&s_test);
    s_setup_called = false;
    s_teardown_called = false;

    vsf_test_start(&s_test);

    assert(strstr(s_default_env.out_buf, "@VT READY abi=1") != NULL);
    assert(strstr(s_default_env.out_buf, "@VT INFO arch=") != NULL);
    assert(strstr(s_default_env.out_buf, "board=unit-mock") != NULL);
    assert(strstr(s_default_env.out_buf, "@VT SUITE idx=") != NULL);
    assert(strstr(s_default_env.out_buf, "name=usart_tx") != NULL);
    assert(strstr(s_default_env.out_buf, "@VT CASE suite=usart_tx case=1") != NULL);
    assert(strstr(s_default_env.out_buf, "@VT PASS suite=usart_tx case=1") != NULL);
    assert(strstr(s_default_env.out_buf, "@VT FAIL suite=usart_tx case=0") != NULL);
    assert(s_hw_cfg_init_calls == 2u);
    assert(s_hw_cfg_fini_calls == 2u);
    assert(s_default_env.wdt_feed_calls > 0u);
    assert(s_setup_called && s_teardown_called);
    assert(strstr(s_default_env.out_buf, "@VT METRIC suite=usart_tx case=1 key=baud val=460800") != NULL);
    assert(s_last_baud == 2000000L);

    __mock_reset(NULL, true);
    vsf_test_init(&s_test, &s_mock_port);
    __register_test_suites(&s_test);

    char arg0[] = "test_vsf_test";
    char arg_info[] = "--info";
    char arg_list[] = "--list";
    char arg_tag[] = "tag:multi";
    char arg_run[] = "--run";
    char arg_filter[] = "multi_case";
    char arg_role[] = "--role";
    char arg_role_val[] = "host";
    char *argv_ok[] = { arg0, arg_info, arg_list, arg_tag, arg_run, arg_filter, arg_role, arg_role_val };
    int rc = vsf_test_cli_run(&s_test, (int)dimof(argv_ok), argv_ok);
    assert(rc == 0);
    assert(strstr(s_default_env.out_buf, "@VT INFO") != NULL);
    assert(strstr(s_default_env.out_buf, "@VT SUITE") != NULL);
    assert(strstr(s_default_env.out_buf, "@VT DONE total=3 pass=3 fail=0 skip=0 fault=0") != NULL);

    __mock_reset(NULL, true);
    vsf_test_init(&s_test, &s_mock_port);
    __register_test_suites(&s_test);
    char arg_fail_filter[] = "assert_check#2";
    char *argv_fail[] = { arg0, arg_run, arg_fail_filter };
    rc = vsf_test_cli_run(&s_test, (int)dimof(argv_fail), argv_fail);
    assert(rc == 1);
    assert(strstr(s_default_env.out_buf, "@VT FAIL suite=assert_check case=2") != NULL);
}

static void __test_wdt_persist_fault_slot(void)
{
    __mock_reset(NULL, true);
    s_default_env.reset_reason = VSF_TEST_RESET_WDT;
    memset(&s_default_env.persist_rec, 0, sizeof(s_default_env.persist_rec));
    s_default_env.persist_rec.magic = VSF_TEST_PERSIST_MAGIC;
    s_default_env.persist_rec.version = VSF_TEST_PERSIST_VERSION;
    s_default_env.persist_rec.case_idx = 1u;
    s_default_env.persist_rec.seq = 7u;
    s_default_env.persist_rec.in_progress = 1u;
    snprintf(s_default_env.persist_rec.suite_name, sizeof(s_default_env.persist_rec.suite_name), "%s", "multi_case");
    snprintf(s_default_env.persist_rec.detail, sizeof(s_default_env.persist_rec.detail), "%s", "wdt_timeout");
    s_default_env.persist_rec.crc32 = __test_crc32(&s_default_env.persist_rec, offsetof(vsf_test_persist_record_t, crc32));
    s_default_env.persist_valid = true;

    vsf_test_init(&s_test, &s_mock_port);
    __register_test_suites(&s_test);

    assert(vsf_test_fault_check(&s_test));
    assert(vsf_test_is_faulted(&s_test, "multi_case", 1u));
    assert(!vsf_test_is_faulted(&s_test, "multi_case", 0u));
    assert(s_default_env.persist_rec.in_progress == 0u);
    assert(strstr(s_default_env.out_buf, "@VT FAULT suite=multi_case case=1 reason=wdt detail=wdt_timeout") != NULL);

    vsf_test_run_summary_t sum = { 0 };
    vsf_test_run_filter(&s_test, "multi_case", NULL, &sum);
    assert(sum.total == 3u);
    assert(sum.pass == 2u);
    assert(sum.fault == 1u);
    assert(strstr(s_default_env.out_buf, "@VT SKIP suite=multi_case case=1 dur_us=0 reason=prior_fault") != NULL);
}

static void __test_capacity_rejections_and_ext_hook(void)
{
    static char long_line_script[640];
    static char overlong_280[290];
    static char overlong_val_80[88];
    static char long_suite[60];
    int ext_cookie = 0x5A;

    memset(overlong_280, 'a', 280u);
    overlong_280[280] = '\0';
    memset(overlong_val_80, 'b', 80u);
    overlong_val_80[80] = '\0';
    memset(long_suite, 's', 56u);
    long_suite[56] = '\0';

    snprintf(long_line_script, sizeof(long_line_script),
             "vt config usart_tx baudrate=4800\n"
             "vt custom_sub arg1=2\n"
             "vt seq add %s\n"
             "vt run usart_tx#0\n",
             overlong_280);

    __mock_reset(long_line_script, true);
    vsf_test_init(&s_test, &s_mock_port);
    __register_test_suites(&s_test);
    vsf_test_shell_set_ext_handler(&s_test, __mock_ext_cmd_fn, __mock_ext_overflow_fn, &ext_cookie);

    vsf_test_start(&s_test);
    assert(s_ext_overflow_calls == 1u);
    assert(s_ext_cmd_calls == 1u);
    assert(s_ext_last_user_ptr == &ext_cookie);
    assert(strcmp(s_ext_last_cmd, "custom_sub") == 0);
    assert(strcmp(s_ext_last_arg, "arg1=2") == 0);
    assert(strstr(s_default_env.out_buf, "ERROR: line overflow") != NULL);
    /* Valid command after overflow line must still run with baudrate=4800. */
    assert(strstr(s_default_env.out_buf, "@VT PASS suite=usart_tx case=0") != NULL);
    assert(s_last_baud == 4800L);

    /* Reject overlong suite config / KV value and preserve previous valid config. */
    __mock_reset(NULL, true);
    vsf_test_init(&s_test, &s_mock_port);
    __register_test_suites(&s_test);
    assert(vsf_test_config_suite(&s_test, "usart_tx", "baudrate=115200"));
    assert(!vsf_test_config_suite(&s_test, long_suite, "baudrate=9600"));
    char cfg_over_128[140];
    memset(cfg_over_128, 'x', 136u);
    cfg_over_128[136] = '\0';
    assert(!vsf_test_config_suite(&s_test, "usart_tx", cfg_over_128));
    char kv_over_64[96];
    snprintf(kv_over_64, sizeof(kv_over_64), "mode=%s", overlong_val_80);
    assert(!vsf_test_config_suite(&s_test, "usart_tx", kv_over_64));
    assert(strcmp(vsf_test_get_suite_config(&s_test, "usart_tx"), "baudrate=115200") == 0);

    /* Reject overlong KV passed to vsf_test_run_filter without silent truncation. */
    s_last_baud = -1;
    vsf_test_run_summary_t sum = { 0 };
    vsf_test_run_filter(&s_test, "usart_tx", overlong_280, &sum);
    assert((sum.fail == sum.total) && (sum.total > 0u));
    assert(s_last_baud == -1);
    assert(strstr(s_default_env.out_buf, "ERROR: kv overflow") != NULL);
    assert(strstr(s_default_env.out_buf, "reason=kv_overflow") != NULL);

    /* Reject overlong CLI args instead of silent truncation. */
    char arg0[] = "test_vsf_test";
    char arg_run[] = "--run";
    char arg_role[] = "--role";
    char *argv_bad_run[] = { arg0, arg_run, overlong_280 };
    assert(vsf_test_cli_run(&s_test, (int)dimof(argv_bad_run), argv_bad_run) == 2);
    char *argv_bad_role[] = { arg0, arg_role, overlong_val_80 };
    assert(vsf_test_cli_run(&s_test, (int)dimof(argv_bad_role), argv_bad_role) == 2);
}

static void __test_inst_selection_before_hw_config(void)
{
    const char *script = "vt run usart_tx#0 inst=usart1\n";
    __mock_reset(script, true);
    vsf_test_init(&s_test, &s_mock_port);
    __register_test_suites(&s_test);
    assert(vsf_test_register_inst(&s_test, &s_usart_inst1));

    vsf_test_start(&s_test);
    assert(strstr(s_default_env.out_buf, "@VT PASS suite=usart_tx case=0") != NULL);
    assert(s_hw_cfg_last_init_inst == &s_usart_inst1);
    assert(s_hw_cfg_last_fini_inst == &s_usart_inst1);
    assert(s_last_run_inst == &s_usart_inst1);
}

static void __test_fault_clear_shell_command(void)
{
    const char *script_clear = "vt fault-clear\n";
    __mock_reset(script_clear, true);
    s_default_env.reset_reason = VSF_TEST_RESET_WDT;
    memset(&s_default_env.persist_rec, 0, sizeof(s_default_env.persist_rec));
    s_default_env.persist_rec.magic = VSF_TEST_PERSIST_MAGIC;
    s_default_env.persist_rec.version = VSF_TEST_PERSIST_VERSION;
    s_default_env.persist_rec.case_idx = 1u;
    s_default_env.persist_rec.seq = 9u;
    s_default_env.persist_rec.in_progress = 1u;
    snprintf(s_default_env.persist_rec.suite_name, sizeof(s_default_env.persist_rec.suite_name), "%s", "multi_case");
    snprintf(s_default_env.persist_rec.detail, sizeof(s_default_env.persist_rec.detail), "%s", "wdt_timeout");
    s_default_env.persist_rec.crc32 = __test_crc32(&s_default_env.persist_rec, offsetof(vsf_test_persist_record_t, crc32));
    s_default_env.persist_valid = true;

    vsf_test_init(&s_test, &s_mock_port);
    __register_test_suites(&s_test);
    vsf_test_start(&s_test);

    assert(!s_default_env.persist_valid);
    assert(!vsf_test_is_faulted(&s_test, "multi_case", 1u));
    assert(strstr(s_default_env.out_buf, "@VT INFO fault=cleared") != NULL);

    /* Case 1 must now execute cleanly instead of skipping as prior_fault. */
    __mock_reset("vt run multi_case#1\n", false);
    vsf_test_start(&s_test);
    assert(strstr(s_default_env.out_buf, "@VT PASS suite=multi_case case=1") != NULL);
    assert(s_default_env.persist_rec.in_progress == 0u);
}

static vsf_err_t __unit_spec_exec(void *inst_ptr, vsf_spec_state_t *state, const vsf_spec_resolved_step_t *step,
                                  const char **skip_reason)
{
    VSF_UNUSED_PARAM(skip_reason);
    unit_spec_dev_t *dev = (unit_spec_dev_t *)inst_ptr;
    assert(dev != NULL);
    dev->last_state = state;
    switch (step->op) {
    case VSF_SPEC_OP_INIT:
        dev->init_calls++;
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_FINI:
        dev->fini_calls++;
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_ENABLE:
        dev->enable_calls++;
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_DISABLE:
    case VSF_SPEC_OP_DISABLE_ONCE:
        if (dev->fail_cleanup != 0u) {
            return VSF_ERR_BUSY;
        }
        dev->disable_calls++;
        return VSF_ERR_NONE;
    case VSF_SPEC_OP_CUSTOM:
        dev->custom_calls++;
        dev->last_arg0 = step->arg0;
        dev->last_arg1 = step->arg1;
        if (step->arg0 == 77u) {
            dev->custom_after_fail_calls++;
        }
        return (step->arg0 == 99u) ? VSF_ERR_FAIL : VSF_ERR_NONE;
    default:
        return VSF_ERR_NONE;
    }
}

static bool __unit_spec_cleanup(void *inst_ptr, vsf_spec_state_t *state, uint32_t timeout_ms)
{
    VSF_UNUSED_PARAM(state);
    VSF_UNUSED_PARAM(timeout_ms);
    unit_spec_dev_t *dev = (unit_spec_dev_t *)inst_ptr;
    if ((dev != NULL) && (dev->fail_cleanup != 0u)) {
        return false;
    }
    return true;
}

static const vsf_spec_ops_t s_unit_spec_ops = {
    .periph_name = "unit_periph",
    .exec_step = __unit_spec_exec,
    .cleanup = __unit_spec_cleanup,
};

static void __ctx_isolation_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);
    long tag = vsf_test_param_get_int_ctx(ctx, "tag", -1L);
    VSF_TEST_ASSERT_CTX(ctx, tag > 0L);
    if (ctx->finished) {
        return;
    }
    if (tag == 999L) {
        VSF_TEST_ASSERT_EQ_CTX(ctx, tag, 1L);
    }
}

static const vsf_test_suite_t s_ctx_iso_suite_a = {
    .name = "iso_a",
    .tags = "unit,iso",
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .run_fn = __ctx_isolation_run,
};

static const vsf_test_suite_t s_ctx_iso_suite_b = {
    .name = "iso_b",
    .tags = "unit,iso",
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .run_fn = __ctx_isolation_run,
};

static void __test_port_stdio_instances(void)
{
    vsf_test_port_stdio_t stdio_a;
    vsf_test_port_stdio_t stdio_b;
    vsf_test_persist_record_t rec_a;
    vsf_test_persist_record_t rec_b;
    vsf_test_persist_record_t out;

    memset(&rec_a, 0, sizeof(rec_a));
    memset(&rec_b, 0, sizeof(rec_b));
    vsf_test_port_stdio_init(&stdio_a);
    vsf_test_port_stdio_init(&stdio_b);
    vsf_test_port_stdio_set_persist_buf(&stdio_a, &rec_a);
    vsf_test_port_stdio_set_persist_buf(&stdio_b, &rec_b);
    vsf_test_port_stdio_set_reset_reason(&stdio_a, VSF_TEST_RESET_WDT);
    vsf_test_port_stdio_set_reset_reason(&stdio_b, VSF_TEST_RESET_COLD);

    assert(stdio_a.port.target == &stdio_a);
    assert(stdio_b.port.target == &stdio_b);
    assert(stdio_a.port.reset_reason(stdio_a.port.target) == VSF_TEST_RESET_WDT);
    assert(stdio_b.port.reset_reason(stdio_b.port.target) == VSF_TEST_RESET_COLD);

    uint64_t t0 = stdio_a.port.uptime_us(stdio_a.port.target);
    stdio_a.port.delay_ms(stdio_a.port.target, 2u);
    uint64_t t1 = stdio_a.port.uptime_us(stdio_a.port.target);
    assert(t1 >= t0);

    rec_a.magic = VSF_TEST_PERSIST_MAGIC;
    rec_a.seq = 11u;
    assert(stdio_a.port.persist_load(stdio_a.port.target, &out));
    assert((out.magic == VSF_TEST_PERSIST_MAGIC) && (out.seq == 11u));
    assert(stdio_b.port.persist_load(stdio_b.port.target, &out));
    assert((out.magic == 0u) && (out.seq == 0u));

    vsf_test_persist_record_t new_b = { .magic = VSF_TEST_PERSIST_MAGIC, .seq = 22u };
    assert(stdio_b.port.persist_save(stdio_b.port.target, &new_b));
    assert(rec_b.seq == 22u);
    assert(rec_a.seq == 11u);
    stdio_a.port.persist_clear(stdio_a.port.target);
    assert(rec_a.magic == 0u);
    assert(rec_b.seq == 22u);
}

static void __test_multi_instance_isolation(void)
{
    unit_mock_env_t env_a;
    unit_mock_env_t env_b;
    memset(&env_a, 0, sizeof(env_a));
    memset(&env_b, 0, sizeof(env_b));

    vsf_test_port_t port_a = s_mock_port;
    vsf_test_port_t port_b = s_mock_port;
    port_a.target = &env_a;
    port_b.target = &env_b;

    vsf_test_t eng_a;
    vsf_test_t eng_b;
    vsf_test_init(&eng_a, &port_a);
    vsf_test_init(&eng_b, &port_b);
    assert(vsf_test_register_suite(&eng_a, &s_ctx_iso_suite_a));
    assert(vsf_test_register_suite(&eng_b, &s_ctx_iso_suite_b));
    assert(vsf_test_config_suite(&eng_a, "iso_a", "tag=10"));
    assert(vsf_test_config_suite(&eng_b, "iso_b", "tag=999"));

    unit_spec_dev_t dev_a = { 0 };
    unit_spec_dev_t dev_b = { 0 };
    const vsf_test_inst_t inst_a = { .cap_tag = "hal.unit_periph", .name = "unit_a", .handle = &dev_a };
    const vsf_test_inst_t inst_b = { .cap_tag = "hal.unit_periph", .name = "unit_b", .handle = &dev_b };
    assert(vsf_test_register_inst(&eng_a, &inst_a));
    assert(vsf_test_register_inst(&eng_b, &inst_b));

    vsf_spec_state_t state_a;
    vsf_spec_state_t state_b;
    vsf_spec_runner_t run_a;
    vsf_spec_runner_t run_b;
    vsf_spec_runner_init(&run_a, &state_a);
    vsf_spec_runner_init(&run_b, &state_b);
    assert(vsf_spec_register_ops(&run_a, &s_unit_spec_ops));
    assert(vsf_spec_register_ops(&run_b, &s_unit_spec_ops));

    vsf_spec_seq_t seq_a;
    vsf_spec_seq_t seq_b;
    vsf_spec_seq_mount(&seq_a, &eng_a, &run_a);
    vsf_spec_seq_mount(&seq_b, &eng_b, &run_b);

    static const vsf_spec_step_t steps_a[] = {
        VSF_SPEC_STEP_INIT(0u),
        VSF_SPEC_STEP_CUSTOM(11u, 22u),
        VSF_SPEC_STEP_FINI(),
    };
    static const uint32_t pool_b[] = { 101u, 202u };
    static const vsf_spec_step_t steps_b[] = {
        VSF_SPEC_STEP_INIT(0u),
        VSF_SPEC_STEP_RAW(VSF_SPEC_OP_CUSTOM, VSF_SPEC_FLAG_ARG0_POOL | VSF_SPEC_FLAG_ARG1_POOL, 0u, 1u),
        VSF_SPEC_STEP_FINI(),
    };
    uint16_t crc_a = vsf_spec_seq_calc_payload_crc16(steps_a, (uint16_t)dimof(steps_a), NULL, 0u);
    uint16_t crc_b = vsf_spec_seq_calc_payload_crc16(steps_b, (uint16_t)dimof(steps_b), pool_b,
                                                     (uint16_t)dimof(pool_b));

    /* Half-load seq_a into LOADING state without running. */
    char script_a1[256];
    snprintf(script_a1, sizeof(script_a1),
             "vt seq begin unit_periph unit_a 3 0x%04X\n"
             "vt seq add INIT:0:0\n",
             (unsigned)crc_a);
    env_a.rx_input = script_a1;
    env_a.rx_pos = 0u;
    env_a.rx_len = strlen(script_a1);
    vsf_test_start(&eng_a);
    assert(vsf_spec_seq_get_state(&seq_a) == VSF_SPEC_SEQ_STATE_LOADING);
    assert(vsf_spec_seq_get_state(&seq_b) == VSF_SPEC_SEQ_STATE_IDLE);
    assert(dev_a.init_calls == 0u);

    /* Run complete session on seq_b + trigger failure on eng_b. */
    char script_b[512];
    snprintf(script_b, sizeof(script_b),
             "vt seq begin unit_periph unit_b 3 0x%04X\n"
             "vt seq pool 101 202\n"
             "vt seq add INIT:0:0 CUSTOM:@p0:@p1 FINI:0:0\n"
             "vt seq run\n"
             "vt run iso_b#0\n",
             (unsigned)crc_b);
    env_b.rx_input = script_b;
    env_b.rx_pos = 0u;
    env_b.rx_len = strlen(script_b);
    vsf_test_start(&eng_b);
    assert(vsf_spec_seq_get_state(&seq_b) == VSF_SPEC_SEQ_STATE_IDLE);
    assert(vsf_spec_seq_get_state(&seq_a) == VSF_SPEC_SEQ_STATE_LOADING);
    assert((dev_b.init_calls == 1u) && (dev_b.fini_calls == 1u));
    assert((dev_b.last_arg0 == 101u) && (dev_b.last_arg1 == 202u));
    assert(strstr(env_b.out_buf, "@VT FAIL suite=iso_b case=0") != NULL);

    /* Finish loading & running seq_a on eng_a; eng_a's iso_a must pass cleanly. */
    const char *script_a2 = "vt seq add CUSTOM:11:22 FINI:0:0\nvt seq run\nvt run iso_a#0\n";
    env_a.rx_input = script_a2;
    env_a.rx_pos = 0u;
    env_a.rx_len = strlen(script_a2);
    vsf_test_start(&eng_a);
    assert(vsf_spec_seq_get_state(&seq_a) == VSF_SPEC_SEQ_STATE_IDLE);
    assert((dev_a.init_calls == 1u) && (dev_a.fini_calls == 1u));
    assert((dev_a.last_arg0 == 11u) && (dev_a.last_arg1 == 22u));
    assert(strstr(env_a.out_buf, "@VT PASS suite=seq case=0") != NULL);
    assert(strstr(env_a.out_buf, "@VT PASS suite=iso_a case=0") != NULL);
}

static void __test_spec_seq_lifecycle_crc_and_overflow(void)
{
    unit_mock_env_t env;
    memset(&env, 0, sizeof(env));
    vsf_test_port_t port = s_mock_port;
    port.target = &env;

    vsf_test_t eng;
    vsf_test_init(&eng, &port);
    unit_spec_dev_t dev = { 0 };
    const vsf_test_inst_t inst = { .cap_tag = "hal.unit_periph", .name = "u0", .handle = &dev };
    assert(vsf_test_register_inst(&eng, &inst));

    vsf_spec_state_t state;
    vsf_spec_runner_t runner;
    vsf_spec_seq_t seq;
    vsf_spec_runner_init(&runner, &state);
    assert(vsf_spec_register_ops(&runner, &s_unit_spec_ops));
    vsf_spec_seq_mount(&seq, &eng, &runner);

    /* 1. Full begin -> pool -> add -> run with loop & PRNG + bad CRC rejection + overflow lock -> abort -> recover. */
    static const uint32_t pool_words[] = { 8u, 16u, 4u };
    static const vsf_spec_step_t steps_ok[] = {
        VSF_SPEC_STEP_INIT(0u),
        VSF_SPEC_STEP_SET_SEED(0x13572468u),
        VSF_SPEC_STEP_RAND_RANGE(1u, 0u),
        VSF_SPEC_STEP_LOOP_BEGIN(3u),
        VSF_SPEC_STEP_RAW(VSF_SPEC_OP_CUSTOM, VSF_SPEC_FLAG_ARG0_REG | VSF_SPEC_FLAG_ARG1_REG, 1u, 1u),
        VSF_SPEC_STEP_LOOP_END(),
        VSF_SPEC_STEP_FINI(),
    };
    uint16_t crc_ok = vsf_spec_seq_calc_payload_crc16(steps_ok, (uint16_t)dimof(steps_ok), pool_words,
                                                      (uint16_t)dimof(pool_words));

    static const vsf_spec_step_t steps_two[] = { VSF_SPEC_STEP_INIT(0u), VSF_SPEC_STEP_FINI() };
    uint16_t crc_two = vsf_spec_seq_calc_payload_crc16(steps_two, (uint16_t)dimof(steps_two), NULL, 0u);
    uint16_t crc_bad = (uint16_t)(crc_two ^ 0x00FFu);

    static char overlong_line[280];
    memset(overlong_line, 'z', 270u);
    overlong_line[270] = '\0';

    static char script[2048];
    snprintf(script, sizeof(script),
             "vt seq begin unit_periph u0 7 0x%04X\n"
             "vt seq pool 8 16 4\n"
             "vt seq add INIT:0:0 SET_SEED:0:0x13572468 RAND_RANGE:1:@p0\n"
             "vt seq pool 99\n"
             "vt seq add LOOP_BEGIN:3:0 CUSTOM:@r1:@r1 LOOP_END:0:0 FINI:0:0\n"
             "vt seq pool 100\n"
             "vt seq run\n"
             "vt seq begin unit_periph u0 2 0x%04X\n"
             "vt seq add INIT:0:0\n"
             "vt seq run\n"
             "vt seq add FINI:0:0\n"
             "vt seq run\n"
             "vt seq begin unit_periph u0 2 0x%04X\n"
             "vt seq add INIT:0:0 FINI:0:0\n"
             "vt seq add %s\n"
             "vt seq run\n"
             "vt seq abort\n"
             "vt seq begin unit_periph u0 2 0x%04X\n"
             "vt seq add INIT:0:0 FINI:0:0\n"
             "vt seq run\n",
             (unsigned)crc_ok, (unsigned)crc_bad, (unsigned)crc_two, overlong_line, (unsigned)crc_two);

    env.rx_input = script;
    env.rx_pos = 0u;
    env.rx_len = strlen(script);
    vsf_test_start(&eng);

    assert(strstr(env.out_buf, "@VT SEQ_POOL count=3") != NULL);
    assert(strstr(env.out_buf, "ERROR: seq pool must precede add") != NULL);
    assert(strstr(env.out_buf, "ERROR: seq pool read-only in READY state") != NULL);
    assert(strstr(env.out_buf, "ERROR: seq step count mismatch") != NULL);
    assert(strstr(env.out_buf, "ERROR: seq crc mismatch") != NULL);
    assert(strstr(env.out_buf, "ERROR: line overflow") != NULL);
    assert(strstr(env.out_buf, "ERROR: seq locked (overflow/error)") != NULL);
    assert(strstr(env.out_buf, "@VT SEQ_ABORT") != NULL);
    assert((dev.init_calls == 2u) && (dev.fini_calls == 2u) && (dev.custom_calls == 3u));
    assert((dev.last_arg0 >= 8u) && (dev.last_arg0 <= 16u) && ((dev.last_arg0 % 4u) == 0u));
    assert(!vsf_spec_seq_is_locked(&seq));
}

typedef struct cleanup_iso_arg_t {
    vsf_spec_runner_t *runner;
    unit_spec_dev_t *dev;
    const vsf_spec_case_t *spec_case;
} cleanup_iso_arg_t;

static void __cleanup_iso_suite_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);
    const cleanup_iso_arg_t *arg = (const cleanup_iso_arg_t *)ctx->user_data;
    assert(arg != NULL);
    vsf_spec_run_case(arg->runner, ctx, &s_unit_spec_ops, arg->dev, arg->spec_case);
}

static void __test_spec_runner_cleanup_timeout_isolation(void)
{
    unit_mock_env_t env_a;
    unit_mock_env_t env_b;
    memset(&env_a, 0, sizeof(env_a));
    memset(&env_b, 0, sizeof(env_b));

    vsf_test_port_t port_a = s_mock_port;
    vsf_test_port_t port_b = s_mock_port;
    port_a.target = &env_a;
    port_b.target = &env_b;

    vsf_test_t eng_a;
    vsf_test_t eng_b;
    vsf_test_init(&eng_a, &port_a);
    vsf_test_init(&eng_b, &port_b);

    unit_spec_dev_t dev_a = { .fail_cleanup = 1u };
    unit_spec_dev_t dev_b = { .fail_cleanup = 0u };

    vsf_spec_state_t state_a;
    vsf_spec_state_t state_b;
    vsf_spec_runner_t run_a;
    vsf_spec_runner_t run_b;
    vsf_spec_runner_init(&run_a, &state_a);
    vsf_spec_runner_init(&run_b, &state_b);
    vsf_spec_runner_attach(&run_a, &eng_a);
    vsf_spec_runner_attach(&run_b, &eng_b);

    static const vsf_spec_step_t steps_fail[] = {
        VSF_SPEC_STEP_INIT(0u),
        VSF_SPEC_STEP_WAIT_CB(5u, 0x01u),
        VSF_SPEC_STEP_CUSTOM(77u, 1u), /* Must NOT run after WAIT_CB fails (with or without longjmp) */
        VSF_SPEC_STEP_FINI(),
    };
    static const vsf_spec_step_t steps_ok[] = {
        VSF_SPEC_STEP_INIT(0u),
        VSF_SPEC_STEP_CUSTOM(1u, 2u),
        VSF_SPEC_STEP_FINI(),
    };
    static const vsf_spec_case_t case_fail = { "hang", steps_fail, (uint16_t)dimof(steps_fail), 0u, NULL };
    static const vsf_spec_case_t case_ok = { "ok", steps_ok, (uint16_t)dimof(steps_ok), 0u, NULL };

    cleanup_iso_arg_t arg_a = { .runner = &run_a, .dev = &dev_a, .spec_case = &case_fail };
    vsf_test_suite_t suite_a = {
        .name = "iso_hang",
        .tags = "unit,iso",
        .exec_mode = VSF_TEST_EXEC_SYNC,
        .case_count = 1u,
        .params_stride = 0u,
        .params_table = &arg_a,
        .run_fn = __cleanup_iso_suite_run,
    };
    assert(vsf_test_run_suite_case(&eng_a, &suite_a, 0u, NULL, NULL) == VSF_TEST_RESULT_FAULT);
    assert(dev_a.custom_after_fail_calls == 0u);
    assert(vsf_spec_is_pool_locked(&run_a));
    assert(strstr(env_a.out_buf, "reason=cleanup_timeout") != NULL);

    /* Subsequent run on locked run_a immediately faults; run_b stays unaffected. */
    arg_a.spec_case = &case_ok;
    assert(vsf_test_run_suite_case(&eng_a, &suite_a, 0u, NULL, NULL) == VSF_TEST_RESULT_FAULT);
    assert(strstr(env_a.out_buf, "reason=cleanup_pool_locked") != NULL);

    assert(!vsf_spec_is_pool_locked(&run_b));
    cleanup_iso_arg_t arg_b = { .runner = &run_b, .dev = &dev_b, .spec_case = &case_ok };
    vsf_test_suite_t suite_b = {
        .name = "iso_ok",
        .tags = "unit,iso",
        .exec_mode = VSF_TEST_EXEC_SYNC,
        .case_count = 1u,
        .params_stride = 0u,
        .params_table = &arg_b,
        .run_fn = __cleanup_iso_suite_run,
    };
    assert(vsf_test_run_suite_case(&eng_b, &suite_b, 0u, NULL, NULL) == VSF_TEST_RESULT_PASS);
    assert((dev_b.init_calls == 1u) && (dev_b.fini_calls == 1u) && (dev_b.custom_calls == 1u));
}

static void __perf_emit_suite_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    vsf_test_perf_stats_t st;
    vsf_test_perf_stats_reset(&st);
    vsf_test_perf_stats_record(&st, 200000ULL);
    vsf_test_perf_stats_record(&st, 250000ULL);
    vsf_test_perf_stats_record(&st, 300000ULL);

    if (case_idx == 0u) {
        vsf_test_perf_stats_emit(ctx, "dsp", &st, 100000000u, 10000u);
    } else {
        vsf_test_perf_stats_emit(ctx, "nofps", &st, 0u, 0u);
    }
}

static void __test_perf_counters_and_stats(void)
{
    vsf_test_perf_t perf;
    bool has_cycles = vsf_test_perf_init(&perf, 0u);
    assert(has_cycles);
    assert(vsf_test_perf_has_cycles(&perf));
    assert(vsf_test_perf_cpu_hz(&perf) > 0u);

    uint64_t c0 = vsf_test_perf_cycles(&perf);
    volatile uint32_t sink = 0u;
    for (uint32_t i = 0u; i < 10000u; i++) {
        sink += i;
    }
    (void)sink;
    uint64_t c1 = vsf_test_perf_cycles(&perf);
    uint64_t c2 = vsf_test_perf_cycles(&perf);
    assert(c1 >= c0);
    assert(c2 >= c1);
    assert(vsf_test_perf_elapsed_cycles(c0, c1) == (c1 - c0));

    assert(vsf_test_perf_elapsed_cycles(0xFFFFFF00ULL, 0x00000100ULL) == 0x200ULL);
    assert(vsf_test_perf_elapsed_cycles(0xFFFFFFFFFFFFFF00ULL, 0x0000000000000100ULL) == 0x200ULL);

    assert(vsf_test_perf_init(&perf, 100000000u));
#if !defined(__ARM_ARCH_7M__) && !defined(__ARM_ARCH_7EM__) && !defined(__ARM_ARCH_8M_MAIN__) &&                         \
    !defined(__ARM_ARCH_8_1M_MAIN__) && !defined(__XTENSA__) && !defined(__riscv) &&                                   \
    (defined(_WIN32) || defined(__linux__) || defined(__unix__) || defined(__APPLE__)) &&                              \
    !(defined(__x86_64__) || defined(__i386__) || defined(_M_X64) || defined(_M_IX86))
    assert(vsf_test_perf_cpu_hz(&perf) == 1000000000u);
#else
    assert(vsf_test_perf_cpu_hz(&perf) == 100000000u);
#endif
    assert(vsf_test_perf_cycles_to_us(250000ULL, 0u) == 0ULL);
    assert(vsf_test_perf_cycles_to_us(250000ULL, 100000000u) == 2500ULL);
    assert(vsf_test_perf_cycles_to_us(100000000000000ULL, 100000000u) == 1000000000000ULL);

    vsf_test_perf_stats_t st;
    vsf_test_perf_stats_reset(&st);
    assert((st.count == 0u) && (st.sum_cycles == 0u) && (st.min_cycles == 0u) && (st.max_cycles == 0u));
    assert(st.sample_count == 0u);
    for (uint32_t i = 0u; i < 19u; i++) {
        vsf_test_perf_stats_record(&st, 100ULL);
    }
    vsf_test_perf_stats_record(&st, 500ULL);
    vsf_test_perf_stats_record(&st, 2000ULL);
    assert(st.count == 21u);
    assert(st.min_cycles == 100ULL);
    assert(st.max_cycles == 2000ULL);
    assert(st.sum_cycles == 4400ULL);
    assert(st.sample_count == 21u);
    for (uint32_t i = 0u; i < 60u; i++) {
        vsf_test_perf_stats_record(&st, 150ULL);
    }
    assert(st.count == 81u);
    assert(st.sample_count == 64u);
    unit_mock_env_t env;
    memset(&env, 0, sizeof(env));
    vsf_test_port_t port = s_mock_port;
    port.target = &env;
    vsf_test_t eng;
    vsf_test_init(&eng, &port);
    vsf_test_suite_t suite = {
        .name = "perf_unit",
        .tags = "unit,perf",
        .exec_mode = VSF_TEST_EXEC_SYNC,
        .case_count = 2u,
        .run_fn = __perf_emit_suite_run,
    };
    assert(vsf_test_run_suite_case(&eng, &suite, 0u, NULL, NULL) == VSF_TEST_RESULT_PASS);
    assert(strstr(env.out_buf, "key=dsp_cycles_avg val=250000") != NULL);
    assert(strstr(env.out_buf, "key=dsp_cycles_p95 val=300000") != NULL);
    assert(strstr(env.out_buf, "key=dsp_cycles_max val=300000") != NULL);
    assert(strstr(env.out_buf, "key=dsp_us_avg val=2500") != NULL);
    assert(strstr(env.out_buf, "key=dsp_mcps_x100 val=2500") != NULL);
    assert(strstr(env.out_buf, "key=dsp_cpu_pct_x10 val=250") != NULL);
    assert(strstr(env.out_buf, "key=dsp_rtf_x100 val=25") != NULL);
    env.out_len = 0u;
    env.out_buf[0] = '\0';
    assert(vsf_test_run_suite_case(&eng, &suite, 1u, NULL, NULL) == VSF_TEST_RESULT_PASS);
    assert(strstr(env.out_buf, "key=nofps_cycles_avg val=250000") != NULL);
    assert(strstr(env.out_buf, "key=nofps_us_avg val=0") != NULL);
    assert(strstr(env.out_buf, "nofps_mcps_x100") == NULL);
    assert(strstr(env.out_buf, "nofps_cpu_pct_x10") == NULL);
    assert(strstr(env.out_buf, "nofps_rtf_x100") == NULL);
}

int main(void)
{
    __test_multi_case_stride();
    __test_suite_config_and_kv_merge();
    __test_assertions_and_skip();
    __test_shell_and_cli_protocol();
    __test_wdt_persist_fault_slot();
    __test_capacity_rejections_and_ext_hook();
    __test_inst_selection_before_hw_config();
    __test_fault_clear_shell_command();
    __test_port_stdio_instances();
    __test_multi_instance_isolation();
    __test_spec_seq_lifecycle_crc_and_overflow();
    __test_spec_runner_cleanup_timeout_isolation();
    __test_perf_counters_and_stats();
    return 0;
}
