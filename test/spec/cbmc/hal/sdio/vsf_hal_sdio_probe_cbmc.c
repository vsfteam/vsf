/* @cbmc cfg=hal unwind=4 lower_plooc=true extra_args=-DVSF_HAL_USE_SDIO=1,-DVSF_SDIO_PROBE_CFG_MAX_RETRY=2,-DVSF_SDIO_PROBE_CFG_PROTECT_LEVEL=none,-DVSF_SDIO_PROBE_CFG_ISR_PROTECT_EN=0,-std=gnu11 sources=source/hal/driver/common/sdio/sdio_common.c,source/hal/driver/common/sdio/sdio_probe.c */
/* Direct-link CBMC proof for real VSF HAL SDIO probe & template dispatch:
 *   - hal/driver/common/sdio/sdio_probe.c
 *   - hal/driver/common/sdio/sdio_common.c
 *   - hal/driver/common/sdio/sdio_template.inc + vsf_template_sdio.h
 *
 * Verifies state reset on vsf_sdio_probe_start, spurious IRQ rejection, SDv2
 * 4-bit probe flow & 8-bit SD rejection, SDv1/MMC fallback (skipping SD bus
 * width cmd and honoring retry bounds), and sdio_template remap/fini macros. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define VSF_SDIO_CFG_FUNCTION_RENAME DISABLED
#define __VSF_SDIO_PROBE_CLASS_IMPLEMENT
#include "hal/vsf_hal.h"
#include "hal/driver/common/sdio/sdio_probe.h"

typedef struct mock_hw_sdio_t {
    vsf_sdio_t use_as__vsf_sdio_t;
    uint32_t clock_hz;
    bool is_ddr;
    uint8_t bus_width;
    vsf_sdio_irq_mask_t irq_en;
    uint32_t req_cnt;
    uint8_t last_cmd;
    uint32_t fini_cnt;
    vsf_sdio_req_t *last_req;
} mock_hw_sdio_t;

static vsf_err_t __mock_sdio_init(vsf_sdio_t *p, vsf_sdio_cfg_t *cfg)
{
    (void)p;
    (void)cfg;
    return VSF_ERR_NONE;
}

static void __mock_sdio_fini(vsf_sdio_t *p)
{
    ((mock_hw_sdio_t *)p)->fini_cnt++;
}

static void __mock_sdio_irq_enable(vsf_sdio_t *p, vsf_sdio_irq_mask_t mask)
{
    ((mock_hw_sdio_t *)p)->irq_en |= mask;
}

static void __mock_sdio_irq_disable(vsf_sdio_t *p, vsf_sdio_irq_mask_t mask)
{
    ((mock_hw_sdio_t *)p)->irq_en &= ~mask;
}

static vsf_sdio_status_t __mock_sdio_status(vsf_sdio_t *p)
{
    (void)p;
    vsf_sdio_status_t st = { 0 };
    return st;
}

static vsf_sdio_capability_t __mock_sdio_cap(vsf_sdio_t *p)
{
    (void)p;
    vsf_sdio_capability_t cap = {
        .bus_width = SDIO_CAP_BUS_WIDTH_1 | SDIO_CAP_BUS_WIDTH_4 | SDIO_CAP_BUS_WIDTH_8,
        .max_freq_hz = 25000000u,
    };
    return cap;
}

static vsf_err_t __mock_sdio_set_clock(vsf_sdio_t *p, uint32_t clock_hz, bool is_ddr)
{
    mock_hw_sdio_t *m = (mock_hw_sdio_t *)p;
    m->clock_hz = clock_hz;
    m->is_ddr = is_ddr;
    return VSF_ERR_NONE;
}

static vsf_err_t __mock_sdio_set_bus_width(vsf_sdio_t *p, uint8_t bus_width)
{
    ((mock_hw_sdio_t *)p)->bus_width = bus_width;
    return VSF_ERR_NONE;
}

static vsf_err_t __mock_sdio_host_req(vsf_sdio_t *p, vsf_sdio_req_t *req)
{
    mock_hw_sdio_t *m = (mock_hw_sdio_t *)p;
    m->req_cnt++;
    m->last_cmd = req->cmd;
    m->last_req = req;
    return VSF_ERR_NONE;
}

static const vsf_sdio_op_t __mock_sdio_op = {
    .init = __mock_sdio_init,
    .fini = __mock_sdio_fini,
    .irq_enable = __mock_sdio_irq_enable,
    .irq_disable = __mock_sdio_irq_disable,
    .status = __mock_sdio_status,
    .capability = __mock_sdio_cap,
    .set_clock = __mock_sdio_set_clock,
    .set_bus_width = __mock_sdio_set_bus_width,
    .host_request = __mock_sdio_host_req,
};

typedef mock_hw_sdio_t test_remap_sdio_t;

#define VSF_SDIO_CFG_IMP_PREFIX         test_remap
#define VSF_SDIO_CFG_IMP_UPCASE_PREFIX  TEST_REMAP
#define VSF_SDIO_CFG_IMP_REMAP_PREFIX   vsf
#define VSF_SDIO_CFG_IMP_EXTERN_OP      DISABLED
#include "hal/driver/common/sdio/sdio_template.inc"

#ifdef vsf_imp_sdio_fini
#   error "vsf_imp_sdio_fini was not undefined after sdio_template.inc"
#endif

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static void __verify_sd_v2_and_8bit_reject(uint8_t bus_width)
{
    mock_hw_sdio_t hw = { .use_as__vsf_sdio_t.op = &__mock_sdio_op };
    vsf_sdio_probe_t probe = {
        .voltage = SD_OCR_VDD_32_33,
        .working_clock_hz = 50000000u,
        .bus_width = bus_width,
        .delay_ms = 7u,
        .retry_cnt = 99u,
        .is_to_retry = 1u,
        .is_to_ignore_fail = 1u,
    };
    uint32_t resp[4] = { 0 };

    __CPROVER_assert(VSF_ERR_NONE == vsf_sdio_probe_start(&hw.use_as__vsf_sdio_t, &probe), "probe start ok");
    __CPROVER_assert((probe.working_clock_hz == 25000000u) && (probe.delay_ms == 0u) && (probe.retry_cnt == 0u),
                     "probe_start clamps clock and resets stale state");

    /* Spurious IRQ without HOST_RESP_DONE while delay_ms == 0 must be ignored */
    __CPROVER_assert(VSF_ERR_NOT_READY == vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, 0, 0, resp),
                     "spurious IRQ returns NOT_READY");
    __CPROVER_assert(hw.req_cnt == 1u, "spurious IRQ does not advance state machine");

    __CPROVER_assert(VSF_ERR_NOT_READY == vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe,
                     SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp), "GO_IDLE -> SEND_IF_COND");
    __CPROVER_assert(hw.last_cmd == SD_SEND_IF_COND, "sent SD_SEND_IF_COND");

    resp[0] = 0x1AAu;
    __CPROVER_assert(VSF_ERR_NOT_READY == vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe,
                     SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp), "SEND_IF_COND -> APP_CMD");
    __CPROVER_assert((probe.version == SD_VERSION_2) && (hw.last_cmd == MMC_APP_CMD), "detected SDv2");

    resp[0] = R1_APP_CMD;
    __CPROVER_assert(VSF_ERR_NOT_READY == vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe,
                     SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp), "APP_CMD -> ACMD41");

    resp[0] = (1u << 31) | (1u << 30) | SD_OCR_VDD_32_33;
    __CPROVER_assert(VSF_ERR_NOT_READY == vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe,
                     SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp), "ACMD41 -> ALL_SEND_CID");
    __CPROVER_assert(probe.high_capacity && (hw.last_cmd == MMC_ALL_SEND_CID), "detected SDHC");

    __CPROVER_assert(VSF_ERR_NOT_READY == vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe,
                     SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp), "CID -> RELATIVE_ADDR");
    resp[0] = 0x12340000u;
    __CPROVER_assert(VSF_ERR_NOT_READY == vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe,
                     SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp), "RCA -> SEND_CSD");

    vsf_sdio_csd_t csd = { 0 };
    csd.sd_v2.CSD_STRUCTURE = 1u;
    csd.sd_v2.READ_BL_LEN = 9u;
    csd.sd_v2.C_SIZE = 1u;
    memcpy(resp, &csd, sizeof(resp));
    __CPROVER_assert(VSF_ERR_NOT_READY == vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe,
                     SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp), "CSD -> SELECT_CARD");

    resp[0] = R1_READY_FOR_DATA;
    vsf_err_t sel_ret = vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe,
                                                  SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp);
    if (bus_width == 8u) {
        __CPROVER_assert(sel_ret == VSF_ERR_NOT_SUPPORT, "8-bit SD bus width rejected");
        return;
    }

    __CPROVER_assert((sel_ret == VSF_ERR_NOT_READY) && (hw.last_cmd == MMC_APP_CMD), "SELECT -> APP_CMD");
    resp[0] = R1_APP_CMD;
    __CPROVER_assert(VSF_ERR_NOT_READY == vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe,
                     SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp), "APP_CMD -> SET_BUS_WIDTH");
    resp[0] = R1_APP_CMD | R1_READY_FOR_DATA | R1_CUR_STATE(R1_STATE_TRAN);
    __CPROVER_assert(VSF_ERR_NOT_READY == vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe,
                     SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp), "SET_BUS_WIDTH -> SET_BLOCKLEN");
    __CPROVER_assert((hw.bus_width == 4u) && (hw.last_cmd == MMC_SET_BLOCKLEN), "4-bit bus width applied");

    resp[0] = R1_READY_FOR_DATA | R1_CUR_STATE(R1_STATE_TRAN);
    __CPROVER_assert(VSF_ERR_NOT_READY == vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe,
                     SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp), "SET_BLOCKLEN -> delay");
    __CPROVER_assert((probe.delay_ms == 1u) && (hw.clock_hz == 25000000u), "working clock configured");
    __CPROVER_assert(VSF_ERR_NONE == vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, 0, 0, resp),
                     "SDv2 probe finishes cleanly");
}

