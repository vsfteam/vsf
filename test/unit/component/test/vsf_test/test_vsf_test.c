#include <assert.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "vsf.h"
#include "component/test/vsf_test/vsf_test.h"

vsf_mem_stream_t VSF_DEBUG_STREAM_RX;

static const char *g_rx_input = NULL;
static size_t g_rx_pos = 0;
static size_t g_rx_len = 0;
static bool g_rx_eof_exit = false;
static jmp_buf g_shell_exit_jmp;

static char g_trace_buf[8192];
static size_t g_trace_len = 0;

static int g_hw_config_init_calls = 0;
static int g_hw_config_fini_calls = 0;

static void mock_reset_io(const char *input, bool eof_exit)
{
    g_rx_input = input;
    g_rx_pos = 0;
    g_rx_len = input ? strlen(input) : 0;
    g_rx_eof_exit = eof_exit;
    g_trace_len = 0;
    g_trace_buf[0] = '\0';
    g_hw_config_init_calls = 0;
    g_hw_config_fini_calls = 0;
}

static void mock_write_str(const char *str)
{
    if (str == NULL) {
        return;
    }
    size_t len = strlen(str);
    if (g_trace_len + len >= sizeof(g_trace_buf)) {
        len = sizeof(g_trace_buf) - 1 - g_trace_len;
    }
    if (len > 0) {
        memcpy(g_trace_buf + g_trace_len, str, len);
        g_trace_len += len;
        g_trace_buf[g_trace_len] = '\0';
    }
}

void vsf_stream_connect_rx(vsf_stream_t *stream)
{
    (void)stream;
}

uint_fast32_t vsf_stream_read(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size)
{
    (void)stream;
    if (g_rx_input == NULL || g_rx_pos >= g_rx_len || size == 0) {
        return 0;
    }
    uint_fast32_t avail = (uint_fast32_t)(g_rx_len - g_rx_pos);
    uint_fast32_t n = (size < avail) ? size : avail;
    if (buf != NULL) {
        memcpy(buf, g_rx_input + g_rx_pos, n);
    }
    g_rx_pos += n;
    return n;
}

void vsf_trace_arg(vsf_trace_level_t level, const char *format, va_list arg)
{
    (void)level;
    char tmp[512];
    vsnprintf(tmp, sizeof(tmp), format, arg);
    mock_write_str(tmp);
}

void vsf_trace(vsf_trace_level_t level, const char *format, ...)
{
    va_list ap;
    va_start(ap, format);
    vsf_trace_arg(level, format, ap);
    va_end(ap);
}

vsf_systimer_tick_t vsf_systimer_get(void)
{
    return 0;
}

vsf_systimer_tick_t vsf_systimer_tick_to_us(vsf_systimer_tick_t tick)
{
    return tick;
}

void vsf_test_busy_wait_ms(uint32_t ms)
{
    (void)ms;
    if (g_rx_eof_exit && g_rx_pos >= g_rx_len) {
        longjmp(g_shell_exit_jmp, 1);
    }
}

void vsf_test_hw_config(vsf_peripheral_type_t peripheral_type, const vsf_test_inst_t *inst, bool init)
{
    (void)peripheral_type;
    (void)inst;
    if (init) {
        g_hw_config_init_calls++;
    } else {
        g_hw_config_fini_calls++;
    }
}

typedef struct {
    uint32_t magic;
    uint16_t channel;
    uint32_t default_baud;
} my_param_t;

static uint32_t g_seen_magic[8];
static uint16_t g_seen_channel[8];
static uint8_t g_seen_case_idx[8];
static int g_seen_count = 0;

static void multi_case_run(const vsf_test_suite_t *suite, const vsf_test_case_t *tc, const vsf_test_inst_t *inst)
{
    (void)suite;
    (void)inst;
    const my_param_t *p = (const my_param_t *)tc->params;
    assert(p != NULL);
    assert(tc->kv_params == NULL);
    assert(g_seen_count < 8);
    g_seen_case_idx[g_seen_count] = tc->case_idx;
    g_seen_magic[g_seen_count] = p->magic;
    g_seen_channel[g_seen_count] = p->channel;
    g_seen_count++;
}

