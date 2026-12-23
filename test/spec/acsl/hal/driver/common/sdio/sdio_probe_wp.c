/* @acsl-json {"unit": "driver_sdio_probe", "description": "HAL SDIO probe start state reset, clock clamp, and bus-width capability WP/RTE", "mode": "wp", "cpp_args": ["-DVSF_SDIO_PROBE_CFG_PROTECT_LEVEL=none", "-DVSF_SDIO_PROBE_CFG_ISR_PROTECT_EN=DISABLED"], "wp_args": ["-acsl-import", "test/spec/acsl/hal/driver/common/sdio/sdio_probe_contracts.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["vsf_sdio_probe_start"], "provers": "qed,alt-ergo,z3", "timeout": 10, "mutants": [{"name": "sdio_probe_start_stale_retry", "file": "source/hal/driver/common/sdio/sdio_probe.c", "old": "    probe->r1_expected_card_status = 0;\n    probe->retry_cnt = 0;", "new": "    probe->r1_expected_card_status = 0;"}, {"name": "sdio_probe_start_stale_version", "file": "source/hal/driver/common/sdio/sdio_probe.c", "old": "    probe->delay_ms = 0;\n    probe->version = 0;", "new": "    probe->delay_ms = 0;"}]} */
#define VSF_SDIO_CFG_FUNCTION_RENAME DISABLED
#define __VSF_SDIO_PROBE_CLASS_IMPLEMENT

#include "hal/vsf_hal.h"
#include "hal/driver/driver.h"
#include "hal/driver/common/template/vsf_template_sdio.h"
#include "hal/driver/common/sdio/sdio_probe.h"

/*@ ghost extern vsf_sdio_t * const vsf_acsl_sdio_instance; */
/*@ ghost extern vsf_sdio_capability_t vsf_acsl_sdio_cap; */
/*@ ghost extern const vsf_err_t vsf_acsl_sdio_req_err; */
/*@ ghost extern uint8_t vsf_acsl_sdio_last_cmd; */
/*@ ghost extern uint32_t vsf_acsl_sdio_req_cnt; */
/*@ ghost extern uint32_t vsf_acsl_sdio_last_clk; */
/*@ ghost extern uint8_t vsf_acsl_sdio_last_width; */

/*@ requires sdio_ptr == vsf_acsl_sdio_instance;
    assigns \nothing;
    ensures \result == vsf_acsl_sdio_cap;
*/
extern vsf_sdio_capability_t vsf_sdio_capability(vsf_sdio_t *sdio_ptr);

/*@ requires sdio_ptr == vsf_acsl_sdio_instance;
    assigns vsf_acsl_sdio_last_clk;
    ensures vsf_acsl_sdio_last_clk == clock_hz;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_sdio_set_clock(vsf_sdio_t *sdio_ptr, uint32_t clock_hz, bool is_ddr);

/*@ requires sdio_ptr == vsf_acsl_sdio_instance;
    assigns vsf_acsl_sdio_last_width;
    ensures vsf_acsl_sdio_last_width == bus_width;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_sdio_set_bus_width(vsf_sdio_t *sdio_ptr, uint8_t bus_width);

/*@ requires sdio_ptr == vsf_acsl_sdio_instance;
    assigns \nothing;
*/
extern void vsf_sdio_irq_enable(vsf_sdio_t *sdio_ptr, vsf_sdio_irq_mask_t irq_mask);

/*@ requires sdio_ptr == vsf_acsl_sdio_instance;
    requires \valid_read(req);
    requires vsf_acsl_sdio_req_cnt < 0xFFFFFFFFu;
    assigns vsf_acsl_sdio_last_cmd, vsf_acsl_sdio_req_cnt;
    ensures vsf_acsl_sdio_last_cmd == req->cmd;
    ensures vsf_acsl_sdio_req_cnt == \old(vsf_acsl_sdio_req_cnt) + 1;
    ensures \result == vsf_acsl_sdio_req_err;
*/
extern vsf_err_t vsf_sdio_host_request(vsf_sdio_t *sdio_ptr, vsf_sdio_req_t *req);

#include "hal/driver/common/sdio/sdio_probe.c"
