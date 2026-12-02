#include "hal/driver/driver.h"
#include <setjmp.h>
#include <stdio.h>
#include <string.h>

extern bool g_vsf_test_catch_assert;
extern int g_vsf_test_assert_count;
extern const char *g_vsf_test_last_assert_expr;
extern jmp_buf g_vsf_test_assert_jmp;

typedef struct vsf_mockf_flash_t {
    vsf_flash_t use_as__vsf_flash_t;
    vsf_flash_capability_t cap;
    int erase_multi_calls;
    int write_multi_calls;
    int read_multi_calls;
} vsf_mockf_flash_t;

static vsf_flash_capability_t vsf_mockf_flash_capability(vsf_mockf_flash_t *flash_ptr)
{
    return flash_ptr->cap;
}

static vsf_err_t vsf_mockf_flash_erase_multi_sector(vsf_mockf_flash_t *flash_ptr, vsf_flash_size_t offset, vsf_flash_size_t size)
{
    (void)offset;
    (void)size;
    flash_ptr->erase_multi_calls++;
    return VSF_ERR_NONE;
}

static vsf_err_t vsf_mockf_flash_write_multi_sector(vsf_mockf_flash_t *flash_ptr, vsf_flash_size_t offset, uint8_t *buffer, vsf_flash_size_t size)
{
    (void)offset;
    (void)buffer;
    (void)size;
    flash_ptr->write_multi_calls++;
    return VSF_ERR_NONE;
}

static vsf_err_t vsf_mockf_flash_read_multi_sector(vsf_mockf_flash_t *flash_ptr, vsf_flash_size_t offset, uint8_t *buffer, vsf_flash_size_t size)
{
    (void)offset;
    (void)buffer;
    (void)size;
    flash_ptr->read_multi_calls++;
    return VSF_ERR_NONE;
}

#define VSF_FLASH_CFG_IMP_PREFIX                        vsf_mockf
#define VSF_FLASH_CFG_IMP_UPCASE_PREFIX                 VSF_MOCKF
#define VSF_FLASH_CFG_REIMPLEMENT_API_CAPABILITY        ENABLED
#define VSF_FLASH_CFG_REIMPLEMENT_API_GET_CONFIGURATION DISABLED
#define VSF_FLASH_CFG_REIMPLEMENT_API_CTRL              DISABLED
#define VSF_FLASH_CFG_REIMPLEMENT_API_IRQ_CLEAR         DISABLED
#define VSF_FLASH_CFG_ERASE_ONE_SECTOR_TEMPLATE         ENABLED
#define VSF_FLASH_CFG_WRITE_ONE_SECTOR_TEMPLATE         ENABLED
#define VSF_FLASH_CFG_READ_ONE_SECTOR_TEMPLATE          ENABLED
#define VSF_FLASH_CFG_IMP_EXTERN_OP                     DISABLED
#include "hal/driver/common/flash/flash_template.inc"

static int expect_assert(const char *tag, int prev_calls, int cur_calls)
{
    if (g_vsf_test_assert_count == 0 || cur_calls != prev_calls) {
        fprintf(stderr, "FAIL flash_one_sector_checks[%s]: asserts=%d calls=%d->%d\n",
                tag, g_vsf_test_assert_count, prev_calls, cur_calls);
        return 1;
    }
    return 0;
}

static int test_one_sector_checks(void)
{
    vsf_mockf_flash_t dev;
    uint8_t buf[16] = { 0 };
    memset(&dev, 0, sizeof(dev));
    dev.cap.max_size = 4096;
    dev.cap.erase_sector_size = 1024;
    dev.cap.write_sector_size = 256;
    dev.cap.none_sector_aligned_write = 0;
    dev.cap.none_sector_aligned_read = 0;

    g_vsf_test_catch_assert = true;

    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        vsf_mockf_flash_erase_one_sector(&dev, 4096);
    }
    if (expect_assert("erase_oob", 0, dev.erase_multi_calls)) {
        g_vsf_test_catch_assert = false;
        return 1;
    }

    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        vsf_mockf_flash_write_one_sector(&dev, 0, NULL, 256);
    }
    if (expect_assert("write_null_buf", 0, dev.write_multi_calls)) {
        g_vsf_test_catch_assert = false;
        return 1;
    }

    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        vsf_mockf_flash_write_one_sector(&dev, 0, buf, 0);
    }
    if (expect_assert("write_zero_size", 0, dev.write_multi_calls)) {
        g_vsf_test_catch_assert = false;
        return 1;
    }

    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        vsf_mockf_flash_write_one_sector(&dev, 4096, buf, 256);
    }
    if (expect_assert("write_oob", 0, dev.write_multi_calls)) {
        g_vsf_test_catch_assert = false;
        return 1;
    }

    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        vsf_mockf_flash_read_one_sector(&dev, 0, NULL, 16);
    }
    if (expect_assert("read_null_buf", 0, dev.read_multi_calls)) {
        g_vsf_test_catch_assert = false;
        return 1;
    }

    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        vsf_mockf_flash_read_one_sector(&dev, 4096, buf, 16);
    }
    if (expect_assert("read_oob", 0, dev.read_multi_calls)) {
        g_vsf_test_catch_assert = false;
        return 1;
    }

    dev.cap.erase_sector_size = 0;
    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        vsf_mockf_flash_erase_one_sector(&dev, 0);
    }
    if (expect_assert("erase_div_zero_order", 0, dev.erase_multi_calls)) {
        g_vsf_test_catch_assert = false;
        return 1;
    }

    g_vsf_test_catch_assert = false;
    printf("PASS flash_one_sector_checks\n");
    return 0;
}