static const struct {
    vsf_test_suite_t hdr;
    my_param_t params[3];
} s_multi_suite = {
    .hdr = {
        .name            = "multi_case",
        .jmp_fn          = multi_case_run,
        .case_count      = 3,
        .params_stride   = sizeof(my_param_t),
        .peripheral_type = VSF_PERIPHERAL_TYPE_NONE,
        .needs_ready     = 0,
    },
    .params = {
        { .magic = 0x11111111u, .channel = 10, .default_baud = 115200 },
        { .magic = 0x22222222u, .channel = 20, .default_baud = 230400 },
        { .magic = 0x33333333u, .channel = 30, .default_baud = 460800 },
    },
};

static long g_last_baud = -1;
static long g_last_custom_mode = -1;
static char g_last_mode[32];
static uint32_t g_last_struct_magic = 0;

static void kv_suite_run(const vsf_test_suite_t *suite, const vsf_test_case_t *tc, const vsf_test_inst_t *inst)
{
    (void)suite;
    (void)inst;
    const my_param_t *p = (const my_param_t *)tc->params;
    assert(p != NULL);
    g_last_struct_magic = p->magic;
    g_last_baud = vsf_test_kv_long(tc->kv_params, "baudrate", (long)p->default_baud);
    g_last_custom_mode = vsf_test_kv_long(tc->kv_params, "custom_mode", 0x55);
    const char *m = vsf_test_kv_get(tc->kv_params, "mode");
    if (m != NULL) {
        size_t n = 0;
        while (m[n] != '\0' && m[n] != ',' && n + 1 < sizeof(g_last_mode)) {
            g_last_mode[n] = m[n];
            n++;
        }
        g_last_mode[n] = '\0';
    } else {
        g_last_mode[0] = '\0';
    }
    if (vsf_test_kv_long(tc->kv_params, "force_fail", 0) == 1) {
        VSF_TEST_ASSERT(0);
    }
}

static const struct {
    vsf_test_suite_t hdr;
    my_param_t params[2];
} s_usart_tx_suite = {
    .hdr = {
        .name            = "usart_tx",
        .jmp_fn          = kv_suite_run,
        .case_count      = 2,
        .params_stride   = sizeof(my_param_t),
        .peripheral_type = VSF_PERIPHERAL_TYPE_USART,
        .needs_ready     = 0,
    },
    .params = {
        { .magic = 0xCAFE0001u, .channel = 1, .default_baud = 115200 },
        { .magic = 0xCAFE0002u, .channel = 2, .default_baud = 9600 },
    },
};

static int g_dummy_usart = 0;
static const vsf_test_inst_t s_instances[] = {
    {
        .peripheral_type = VSF_PERIPHERAL_TYPE_USART,
        .name            = "usart0",
        .fixture.usart   = (vsf_usart_t *)&g_dummy_usart,
    },
};

static const vsf_test_suite_t *s_suites[] = {
    (const vsf_test_suite_t *)&s_multi_suite,
    (const vsf_test_suite_t *)&s_usart_tx_suite,
};

static vsf_test_t s_test;

static void run_shell_with_input(const char *script)
{
    mock_reset_io(script, true);
    if (setjmp(g_shell_exit_jmp) == 0) {
        vsf_test_run(&s_test);
    }
}

static void test_multi_case_stride(void)
{
    memset(&s_test, 0, sizeof(s_test));
    s_test.suites = s_suites;
    s_test.suite_count = (uint8_t)(sizeof(s_suites) / sizeof(s_suites[0]));
    s_test.instances = s_instances;
    s_test.instance_count = (uint8_t)(sizeof(s_instances) / sizeof(s_instances[0]));

    run_shell_with_input("");

    g_seen_count = 0;
    for (uint16_t i = 0; i < 3; i++) {
        vsf_test_result_t r = vsf_test_run_suite_case((const vsf_test_suite_t *)&s_multi_suite, i, NULL, NULL);
        assert(r == VSF_TEST_RESULT_PASS);
    }
    assert(g_seen_count == 3);
    assert(g_seen_case_idx[0] == 0 && g_seen_magic[0] == 0x11111111u && g_seen_channel[0] == 10);
    assert(g_seen_case_idx[1] == 1 && g_seen_magic[1] == 0x22222222u && g_seen_channel[1] == 20);
    assert(g_seen_case_idx[2] == 2 && g_seen_magic[2] == 0x33333333u && g_seen_channel[2] == 30);

    g_seen_count = 0;
    vsf_test_run_suite((const vsf_test_suite_t *)&s_multi_suite);
    assert(g_seen_count == 3);
    assert(g_seen_case_idx[0] == 0 && g_seen_magic[0] == 0x11111111u && g_seen_channel[0] == 10);
    assert(g_seen_case_idx[1] == 1 && g_seen_magic[1] == 0x22222222u && g_seen_channel[1] == 20);
    assert(g_seen_case_idx[2] == 2 && g_seen_magic[2] == 0x33333333u && g_seen_channel[2] == 30);
}

