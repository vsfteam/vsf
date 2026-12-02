#include "hal/driver/driver.h"
#include "hal/driver/common/i2c/mrequest_i2c.h"
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct mock_hw_i2c_t {
    vsf_i2c_t use_as__vsf_i2c_t;
    vsf_i2c_cfg_t cfg;
    vsf_i2c_irq_mask_t irq_en;
    bool enabled;
    bool req_active;
    uint16_t last_addr;
    vsf_i2c_cmd_t last_cmd;
    uint_fast16_t last_cnt;
    uint8_t last_data[8];
    int req_cnt;
    vsf_err_t next_req_err;
} mock_hw_i2c_t;

static vsf_err_t hw_init(vsf_i2c_t *p, vsf_i2c_cfg_t *cfg)
{
    mock_hw_i2c_t *m = (mock_hw_i2c_t *)p;
    m->cfg = *cfg;
    m->irq_en = 0;
    m->req_active = false;
    return VSF_ERR_NONE;
}

static void hw_fini(vsf_i2c_t *p)
{
    mock_hw_i2c_t *m = (mock_hw_i2c_t *)p;
    m->enabled = false;
    m->req_active = false;
    m->irq_en = 0;
}

static fsm_rt_t hw_enable(vsf_i2c_t *p)
{
    ((mock_hw_i2c_t *)p)->enabled = true;
    return fsm_rt_cpl;
}

static fsm_rt_t hw_disable(vsf_i2c_t *p)
{
    mock_hw_i2c_t *m = (mock_hw_i2c_t *)p;
    m->enabled = false;
    m->req_active = false;
    return fsm_rt_cpl;
}

static void hw_irq_enable(vsf_i2c_t *p, vsf_i2c_irq_mask_t mask)
{
    ((mock_hw_i2c_t *)p)->irq_en |= mask;
}

static void hw_irq_disable(vsf_i2c_t *p, vsf_i2c_irq_mask_t mask)
{
    ((mock_hw_i2c_t *)p)->irq_en &= ~mask;
}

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
                 VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT |
                 VSF_I2C_IRQ_MASK_MASTER_ARBITRATION_LOST |
                 VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK;
    c.support_no_stop = 0;
    c.max_transfer_size = 255;
    c.min_transfer_size = 0;
    return c;
}