static int s_op_called = 0;
static vsf_err_t dummy_init(vsf_flash_t *f, vsf_flash_cfg_t *c) { (void)f; (void)c; s_op_called++; return VSF_ERR_NONE; }
static vsf_err_t dummy_rw(vsf_flash_t *f, vsf_flash_size_t o, uint8_t *b, vsf_flash_size_t s) { (void)f; (void)o; (void)b; (void)s; s_op_called++; return VSF_ERR_NONE; }

static int test_common_null_asserts(void)
{
    vsf_flash_op_t op;
    memset(&op, 0, sizeof(op));
    op.init = dummy_init;
    op.write_one_sector = dummy_rw;
    op.read_one_sector = dummy_rw;

    vsf_flash_t dev;
    dev.op = &op;
    s_op_called = 0;
    g_vsf_test_catch_assert = true;

    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        vsf_flash_init(&dev, NULL);
    }
    if (g_vsf_test_assert_count == 0 || s_op_called != 0) {
        g_vsf_test_catch_assert = false;
        fprintf(stderr, "FAIL flash_common_null_asserts[init cfg=NULL]: asserts=%d op_called=%d\n",
                g_vsf_test_assert_count, s_op_called);
        return 1;
    }

    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        vsf_flash_write_one_sector(&dev, 0, NULL, 16);
    }
    if (g_vsf_test_assert_count == 0 || s_op_called != 0) {
        g_vsf_test_catch_assert = false;
        fprintf(stderr, "FAIL flash_common_null_asserts[write buf=NULL]: asserts=%d op_called=%d\n",
                g_vsf_test_assert_count, s_op_called);
        return 1;
    }

    g_vsf_test_catch_assert = false;
    printf("PASS flash_common_null_asserts\n");
    return 0;
}

static int test_default_stubs(void)
{
    vsf_mockf_flash_t dev;
    vsf_flash_cfg_t cfg;
    memset(&dev, 0, sizeof(dev));
    memset(&cfg, 0, sizeof(cfg));

    g_vsf_test_catch_assert = true;

    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        (void)vsf_mockf_flash_get_configuration(&dev, &cfg);
    }
    if (g_vsf_test_assert_count != 1) {
        g_vsf_test_catch_assert = false;
        fprintf(stderr, "FAIL flash_default_stubs[get_configuration]: expected assert, got %d\n", g_vsf_test_assert_count);
        return 1;
    }

    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        (void)vsf_mockf_flash_ctrl(&dev, (vsf_flash_ctrl_t)0, NULL);
    }
    if (g_vsf_test_assert_count != 1) {
        g_vsf_test_catch_assert = false;
        fprintf(stderr, "FAIL flash_default_stubs[ctrl]: expected assert, got %d\n", g_vsf_test_assert_count);
        return 1;
    }

    g_vsf_test_assert_count = 0;
    if (setjmp(g_vsf_test_assert_jmp) == 0) {
        (void)vsf_mockf_flash_irq_clear(&dev, VSF_FLASH_IRQ_ERASE_MASK);
    }
    g_vsf_test_catch_assert = false;
    if (g_vsf_test_assert_count != 1) {
        fprintf(stderr, "FAIL flash_default_stubs[irq_clear]: expected assert, got %d\n", g_vsf_test_assert_count);
        return 1;
    }

    printf("PASS flash_default_stubs\n");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        return test_one_sector_checks() | test_common_null_asserts() | test_default_stubs();
    }
    if (strcmp(argv[1], "one_sector_checks") == 0) {
        return test_one_sector_checks();
    }
    if (strcmp(argv[1], "common_null_asserts") == 0) {
        return test_common_null_asserts();
    }
    if (strcmp(argv[1], "default_stubs") == 0) {
        return test_default_stubs();
    }
    fprintf(stderr, "Unknown test: %s\n", argv[1]);
    return 2;
}