static void __verify_mmc_fallback_and_retry_limit(bool hit_retry_limit)
{
    mock_hw_sdio_t hw = { .use_as__vsf_sdio_t.op = &__mock_sdio_op };
    vsf_sdio_probe_t probe = {
        .voltage = SD_OCR_VDD_32_33,
        .working_clock_hz = 20000000u,
        .bus_width = 1u,
    };
    uint32_t resp[4] = { 0 };

    __CPROVER_assert(VSF_ERR_NONE == vsf_sdio_probe_start(&hw.use_as__vsf_sdio_t, &probe), "mmc start ok");
    __CPROVER_assert(VSF_ERR_NOT_READY == vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe,
                     SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp), "GO_IDLE -> SEND_IF_COND");

    if (hit_retry_limit) {
        resp[0] = 0x1AAu;
        __CPROVER_assert(VSF_ERR_NOT_READY == vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe,
                         SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp), "SEND_IF_COND -> APP_CMD");
        vsf_err_t err = VSF_ERR_NOT_READY;
        for (uint8_t i = 0u; i < (uint8_t)(VSF_SDIO_PROBE_CFG_MAX_RETRY + 1u); i++) {
            resp[0] = R1_APP_CMD;
            err = vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp);
            if (err != VSF_ERR_NOT_READY) { break; }
            resp[0] = 0u;
            err = vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp);
            if (err != VSF_ERR_NOT_READY) { break; }
            err = vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, 0, 0, resp);
            if (err != VSF_ERR_NOT_READY) { break; }
        }
        __CPROVER_assert(err == VSF_ERR_FAIL, "retry limit bounds ACMD41 polling");
        return;
    }

    __CPROVER_assert(VSF_ERR_NOT_READY == vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe,
                     SDIO_IRQ_MASK_HOST_RESP_DONE, SDIO_REQSTS_ERR_MASK, resp), "SEND_IF_COND fail -> SDv1");
    __CPROVER_assert((probe.version == SD_VERSION_1_0) && (hw.last_cmd == MMC_APP_CMD), "SDv1 fallback");

    resp[0] = R1_APP_CMD;
    __CPROVER_assert(VSF_ERR_NOT_READY == vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe,
                     SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp), "APP_CMD -> ACMD41");
    __CPROVER_assert(VSF_ERR_NOT_READY == vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe,
                     SDIO_IRQ_MASK_HOST_RESP_DONE, SDIO_REQSTS_ERR_MASK, resp), "ACMD41 fail -> MMC delay");
    __CPROVER_assert(VSF_ERR_NOT_READY == vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, 0, 0, resp),
                     "delay -> MMC_GO_IDLE");
    __CPROVER_assert(hw.last_cmd == MMC_GO_IDLE_STATE, "MMC GO_IDLE issued");

    __CPROVER_assert(VSF_ERR_NOT_READY == vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe,
                     SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp), "GO_IDLE -> MMC_SEND_OP_COND");
    resp[0] = (1u << 31) | 0x40000000u;
    __CPROVER_assert(VSF_ERR_NOT_READY == vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe,
                     SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp), "CMD1 -> ALL_SEND_CID");
    __CPROVER_assert(VSF_ERR_NOT_READY == vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe,
                     SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp), "CID -> MMC_SET_RELATIVE_ADDR");
    __CPROVER_assert(hw.last_cmd == MMC_SET_RELATIVE_ADDR, "MMC SET_RELATIVE_ADDR issued");

    resp[0] = R1_READY_FOR_DATA;
    __CPROVER_assert(VSF_ERR_NOT_READY == vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe,
                     SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp), "RCA -> SEND_CSD");
    vsf_sdio_csd_t csd = { 0 };
    csd.mmc.SPEC_VERS = 4u;
    csd.sd_v1.READ_BL_LEN = 9u;
    csd.sd_v1.C_SIZE = 10u;
    csd.sd_v1.C_SIZE_MULT = 2u;
    memcpy(resp, &csd, sizeof(resp));
    __CPROVER_assert(VSF_ERR_NOT_READY == vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe,
                     SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp), "CSD -> SELECT_CARD");
    resp[0] = R1_READY_FOR_DATA;
    __CPROVER_assert(VSF_ERR_NOT_READY == vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe,
                     SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp), "MMC SELECT_CARD -> SET_BLOCKLEN");
    __CPROVER_assert(hw.last_cmd == MMC_SET_BLOCKLEN, "MMC skips SD bus width and issues SET_BLOCKLEN");
}