static vsf_err_t hw_master_request(vsf_i2c_t *p, uint16_t addr, vsf_i2c_cmd_t cmd,
                                   uint_fast16_t count, uint8_t *buf)
{
    mock_hw_i2c_t *m = (mock_hw_i2c_t *)p;
    if (m->next_req_err != VSF_ERR_NONE) {
        vsf_err_t e = m->next_req_err;
        m->next_req_err = VSF_ERR_NONE;
        return e;
    }
    if (m->req_active) {
        return VSF_ERR_BUSY;
    }
    m->req_active = true;
    m->req_cnt++;
    m->last_addr = addr;
    m->last_cmd = cmd;
    m->last_cnt = count;
    if (buf != NULL && count > 0) {
        uint_fast16_t n = count < sizeof(m->last_data) ? count : sizeof(m->last_data);
        memcpy(m->last_data, buf, n);
    }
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

typedef struct user_ctx_t {
    int cpl_cnt;
    int err_cnt;
    vsf_i2c_irq_mask_t last_mask;
} user_ctx_t;

static void user_isr(void *target, vsf_i2c_t *i2c_ptr, vsf_i2c_irq_mask_t mask)
{
    (void)i2c_ptr;
    user_ctx_t *ctx = (user_ctx_t *)target;
    ctx->last_mask = mask;
    if (mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE) {
        ctx->cpl_cnt++;
    }
    if (mask & (VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT |
                VSF_I2C_IRQ_MASK_MASTER_ARBITRATION_LOST |
                VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK)) {
        ctx->err_cnt++;
    }
}

/* Reference model of mrequest_i2c */
typedef struct ref_model_t {
    bool hw_busy;
    bool seg1_buffered;
    bool seg2_pending;
    bool seg2_is_write;
    uint16_t seg1_addr;
    uint16_t seg1_cnt;
    vsf_i2c_irq_mask_t user_irq_mask;
    int cpl_cnt;
    int err_cnt;
} ref_model_t;

static uint32_t s_rng = 0x13579bdfu;
static uint32_t next_u32(void)
{
    uint32_t x = s_rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s_rng = x;
    return x;
}

static void hw_fire_isr(mock_hw_i2c_t *hw, vsf_i2c_irq_mask_t mask)
{
    hw->req_active = false;
    vsf_i2c_irq_mask_t eff = mask & hw->irq_en;
    if (eff != 0 && hw->cfg.isr.handler_fn != NULL) {
        hw->cfg.isr.handler_fn(hw->cfg.isr.target_ptr, &hw->use_as__vsf_i2c_t, eff);
    }
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);

    mock_hw_i2c_t hw;
    vsf_mrequest_i2c_t mreq;
    user_ctx_t uctx;
    ref_model_t ref;

    memset(&hw, 0, sizeof(hw));
    memset(&mreq, 0, sizeof(mreq));
    memset(&uctx, 0, sizeof(uctx));
    memset(&ref, 0, sizeof(ref));

    hw.use_as__vsf_i2c_t.op = &s_hw_op;
    mreq.use_as__vsf_i2c_t.op = &vsf_mrequest_i2c_op;
    mreq.i2c_ptr = &hw.use_as__vsf_i2c_t;

    vsf_i2c_cfg_t cfg = {
        .mode = VSF_I2C_MODE_MASTER,
        .clock_hz = 100000,
        .isr = { .handler_fn = user_isr, .target_ptr = &uctx },
    };
    if (vsf_i2c_init(&mreq.use_as__vsf_i2c_t, &cfg) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL init\n");
        return 1;
    }
    vsf_i2c_enable(&mreq.use_as__vsf_i2c_t);
    vsf_i2c_irq_mask_t all_irqs = VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE |
                                  VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT |
                                  VSF_I2C_IRQ_MASK_MASTER_ARBITRATION_LOST |
                                  VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK;
    vsf_i2c_irq_enable(&mreq.use_as__vsf_i2c_t, all_irqs);
    ref.user_irq_mask = all_irqs;

    uint8_t buf[8] = { 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88 };
    uint64_t total_steps = 50000;
    uint64_t req_ok = 0, req_busy = 0, hw_cpl = 0, hw_err = 0, reinit_cnt = 0;

    for (uint64_t step = 0; step < total_steps; step++) {
        uint32_t r = next_u32();
        uint32_t op = r % 100u;

        if (op < 35u) {
            /* Issue master_request */
            uint16_t addr = (uint16_t)(0x40u + ((r >> 8) & 3u));
            uint16_t cnt = (uint16_t)((r >> 12) % 5u); /* 0..4 (buffer size is 3) */
            uint32_t mode_pick = (r >> 16) % 4u;
            vsf_i2c_cmd_t cmd;
            if (mode_pick == 0u) {
                cmd = VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE; /* no STOP */
            } else if (mode_pick == 1u) {
                cmd = VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE | VSF_I2C_CMD_STOP;
            } else if (mode_pick == 2u) {
                cmd = VSF_I2C_CMD_START | VSF_I2C_CMD_READ | VSF_I2C_CMD_STOP;
            } else {
                cmd = VSF_I2C_CMD_READ | VSF_I2C_CMD_STOP; /* continuation */
            }

            bool is_start = (cmd & VSF_I2C_CMD_START) != 0;
            bool is_stop = (cmd & VSF_I2C_CMD_STOP) != 0;
            bool is_write = (cmd & VSF_I2C_CMD_RW_MASK) == VSF_I2C_CMD_WRITE;

            /* Skip invalid standalone continuation without prior seg1 */
            if (!is_start && !ref.seg1_buffered) {
                continue;
            }
            /* Skip second segment that does not match mrequest_i2c contract:
               (count > 0) && ((!is_read && is_stop) || (is_read && is_start && is_stop)) && addr == seg1_addr */
            if (ref.seg1_buffered && (cnt == 0 || addr != ref.seg1_addr || !is_stop || (!is_write && !is_start))) {
                continue;
            }
            if (!ref.seg1_buffered && is_start && !is_stop && is_write && cnt > VSF_MREQUEST_I2C_CFG_REQEUST_BUFFER_SIZE) {
                continue;
            }
            if (!ref.seg1_buffered && !is_start) {
                continue;
            }

            vsf_err_t actual = vsf_i2c_master_request(&mreq.use_as__vsf_i2c_t, addr, cmd, cnt, buf);

            if (ref.hw_busy) {
                if (actual != VSF_ERR_BUSY) {
                    fprintf(stderr, "FAIL step=%" PRIu64 ": expected BUSY while hw_busy, got %d\n", step, (int)actual);
                    return 1;
                }
                req_busy++;
            } else if (!ref.seg1_buffered) {
                if (is_start && !is_stop && is_write && cnt > 0 && cnt <= VSF_MREQUEST_I2C_CFG_REQEUST_BUFFER_SIZE) {
                    /* Buffered first segment -> synchronous completion if CPL IRQ enabled */
                    if (actual != VSF_ERR_NONE) {
                        fprintf(stderr, "FAIL step=%" PRIu64 ": buffered seg1 failed %d\n", step, (int)actual);
                        return 1;
                    }
                    ref.seg1_buffered = true;
                    ref.seg1_addr = addr;
                    ref.seg1_cnt = cnt;
                    if (ref.user_irq_mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE) {
                        ref.cpl_cnt++;
                    }
                    req_ok++;
                } else {
                    /* Direct pass-through to hw (including is_start && count==0) */
                    if (actual != VSF_ERR_NONE) {
                        fprintf(stderr, "FAIL step=%" PRIu64 ": direct pass-through failed %d\n", step, (int)actual);
                        return 1;
                    }
                    ref.hw_busy = true;
                    req_ok++;
                }
            } else {
                /* Second segment with seg1 buffered: sends seg1 to hw first, queues seg2 */
                if (actual != VSF_ERR_NONE) {
                    fprintf(stderr, "FAIL step=%" PRIu64 ": merged seg2 failed %d\n", step, (int)actual);
                    return 1;
                }
                ref.hw_busy = true;
                ref.seg1_buffered = false;
                ref.seg2_pending = true;
                ref.seg2_is_write = is_write;
                req_ok++;
            }
        } else if (op < 70u) {
            /* HW transfer complete (or MASTER_TX when seg2 is write continuation) */
            if (!ref.hw_busy) {
                continue;
            }
            hw_cpl++;
            if (ref.seg2_pending && ref.seg2_is_write) {
                hw_fire_isr(&hw, VSF_I2C_IRQ_MASK_MASTER_TX);
            } else {
                hw_fire_isr(&hw, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);
            }
            if (ref.seg2_pending) {
                /* Driver automatically launches seg2 on hw */
                ref.seg2_pending = false;
                ref.seg2_is_write = false;
                ref.hw_busy = true;
            } else {
                ref.hw_busy = false;
                if (ref.user_irq_mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE) {
                    ref.cpl_cnt++;
                }
            }
        } else if (op < 88u) {
            /* HW error (NACK) - only fires when NACK IRQ is enabled on hw */
            if (!ref.hw_busy || !(hw.irq_en & VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT)) {
                continue;
            }
            hw_err++;
            hw_fire_isr(&hw, VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT);
            /* First-segment fault MUST abort seg2 and forward error */
            ref.seg2_pending = false;
            ref.hw_busy = false;
            if (ref.user_irq_mask & VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT) {
                ref.err_cnt++;
            }
        } else if (op < 96u) {
            /* Toggle NACK user IRQ mask when idle (CPL IRQ stays enabled per mrequest_i2c contract) */
            if (ref.hw_busy || ref.seg1_buffered) {
                continue;
            }
            if ((r >> 20) & 1u) {
                vsf_i2c_irq_enable(&mreq.use_as__vsf_i2c_t, VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT);
                ref.user_irq_mask |= VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT;
            } else {
                vsf_i2c_irq_disable(&mreq.use_as__vsf_i2c_t, VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT);
                ref.user_irq_mask &= ~VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT;
            }
        } else {
            /* Fini + reinit resets all stale state */
            vsf_i2c_fini(&mreq.use_as__vsf_i2c_t);
            vsf_i2c_init(&mreq.use_as__vsf_i2c_t, &cfg);
            vsf_i2c_enable(&mreq.use_as__vsf_i2c_t);
            vsf_i2c_irq_enable(&mreq.use_as__vsf_i2c_t, all_irqs);
            ref.hw_busy = false;
            ref.seg1_buffered = false;
            ref.seg2_pending = false;
            ref.user_irq_mask = all_irqs;
            reinit_cnt++;
        }

        if (hw.req_active != ref.hw_busy || uctx.cpl_cnt != ref.cpl_cnt || uctx.err_cnt != ref.err_cnt) {
            fprintf(stderr,
                    "DIVERGENCE step=%" PRIu64 ": hw_busy=(%d vs %d) cpl=(%d vs %d) err=(%d vs %d)\n",
                    step, (int)hw.req_active, (int)ref.hw_busy,
                    uctx.cpl_cnt, ref.cpl_cnt, uctx.err_cnt, ref.err_cnt);
            return 1;
        }
    }

    printf("PASS mrequest_i2c_diff: steps=%" PRIu64 " req_ok=%" PRIu64 " busy=%" PRIu64
           " hw_cpl=%" PRIu64 " hw_err=%" PRIu64 " reinit=%" PRIu64 "\n",
           total_steps, req_ok, req_busy, hw_cpl, hw_err, reinit_cnt);
    return 0;
}
