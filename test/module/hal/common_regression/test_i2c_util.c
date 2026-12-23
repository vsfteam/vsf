#define __VSF_I2C_UTIL_CLASS_IMPLEMENT
#include "hal/vsf_hal.h"
#include <setjmp.h>
#include <stdio.h>
#include <string.h>

extern bool g_vsf_test_catch_assert;
extern int g_vsf_test_assert_count;
extern jmp_buf g_vsf_test_assert_jmp;

typedef struct mock_util_i2c_t {
    vsf_i2c_t use_as__vsf_i2c_t;
    vsf_err_t next_req_err;
    int req_cnt;
    uint16_t last_addr;
    vsf_i2c_cmd_t last_cmd;
    uint_fast16_t last_cnt;
    uint8_t last_bytes[8];
} mock_util_i2c_t;

static vsf_err_t mock_i2c_master_req(vsf_i2c_t *p, uint16_t addr, vsf_i2c_cmd_t cmd,
                                     uint_fast16_t cnt, uint8_t *buf)
{
    mock_util_i2c_t *m = (mock_util_i2c_t *)p;
    if (m->next_req_err != VSF_ERR_NONE) {
        vsf_err_t err = m->next_req_err;
        m->next_req_err = VSF_ERR_NONE;
        return err;
    }
    m->req_cnt++;
    m->last_addr = addr;
    m->last_cmd = cmd;
    m->last_cnt = cnt;
    if (buf != NULL && cnt > 0 && cnt <= sizeof(m->last_bytes)) {
        memcpy(m->last_bytes, buf, cnt);
    }
    return VSF_ERR_NONE;
}

static const vsf_i2c_op_t s_mock_i2c_op = {
    .master_request = mock_i2c_master_req,
};

static int check_cond(bool cond, const char *case_name, const char *step)
{
    if (!cond) {
        fprintf(stderr, "FAIL %s[%s]\n", case_name, step);
        return 1;
    }
    return 0;
}

static int test_nack_resets_busy_and_regaddr(void)
{
    mock_util_i2c_t hw;
    memset(&hw, 0, sizeof(hw));
    hw.use_as__vsf_i2c_t.op = &s_mock_i2c_op;

    vsf_i2c_regacc_t regacc = {
        .i2c_ptr = &hw.use_as__vsf_i2c_t,
        .i2c_addr = 0x50,
        .reg_addr_len = 1,
    };
    uint8_t data[2] = { 0x11, 0x22 };

    if (check_cond(vsf_i2c_regacc(&regacc, 0x42, true, data, sizeof(data)) == VSF_ERR_NONE &&
                   regacc.is_busy && regacc.is_regaddr && hw.req_cnt == 1,
                   "i2c_util_nack", "start")) {
        return 1;
    }

    vsf_err_t err = vsf_i2c_regacc_irqhandler(&regacc, VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK);
    if (check_cond(err == VSF_ERR_FAIL && !regacc.is_busy && !regacc.is_regaddr,
                   "i2c_util_nack", "nack")) {
        fprintf(stderr, "FAIL i2c_util_nack[nack]: err=%d busy=%u regaddr=%u\n",
                (int)err, (unsigned)regacc.is_busy, (unsigned)regacc.is_regaddr);
        return 1;
    }

    /* A stale completion event after NACK must not trigger a data-phase master_request */
    err = vsf_i2c_regacc_irqhandler(&regacc, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);
    if (check_cond(err == VSF_ERR_NONE && hw.req_cnt == 1,
                   "i2c_util_nack", "stale_cpl")) {
        fprintf(stderr, "FAIL i2c_util_nack[stale_cpl]: err=%d req_cnt=%d\n",
                (int)err, hw.req_cnt);
        return 1;
    }

    /* Next regacc must succeed without hitting !is_busy assert */
    g_vsf_test_catch_assert = true;
    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        err = vsf_i2c_regacc(&regacc, 0x43, true, data, 1);
    }
    g_vsf_test_catch_assert = false;
    if (check_cond(g_vsf_test_assert_count == 0 && err == VSF_ERR_NONE && hw.req_cnt == 2,
                   "i2c_util_nack", "retry")) {
        fprintf(stderr, "FAIL i2c_util_nack[retry]: asserts=%d err=%d req_cnt=%d\n",
                g_vsf_test_assert_count, (int)err, hw.req_cnt);
        return 1;
    }

    printf("PASS i2c_util_nack\n");
    return 0;
}

