#include "hal/driver/driver.h"
#include "hal/driver/common/i2c/mrequest_i2c.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct mock_hw_i2c_t {
    vsf_i2c_t use_as__vsf_i2c_t;
    vsf_i2c_cfg_t cfg;
    vsf_i2c_irq_mask_t irq_en;
    bool req_active;
} mock_hw_i2c_t;

static vsf_err_t hw_init(vsf_i2c_t *p, vsf_i2c_cfg_t *cfg)
{
    mock_hw_i2c_t *m = (mock_hw_i2c_t *)p;
    m->cfg = *cfg;
    m->irq_en = 0;
    m->req_active = false;
    return VSF_ERR_NONE;
}
static void hw_fini(vsf_i2c_t *p) { ((mock_hw_i2c_t *)p)->req_active = false; }
static fsm_rt_t hw_enable(vsf_i2c_t *p) { (void)p; return fsm_rt_cpl; }
static fsm_rt_t hw_disable(vsf_i2c_t *p) { ((mock_hw_i2c_t *)p)->req_active = false; return fsm_rt_cpl; }
static void hw_irq_enable(vsf_i2c_t *p, vsf_i2c_irq_mask_t m) { ((mock_hw_i2c_t *)p)->irq_en |= m; }
static void hw_irq_disable(vsf_i2c_t *p, vsf_i2c_irq_mask_t m) { ((mock_hw_i2c_t *)p)->irq_en &= ~m; }
static vsf_i2c_status_t hw_status(vsf_i2c_t *p)
{
    vsf_i2c_status_t s = { 0 };
    s.use_as__vsf_peripheral_status_t.is_busy = ((mock_hw_i2c_t *)p)->req_active;
    return s;
}
static vsf_i2c_capability_t hw_capability(vsf_i2c_t *p)
{
    (void)p;
    vsf_i2c_capability_t c = { 0 };
    c.irq_mask = VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE |
                 VSF_I2C_IRQ_MASK_MASTER_TX |
                 VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT;
    c.max_transfer_size = 255;
    return c;
}
static vsf_err_t hw_master_request(vsf_i2c_t *p, uint16_t addr, vsf_i2c_cmd_t cmd,
                                   uint_fast16_t count, uint8_t *buf)
{
    (void)addr; (void)cmd; (void)count; (void)buf;
    mock_hw_i2c_t *m = (mock_hw_i2c_t *)p;
    if (m->req_active) {
        return VSF_ERR_BUSY;
    }
    m->req_active = true;
    return VSF_ERR_NONE;
}

static const vsf_i2c_op_t s_hw_op = {
    .init = hw_init,
    .fini = hw_fini,
    .enable = hw_enable,
    .disable = hw_disable,
    .irq_enable = hw_irq_enable,
    .irq_disable = hw_irq_disable,
    .status = hw_status,
    .capability = hw_capability,
    .master_request = hw_master_request,
};

static int s_user_cpl = 0;
static int s_user_err = 0;

static void user_isr(void *target, vsf_i2c_t *i2c_ptr, vsf_i2c_irq_mask_t mask)
{
    (void)target; (void)i2c_ptr;
    if (mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE) {
        s_user_cpl++;
    }
    if (mask & VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT) {
        s_user_err++;
    }
}

static void fire_hw_isr(mock_hw_i2c_t *hw, vsf_i2c_irq_mask_t mask)
{
    hw->req_active = false;
    vsf_i2c_irq_mask_t eff = mask & hw->irq_en;
    if (eff != 0 && hw->cfg.isr.handler_fn != NULL) {
        hw->cfg.isr.handler_fn(hw->cfg.isr.target_ptr, &hw->use_as__vsf_i2c_t, eff);
    }
}

/*
 * Protocol on stdin (generated from Quint ITF trace by test/spec_regress/itf_replay.py):
 *   PASSTHRU <is_read:0|1>
 *   BUFFER_FIRST <is_read:0|1> <count:1..3>
 *   SUBMIT_SECOND <is_read:0|1> <count:1..3>
 *   HW_CPL
 *   HW_TX
 *   HW_ERR
 *   CHECK <expect_hw_busy:0|1>
 */