int main(void)
{
    uint8_t scenario = __nondet_u8();
    __CPROVER_assume(scenario <= 4u);

    if (scenario <= 1u) {
        __verify_sd_v2_and_8bit_reject((scenario == 0u) ? 4u : 8u);
    } else if (scenario <= 3u) {
        __verify_mmc_fallback_and_retry_limit(scenario == 3u);
    } else {
        mock_hw_sdio_t dev = { .use_as__vsf_sdio_t.op = &__mock_sdio_op };
        vsf_sdio_req_t req = { .cmd = MMC_GO_IDLE_STATE, .op = MMC_GO_IDLE_STATE_OP };
        __CPROVER_assert(VSF_ERR_NONE == test_remap_sdio_set_clock((test_remap_sdio_t *)&dev, 12000000u, true),
                         "remap set_clock succeeds");
        __CPROVER_assert(dev.is_ddr && (dev.clock_hz == 12000000u), "remap set_clock forwarded");
        __CPROVER_assert(VSF_ERR_NONE == test_remap_sdio_host_request((test_remap_sdio_t *)&dev, &req),
                         "remap host_request succeeds");
        __CPROVER_assert(dev.last_req == &req, "remap host_request forwarded");
        test_remap_sdio_fini((test_remap_sdio_t *)&dev);
        __CPROVER_assert(dev.fini_cnt == 1u, "remap sdio_fini forwarded");
    }

    return 0;
}
