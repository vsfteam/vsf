#include "hal/driver/driver.h"
#include "hal/driver/common/i2c/i2c_request.h"
#include <setjmp.h>
#include <stdio.h>
#include <string.h>

extern bool g_vsf_test_catch_assert;
extern int g_vsf_test_assert_count;
extern const char *g_vsf_test_last_assert_expr;
extern jmp_buf g_vsf_test_assert_jmp;

typedef struct {
    vsf_i2c_cmd_t cmd;
    uint16_t data;
} send_cmd_call_t;

static send_cmd_call_t s_calls[4];
static int s_call_cnt = 0;

static vsf_err_t mock_send_cmd(vsf_i2c_t *i2c_ptr, vsf_i2c_cmd_t command, uint16_t data)
{
    (void)i2c_ptr;
    if (s_call_cnt < 4) {
        s_calls[s_call_cnt].cmd = command;
        s_calls[s_call_cnt].data = data;
    }
    s_call_cnt++;
    return VSF_ERR_NONE;
}

static int test_i2c_request_arg_order(void)
{
    vsf_i2c_t dummy_i2c;
    vsf_i2c_request_t req;
    uint8_t buf[2] = { 0xA5, 0x5A };
    memset(&dummy_i2c, 0, sizeof(dummy_i2c));
    memset(&req, 0, sizeof(req));
    req.fn = mock_send_cmd;
    s_call_cnt = 0;

    vsf_i2c_cmd_t init_cmd = VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE | VSF_I2C_CMD_STOP | VSF_I2C_CMD_7_BITS;
    vsf_err_t err = vsf_i2c_request_master_request(&dummy_i2c, &req, 0x0050, init_cmd, 2, buf);
    if (err != VSF_ERR_NONE || s_call_cnt != 1) {
        fprintf(stderr, "FAIL i2c_request_arg_order: err=%d call_cnt=%d\n", (int)err, s_call_cnt);
        return 1;
    }
    vsf_i2c_cmd_t expected_addr_cmd = init_cmd & ~VSF_I2C_CMD_STOP;
    if (s_calls[0].cmd != expected_addr_cmd || s_calls[0].data != 0x0050) {
        fprintf(stderr, "FAIL i2c_request_arg_order[addr]: got cmd=0x%x data=0x%x, expected cmd=0x%x data=0x50\n",
                (unsigned)s_calls[0].cmd, (unsigned)s_calls[0].data, (unsigned)expected_addr_cmd);
        return 1;
    }

    vsf_i2c_request_irq_handler(&dummy_i2c, &req, VSF_I2C_IRQ_MASK_MASTER_TX, 0);
    if (s_call_cnt != 2) {
        fprintf(stderr, "FAIL i2c_request_arg_order: expected 2nd call\n");
        return 1;
    }
    vsf_i2c_cmd_t expected_b0_cmd = init_cmd & ~(VSF_I2C_CMD_START | VSF_I2C_CMD_RESTART | VSF_I2C_CMD_STOP);
    if (s_calls[1].cmd != expected_b0_cmd || s_calls[1].data != 0x00A5) {
        fprintf(stderr, "FAIL i2c_request_arg_order[byte0]: got cmd=0x%x data=0x%x, expected cmd=0x%x data=0xA5\n",
                (unsigned)s_calls[1].cmd, (unsigned)s_calls[1].data, (unsigned)expected_b0_cmd);
        return 1;
    }

    printf("PASS i2c_request_arg_order\n");
    return 0;
}

static int s_fini_called = 0;
static void mock_usart_fini(vsf_usart_t *usart_ptr)
{
    (void)usart_ptr;
    s_fini_called++;
}

static int test_usart_common_fini_assert(void)
{
    vsf_usart_op_t op;
    memset(&op, 0, sizeof(op));
    op.init = NULL;
    op.fini = mock_usart_fini;

    vsf_usart_t u;
    u.op = &op;
    s_fini_called = 0;
    g_vsf_test_assert_count = 0;
    g_vsf_test_last_assert_expr = NULL;
    g_vsf_test_catch_assert = true;

    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        vsf_usart_fini(&u);
    }
    g_vsf_test_catch_assert = false;

    if (g_vsf_test_assert_count != 0 || s_fini_called != 1) {
        fprintf(stderr, "FAIL usart_common_fini_assert: asserts=%d expr=%s fini_called=%d\n",
                g_vsf_test_assert_count,
                g_vsf_test_last_assert_expr ? g_vsf_test_last_assert_expr : "(none)",
                s_fini_called);
        return 1;
    }
    printf("PASS usart_common_fini_assert\n");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        return test_i2c_request_arg_order() | test_usart_common_fini_assert();
    }
    if (strcmp(argv[1], "i2c_request_arg_order") == 0) {
        return test_i2c_request_arg_order();
    }
    if (strcmp(argv[1], "usart_common_fini_assert") == 0) {
        return test_usart_common_fini_assert();
    }
    fprintf(stderr, "Unknown test: %s\n", argv[1]);
    return 2;
}