static void test_suite_config_and_kv_merge(void)
{
    memset(&s_test, 0, sizeof(s_test));
    s_test.suites = s_suites;
    s_test.suite_count = (uint8_t)(sizeof(s_suites) / sizeof(s_suites[0]));
    s_test.instances = s_instances;
    s_test.instance_count = (uint8_t)(sizeof(s_instances) / sizeof(s_instances[0]));

    run_shell_with_input("");

    vsf_test_config_suite(&s_test, "usart_tx", "baudrate=115200,mode=7e1");
    assert(s_test.suite_config_count == 1);
    assert(strcmp(vsf_test_get_suite_config(&s_test, "usart_tx"), "baudrate=115200,mode=7e1") == 0);
    assert(strcmp(vsf_test_get_suite_config(&s_test, "usart_tx_2"), "") == 0);

    vsf_test_config_suite(&s_test, "usart_tx", "baudrate=2000000,mode=8n1");
    assert(s_test.suite_config_count == 1);
    assert(strcmp(vsf_test_get_suite_config(&s_test, "usart_tx"), "baudrate=2000000,mode=8n1") == 0);
    assert(strcmp(vsf_test_get_suite_config(&s_test, "usart_tx_2"), "") == 0);

    vsf_test_result_t r = vsf_test_run_suite_case((const vsf_test_suite_t *)&s_usart_tx_suite, 1, &s_instances[0], NULL);
    assert(r == VSF_TEST_RESULT_PASS);
    assert(g_last_struct_magic == 0xCAFE0002u);
    assert(g_last_baud == 2000000L);
    assert(strcmp(g_last_mode, "8n1") == 0);
    assert(g_last_custom_mode == 0x55L);

    r = vsf_test_run_suite_case((const vsf_test_suite_t *)&s_usart_tx_suite, 0, &s_instances[0], "baudrate=921600,custom_mode=0x10");
    assert(r == VSF_TEST_RESULT_PASS);
    assert(g_last_struct_magic == 0xCAFE0001u);
    assert(g_last_baud == 921600L);
    assert(strcmp(g_last_mode, "8n1") == 0);
    assert(g_last_custom_mode == 0x10L);
}

static void test_shell_end_to_end(void)
{
    memset(&s_test, 0, sizeof(s_test));
    s_test.suites = s_suites;
    s_test.suite_count = (uint8_t)(sizeof(s_suites) / sizeof(s_suites[0]));
    s_test.instances = s_instances;
    s_test.instance_count = (uint8_t)(sizeof(s_instances) / sizeof(s_instances[0]));

    const char *script =
        "vsf-test list-suites\n"
        "vsf-test list-cases usart_tx\n"
        "vsf-test config usart_tx baudrate=2000000,mode=8n1\n"
        "vsf-test run-case usart_tx 1 baudrate=460800\n"
        "vsf-test run-case usart_tx 0 force_fail=1\n";

    run_shell_with_input(script);

    assert(strstr(g_trace_buf, "multi_case") != NULL);
    assert(strstr(g_trace_buf, "usart_tx") != NULL);
    assert(strstr(g_trace_buf, "cases in 'usart_tx':") != NULL);
    assert(strstr(g_trace_buf, "config: usart_tx = baudrate=2000000,mode=8n1") != NULL);
    assert(strstr(g_trace_buf, "suite ack: usart_tx.1 (baudrate=460800)") != NULL);
    assert(strstr(g_trace_buf, "pass: 1, fail: 0, skip: 0") != NULL);
    assert(strstr(g_trace_buf, "pass: 0, fail: 1, skip: 0") != NULL);
    assert(g_hw_config_init_calls == 2);
    assert(g_hw_config_fini_calls == 2);
    assert(s_test.suite_config_count == 1);
    assert(strcmp(vsf_test_get_suite_config(&s_test, "usart_tx"), "baudrate=2000000,mode=8n1") == 0);
    assert(g_last_struct_magic == 0xCAFE0001u);
    assert(g_last_baud == 2000000L);
    assert(strcmp(g_last_mode, "8n1") == 0);
}

int main(void)
{
    test_multi_case_stride();
    test_suite_config_and_kv_merge();
    test_shell_end_to_end();
    return 0;
}