int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);

    mock_hw_i2c_t hw;
    vsf_mrequest_i2c_t mreq;
    memset(&hw, 0, sizeof(hw));
    memset(&mreq, 0, sizeof(mreq));
    hw.use_as__vsf_i2c_t.op = &s_hw_op;
    mreq.use_as__vsf_i2c_t.op = &vsf_mrequest_i2c_op;
    mreq.i2c_ptr = &hw.use_as__vsf_i2c_t;

    vsf_i2c_cfg_t cfg = {
        .mode = VSF_I2C_MODE_MASTER,
        .clock_hz = 100000,
        .isr = { .handler_fn = user_isr, .target_ptr = NULL },
    };
    if (vsf_i2c_init(&mreq.use_as__vsf_i2c_t, &cfg) != VSF_ERR_NONE) {
        return 1;
    }
    vsf_i2c_enable(&mreq.use_as__vsf_i2c_t);
    vsf_i2c_irq_enable(&mreq.use_as__vsf_i2c_t,
                       VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE |
                       VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT);

    uint8_t buf[4] = { 0x10, 0x20, 0x30, 0x40 };
    char line[128];
    int step = 0;

    while (fgets(line, sizeof(line), stdin) != NULL) {
        char cmd[32];
        int a = 0, b = 0;
        int n = sscanf(line, "%31s %d %d", cmd, &a, &b);
        if (n < 1) {
            continue;
        }
        step++;
        if (strcmp(cmd, "PASSTHRU") == 0) {
            vsf_i2c_cmd_t c = VSF_I2C_CMD_START | VSF_I2C_CMD_STOP |
                              (a ? VSF_I2C_CMD_READ : VSF_I2C_CMD_WRITE);
            vsf_err_t e = vsf_i2c_master_request(&mreq.use_as__vsf_i2c_t, 0x50, c, 2, buf);
            if (e != VSF_ERR_NONE) {
                fprintf(stderr, "ITF REPLAY FAIL step %d PASSTHRU(%d): err=%d\n", step, a, (int)e);
                return 1;
            }
        } else if (strcmp(cmd, "BUFFER_FIRST") == 0) {
            vsf_i2c_cmd_t c = VSF_I2C_CMD_START | (a ? VSF_I2C_CMD_READ : VSF_I2C_CMD_WRITE);
            vsf_err_t e = vsf_i2c_master_request(&mreq.use_as__vsf_i2c_t, 0x50, c, (uint_fast16_t)b, buf);
            if (e != VSF_ERR_NONE) {
                fprintf(stderr, "ITF REPLAY FAIL step %d BUFFER_FIRST(%d,%d): err=%d\n", step, a, b, (int)e);
                return 1;
            }
        } else if (strcmp(cmd, "SUBMIT_SECOND") == 0) {
            vsf_i2c_cmd_t c = (a ? (VSF_I2C_CMD_START | VSF_I2C_CMD_READ) : VSF_I2C_CMD_WRITE) | VSF_I2C_CMD_STOP;
            vsf_err_t e = vsf_i2c_master_request(&mreq.use_as__vsf_i2c_t, 0x50, c, (uint_fast16_t)b, buf);
            if (e != VSF_ERR_NONE) {
                fprintf(stderr, "ITF REPLAY FAIL step %d SUBMIT_SECOND(%d,%d): err=%d\n", step, a, b, (int)e);
                return 1;
            }
        } else if (strcmp(cmd, "HW_CPL") == 0) {
            fire_hw_isr(&hw, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);
        } else if (strcmp(cmd, "HW_TX") == 0) {
            fire_hw_isr(&hw, VSF_I2C_IRQ_MASK_MASTER_TX);
        } else if (strcmp(cmd, "HW_ERR") == 0) {
            fire_hw_isr(&hw, VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT);
        } else if (strcmp(cmd, "RESET") == 0) {
            vsf_i2c_fini(&mreq.use_as__vsf_i2c_t);
            vsf_i2c_init(&mreq.use_as__vsf_i2c_t, &cfg);
            vsf_i2c_enable(&mreq.use_as__vsf_i2c_t);
            vsf_i2c_irq_enable(&mreq.use_as__vsf_i2c_t,
                               VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE |
                               VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT);
        } else if (strcmp(cmd, "CHECK") == 0) {
            int expect_busy = a;
            if ((int)hw.req_active != expect_busy) {
                fprintf(stderr, "ITF REPLAY DIVERGENCE step %d: hw_busy=%d expected=%d\n",
                        step, (int)hw.req_active, expect_busy);
                return 1;
            }
        }
    }

    printf("PASS mrequest_i2c_itf_replay: steps=%d cpl=%d err=%d\n", step, s_user_cpl, s_user_err);
    return 0;
}
