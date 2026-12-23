/* @acsl-json {"unit": "utilities_i2c_util", "description": "HAL I2C regacc NACK and master_request failure state reset WP/RTE + revert mutants", "mode": "wp", "wp_args": ["-acsl-import", "test/spec/acsl/hal/utilities/i2c_util/i2c_util_contracts.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["vsf_i2c_regacc_irqhandler", "vsf_i2c_regacc"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "i2c_util_nack_keep_regaddr", "file": "source/hal/utilities/i2c_util/vsf_i2c_util.c", "old": "        i2c_regacc->is_busy = false;\n        i2c_regacc->is_regaddr = false;\n        return VSF_ERR_FAIL;", "new": "        i2c_regacc->is_busy = false;\n        return VSF_ERR_FAIL;"}, {"name": "i2c_util_regaddr_fail_wedged", "file": "source/hal/utilities/i2c_util/vsf_i2c_util.c", "old": "    vsf_err_t err = vsf_i2c_master_request(i2c_regacc->i2c_ptr, i2c_regacc->i2c_addr,\n            VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE,\n            regaddr_len, &i2c_regacc->reg_buf[2 - regaddr_len]);\n    if (err != VSF_ERR_NONE) {\n        i2c_regacc->is_busy = false;\n        i2c_regacc->is_regaddr = false;\n        return err;\n    }", "new": "    vsf_i2c_master_request(i2c_regacc->i2c_ptr, i2c_regacc->i2c_addr,\n            VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE,\n            regaddr_len, &i2c_regacc->reg_buf[2 - regaddr_len]);"}, {"name": "i2c_util_data_fail_wedged", "file": "source/hal/utilities/i2c_util/vsf_i2c_util.c", "old": "        if (err != VSF_ERR_NONE) {\n            i2c_regacc->is_busy = false;\n            return err;\n        }", "new": ""}]} */
#define VSF_I2C_CFG_FUNCTION_RENAME DISABLED
#define __VSF_I2C_UTIL_CLASS_IMPLEMENT

#include "hal/vsf_hal.h"

/*@ ghost extern vsf_i2c_t * const vsf_acsl_i2c_util_instance; */
/*@ ghost extern uint16_t vsf_acsl_i2c_util_addr; */
/*@ ghost extern const vsf_err_t vsf_acsl_i2c_util_req_err; */
/*@ ghost extern unsigned vsf_acsl_i2c_util_req_cnt; */
/*@ ghost extern uint16_t vsf_acsl_i2c_util_last_cnt; */

/*@ requires i2c_ptr == vsf_acsl_i2c_util_instance;
    requires address == vsf_acsl_i2c_util_addr;
    requires count > 0;
    requires \valid_read(buffer_ptr + (0 .. count - 1));
    requires vsf_acsl_i2c_util_req_cnt < 100;
    assigns vsf_acsl_i2c_util_req_cnt, vsf_acsl_i2c_util_last_cnt;
    ensures \result == vsf_acsl_i2c_util_req_err;
    ensures \result == VSF_ERR_NONE ==>
        (vsf_acsl_i2c_util_req_cnt == \old(vsf_acsl_i2c_util_req_cnt) + 1 &&
         vsf_acsl_i2c_util_last_cnt == count);
    ensures \result != VSF_ERR_NONE ==>
        vsf_acsl_i2c_util_req_cnt == \old(vsf_acsl_i2c_util_req_cnt);
*/
extern vsf_err_t vsf_i2c_master_request(vsf_i2c_t *i2c_ptr,
                                        uint16_t address,
                                        vsf_i2c_cmd_t cmd,
                                        uint_fast16_t count,
                                        uint8_t *buffer_ptr);

#include "hal/utilities/i2c_util/vsf_i2c_util.c"