static int test_regaddr_request_fail_resets(void)
{
    mock_util_i2c_t hw;
    memset(&hw, 0, sizeof(hw));
    hw.use_as__vsf_i2c_t.op = &s_mock_i2c_op;
    hw.next_req_err = VSF_ERR_BUSY;

    vsf_i2c_regacc_t regacc = {
        .i2c_ptr = &hw.use_as__vsf_i2c_t,
        .i2c_addr = 0x51,
        .reg_addr_len = 1,
    };
    uint8_t val = 0xAA;

    vsf_err_t err = vsf_i2c_regacc(&regacc, 0x10, false, &val, 1);
    if (check_cond(err == VSF_ERR_BUSY && !regacc.is_busy && !regacc.is_regaddr && hw.req_cnt == 0,
                   "i2c_util_regaddr_fail", "first")) {
        fprintf(stderr, "FAIL i2c_util_regaddr_fail[first]: err=%d busy=%u regaddr=%u req=%d\n",
                (int)err, (unsigned)regacc.is_busy, (unsigned)regacc.is_regaddr, hw.req_cnt);
        return 1;
    }

    g_vsf_test_catch_assert = true;
    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        err = vsf_i2c_regacc(&regacc, 0x10, false, &val, 1);
    }
    g_vsf_test_catch_assert = false;
    if (check_cond(g_vsf_test_assert_count == 0 && err == VSF_ERR_NONE && hw.req_cnt == 1,
                   "i2c_util_regaddr_fail", "retry")) {
        fprintf(stderr, "FAIL i2c_util_regaddr_fail[retry]: asserts=%d err=%d req=%d\n",
                g_vsf_test_assert_count, (int)err, hw.req_cnt);
        return 1;
    }

    printf("PASS i2c_util_regaddr_fail\n");
    return 0;
}

static int test_data_request_fail_resets(void)
{
    mock_util_i2c_t hw;
    memset(&hw, 0, sizeof(hw));
    hw.use_as__vsf_i2c_t.op = &s_mock_i2c_op;

    vsf_i2c_regacc_t regacc = {
        .i2c_ptr = &hw.use_as__vsf_i2c_t,
        .i2c_addr = 0x52,
        .reg_addr_len = 2,
    };
    uint8_t buf[2] = { 0x55, 0x66 };

    /* Read path: regaddr phase succeeds, data phase master_request fails */
    if (check_cond(vsf_i2c_regacc(&regacc, 0x1234, true, buf, sizeof(buf)) == VSF_ERR_NONE &&
                   hw.last_cnt == 2 && hw.last_bytes[0] == 0x12 && hw.last_bytes[1] == 0x34,
                   "i2c_util_data_fail", "read_start")) {
        return 1;
    }
    hw.next_req_err = VSF_ERR_FAIL;
    vsf_err_t err = vsf_i2c_regacc_irqhandler(&regacc, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);
    if (check_cond(err == VSF_ERR_FAIL && !regacc.is_busy && !regacc.is_regaddr,
                   "i2c_util_data_fail", "read_data_err")) {
        fprintf(stderr, "FAIL i2c_util_data_fail[read_data_err]: err=%d busy=%u regaddr=%u\n",
                (int)err, (unsigned)regacc.is_busy, (unsigned)regacc.is_regaddr);
        return 1;
    }

    /* Write path: retry succeeds on regaddr phase, fails on data phase */
    g_vsf_test_catch_assert = true;
    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        err = vsf_i2c_regacc(&regacc, 0xABCD, false, buf, sizeof(buf));
    }
    g_vsf_test_catch_assert = false;
    if (check_cond(g_vsf_test_assert_count == 0 && err == VSF_ERR_NONE,
                   "i2c_util_data_fail", "write_start")) {
        fprintf(stderr, "FAIL i2c_util_data_fail[write_start]: asserts=%d err=%d\n",
                g_vsf_test_assert_count, (int)err);
        return 1;
    }
    hw.next_req_err = VSF_ERR_BUSY;
    err = vsf_i2c_regacc_irqhandler(&regacc, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);
    if (check_cond(err == VSF_ERR_BUSY && !regacc.is_busy && !regacc.is_regaddr,
                   "i2c_util_data_fail", "write_data_err")) {
        fprintf(stderr, "FAIL i2c_util_data_fail[write_data_err]: err=%d busy=%u regaddr=%u\n",
                (int)err, (unsigned)regacc.is_busy, (unsigned)regacc.is_regaddr);
        return 1;
    }

    /* Final complete cycle succeeds */
    if (check_cond(vsf_i2c_regacc(&regacc, 0x0001, true, buf, 1) == VSF_ERR_NONE &&
                   vsf_i2c_regacc_irqhandler(&regacc, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE) == VSF_ERR_NOT_READY &&
                   vsf_i2c_regacc_irqhandler(&regacc, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE) == VSF_ERR_NONE &&
                   !regacc.is_busy,
                   "i2c_util_data_fail", "recover")) {
        return 1;
    }

    printf("PASS i2c_util_data_fail\n");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        return test_nack_resets_busy_and_regaddr()
             | test_regaddr_request_fail_resets()
             | test_data_request_fail_resets();
    }
    if (strcmp(argv[1], "nack") == 0) {
        return test_nack_resets_busy_and_regaddr();
    }
    if (strcmp(argv[1], "regaddr_fail") == 0) {
        return test_regaddr_request_fail_resets();
    }
    if (strcmp(argv[1], "data_fail") == 0) {
        return test_data_request_fail_resets();
    }
    return 2;
}
