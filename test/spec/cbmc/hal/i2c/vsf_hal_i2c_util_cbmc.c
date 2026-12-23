/* @cbmc-json {"name": "vsf_hal_i2c_util", "group": "hal", "sources": ["source/hal/driver/common/i2c/i2c_common.c", "source/hal/utilities/i2c_util/vsf_i2c_util.c"], "flags": ["-std=gnu11"], "unwind": 2, "cfg": "hal", "lower_plooc": true} */
/* Direct-link CBMC proof for real VSF HAL I2C register-access utility:
 *   - hal/utilities/i2c_util/vsf_i2c_util.c
 *   - hal/driver/common/i2c/i2c_common.c
 *
 * Verifies NACK/abort clears both is_busy and is_regaddr (preventing stale
 * completion from firing a data-phase master_request), regaddr-phase and
 * data-phase master_request failures propagate the error and clear is_busy /
 * is_regaddr for both read and write directions, and subsequent regacc cycles
 * recover cleanly without hitting !is_busy assertions. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VSF_I2C_CFG_FUNCTION_RENAME DISABLED
#define __VSF_I2C_UTIL_CLASS_IMPLEMENT
#include "hal/vsf_hal.h"

typedef struct mock_util_i2c_t {
    vsf_i2c_t use_as__vsf_i2c_t;
    vsf_err_t next_req_err;
    uint32_t req_cnt;
    uint16_t last_addr;
    vsf_i2c_cmd_t last_cmd;
    uint_fast16_t last_cnt;
} mock_util_i2c_t;

static vsf_err_t __mock_i2c_master_req(vsf_i2c_t *p, uint16_t addr, vsf_i2c_cmd_t cmd,
                                       uint_fast16_t cnt, uint8_t *buf)
{
    (void)buf;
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
    return VSF_ERR_NONE;
}

static const vsf_i2c_op_t __mock_i2c_op = {
    .master_request = __mock_i2c_master_req,
};

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

int main(void)
{
    mock_util_i2c_t hw = { .use_as__vsf_i2c_t.op = &__mock_i2c_op };
    uint8_t addr_len = (__nondet_u8() & 1u) ? 2u : 1u;
    bool is_read = (__nondet_u8() & 1u) != 0u;
    uint8_t scenario = __nondet_u8();
    __CPROVER_assume(scenario <= 2u);

    vsf_i2c_regacc_t regacc = {
        .i2c_ptr = &hw.use_as__vsf_i2c_t,
        .i2c_addr = 0x50u,
        .reg_addr_len = addr_len,
    };
    uint8_t buf[2] = { 0x11u, 0x22u };

    if (scenario == 0u) {
        /* 1. NACK clears both is_busy and is_regaddr; stale completion is harmless. */
        __CPROVER_assert(VSF_ERR_NONE == vsf_i2c_regacc(&regacc, 0x42u, is_read, buf, sizeof(buf)),
                         "regacc starts cleanly");
        __CPROVER_assert(regacc.is_busy && regacc.is_regaddr && (hw.req_cnt == 1u),
                         "regacc enters regaddr busy state");
        __CPROVER_assert(VSF_ERR_FAIL == vsf_i2c_regacc_irqhandler(&regacc, VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK),
                         "NACK returns VSF_ERR_FAIL");
        __CPROVER_assert(!regacc.is_busy && !regacc.is_regaddr, "NACK clears is_busy and is_regaddr");
        __CPROVER_assert(VSF_ERR_NONE == vsf_i2c_regacc_irqhandler(&regacc, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE),
                         "stale completion after NACK returns VSF_ERR_NONE");
        __CPROVER_assert(hw.req_cnt == 1u, "stale completion does not issue data-phase request");
    } else if (scenario == 1u) {
        /* 2. Regaddr-phase master_request error clears busy/regaddr and returns error. */
        hw.next_req_err = VSF_ERR_BUSY;
        __CPROVER_assert(VSF_ERR_BUSY == vsf_i2c_regacc(&regacc, 0x10u, is_read, buf, 1u),
                         "regaddr error propagated");
        __CPROVER_assert(!regacc.is_busy && !regacc.is_regaddr && (hw.req_cnt == 0u),
                         "regaddr error resets is_busy and is_regaddr");
    } else {
        /* 3. Data-phase master_request error clears busy/regaddr for read and write. */
        __CPROVER_assert(VSF_ERR_NONE == vsf_i2c_regacc(&regacc, 0x42u, is_read, buf, sizeof(buf)),
                         "regaddr start succeeds");
        hw.next_req_err = VSF_ERR_FAIL;
        __CPROVER_assert(VSF_ERR_FAIL == vsf_i2c_regacc_irqhandler(&regacc, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE),
                         "data-phase error propagated");
        __CPROVER_assert(!regacc.is_busy && !regacc.is_regaddr,
                         "data-phase error resets is_busy and is_regaddr");
    }

    /* Subsequent full register transfer cycle recovers cleanly without tripping !is_busy. */
    __CPROVER_assert(VSF_ERR_NONE == vsf_i2c_regacc(&regacc, 0x01u, is_read, buf, 1u),
                     "retry regacc succeeds after failure");
    __CPROVER_assert(VSF_ERR_NOT_READY == vsf_i2c_regacc_irqhandler(&regacc, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE),
                     "retry advances to data phase");
    __CPROVER_assert(VSF_ERR_NONE == vsf_i2c_regacc_irqhandler(&regacc, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE),
                     "retry completes cleanly");
    __CPROVER_assert(!regacc.is_busy && !regacc.is_regaddr, "completed cycle leaves idle state");
    return 0;
}
