#include "hal/driver/driver.h"
#include "hal/driver/common/sdio/sdio_probe.h"
#include <stdio.h>
#include <string.h>

typedef struct mock_hw_sdio_t {
    vsf_sdio_t use_as__vsf_sdio_t;
    uint32_t clock_hz;
    bool is_ddr;
    uint8_t bus_width;
    vsf_sdio_irq_mask_t irq_en;
    int req_cnt;
    uint8_t cmds[32];
    uint32_t args[32];
    int fini_cnt;
    vsf_sdio_req_t *last_req;
} mock_hw_sdio_t;

static vsf_err_t mock_sdio_init(vsf_sdio_t *p, vsf_sdio_cfg_t *cfg)
{
    (void)p;
    (void)cfg;
    return VSF_ERR_NONE;
}

static void mock_sdio_fini(vsf_sdio_t *p)
{
    ((mock_hw_sdio_t *)p)->fini_cnt++;
}

static void mock_sdio_irq_enable(vsf_sdio_t *p, vsf_sdio_irq_mask_t mask)
{
    ((mock_hw_sdio_t *)p)->irq_en |= mask;
}

static void mock_sdio_irq_disable(vsf_sdio_t *p, vsf_sdio_irq_mask_t mask)
{
    ((mock_hw_sdio_t *)p)->irq_en &= ~mask;
}

static vsf_sdio_status_t mock_sdio_status(vsf_sdio_t *p)
{
    (void)p;
    vsf_sdio_status_t st = { 0 };
    return st;
}

static vsf_sdio_capability_t mock_sdio_cap(vsf_sdio_t *p)
{
    (void)p;
    vsf_sdio_capability_t cap = {
        .bus_width = SDIO_CAP_BUS_WIDTH_1 | SDIO_CAP_BUS_WIDTH_4 | SDIO_CAP_BUS_WIDTH_8,
        .max_freq_hz = 25000000u,
    };
    return cap;
}

static vsf_err_t mock_sdio_set_clock(vsf_sdio_t *p, uint32_t clock_hz, bool is_ddr)
{
    mock_hw_sdio_t *m = (mock_hw_sdio_t *)p;
    m->clock_hz = clock_hz;
    m->is_ddr = is_ddr;
    return VSF_ERR_NONE;
}

static vsf_err_t mock_sdio_set_bus_width(vsf_sdio_t *p, uint8_t bus_width)
{
    ((mock_hw_sdio_t *)p)->bus_width = bus_width;
    return VSF_ERR_NONE;
}

static vsf_err_t mock_sdio_host_req(vsf_sdio_t *p, vsf_sdio_req_t *req)
{
    mock_hw_sdio_t *m = (mock_hw_sdio_t *)p;
    if (m->req_cnt < 32) {
        m->cmds[m->req_cnt] = req->cmd;
        m->args[m->req_cnt] = req->arg;
    }
    m->req_cnt++;
    m->last_req = req;
    return VSF_ERR_NONE;
}

static const vsf_sdio_op_t s_mock_sdio_op = {
    .init = mock_sdio_init,
    .fini = mock_sdio_fini,
    .irq_enable = mock_sdio_irq_enable,
    .irq_disable = mock_sdio_irq_disable,
    .status = mock_sdio_status,
    .capability = mock_sdio_cap,
    .set_clock = mock_sdio_set_clock,
    .set_bus_width = mock_sdio_set_bus_width,
    .host_request = mock_sdio_host_req,
};

typedef struct test_remap_sdio_t {
    vsf_sdio_t use_as__vsf_sdio_t;
    uint32_t clock_hz;
    bool is_ddr;
    int fini_cnt;
    vsf_sdio_req_t *last_req;
} test_remap_sdio_t;

static void remap_mock_fini(vsf_sdio_t *p)
{
    ((test_remap_sdio_t *)p)->fini_cnt++;
}

static vsf_err_t remap_mock_set_clock(vsf_sdio_t *p, uint32_t clock_hz, bool is_ddr)
{
    test_remap_sdio_t *m = (test_remap_sdio_t *)p;
    m->clock_hz = clock_hz;
    m->is_ddr = is_ddr;
    return VSF_ERR_NONE;
}

static vsf_err_t remap_mock_host_req(vsf_sdio_t *p, vsf_sdio_req_t *req)
{
    ((test_remap_sdio_t *)p)->last_req = req;
    return VSF_ERR_NONE;
}

static const vsf_sdio_op_t s_remap_mock_sdio_op = {
    .fini = remap_mock_fini,
    .set_clock = remap_mock_set_clock,
    .host_request = remap_mock_host_req,
};

#define VSF_SDIO_CFG_IMP_PREFIX                         test_remap
#define VSF_SDIO_CFG_IMP_UPCASE_PREFIX                  TEST_REMAP
#define VSF_SDIO_CFG_IMP_REMAP_PREFIX                   vsf
#define VSF_SDIO_CFG_IMP_EXTERN_OP                      DISABLED
#include "hal/driver/common/sdio/sdio_template.inc"

#ifdef vsf_imp_sdio_fini
#   error "vsf_imp_sdio_fini was not undefined after sdio_template.inc"
#endif
#ifdef vsf_remap_sdio_fini
#   error "vsf_remap_sdio_fini was not undefined after sdio_template.inc"
#endif

static int test_sd_v2_and_spurious_irq(void)
{
    mock_hw_sdio_t hw;
    memset(&hw, 0, sizeof(hw));
    hw.use_as__vsf_sdio_t.op = &s_mock_sdio_op;

    vsf_sdio_probe_t probe;
    memset(&probe, 0xA5, sizeof(probe));
    probe.voltage = SD_OCR_VDD_32_33;
    probe.working_clock_hz = 50000000u; /* clamped to 25MHz */
    probe.bus_width = 4;
    probe.uhs_en = false;

    if (vsf_sdio_probe_start(&hw.use_as__vsf_sdio_t, &probe) != VSF_ERR_NONE ||
        hw.cmds[0] != MMC_GO_IDLE_STATE || hw.clock_hz != 400000u || hw.bus_width != 1) {
        fprintf(stderr, "FAIL sdio_probe_sd_v2[start]\n");
        return 1;
    }

    uint32_t resp[4] = { 0 };
    /* Spurious IRQ without HOST_RESP_DONE while delay_ms == 0 must be ignored */
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, 0, 0, resp) != VSF_ERR_NOT_READY ||
        hw.req_cnt != 1) {
        fprintf(stderr, "FAIL sdio_probe_sd_v2[spurious_irq]: req_cnt=%d\n", hw.req_cnt);
        return 1;
    }

    /* GO_IDLE done -> SEND_IF_COND */
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp) != VSF_ERR_NOT_READY ||
        hw.cmds[1] != SD_SEND_IF_COND) {
        return 1;
    }

    /* SEND_IF_COND done (0x1AA) -> APP_CMD */
    resp[0] = 0x1AA;
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp) != VSF_ERR_NOT_READY ||
        hw.cmds[2] != MMC_APP_CMD || probe.version != SD_VERSION_2) {
        return 1;
    }

    /* APP_CMD done -> ACMD41 */
    resp[0] = R1_APP_CMD;
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp) != VSF_ERR_NOT_READY ||
        hw.cmds[3] != SD_APP_OP_COND) {
        return 1;
    }

    /* ACMD41 done -> ALL_SEND_CID */
    resp[0] = (1u << 31) | (1u << 30) | SD_OCR_VDD_32_33;
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp) != VSF_ERR_NOT_READY ||
        hw.cmds[4] != MMC_ALL_SEND_CID || !probe.high_capacity) {
        return 1;
    }

    /* ALL_SEND_CID -> RELATIVE_ADDR */
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp) != VSF_ERR_NOT_READY ||
        hw.cmds[5] != SD_SEND_RELATIVE_ADDR) {
        return 1;
    }

    /* RELATIVE_ADDR -> SEND_CSD */
    resp[0] = 0x12340000u;
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp) != VSF_ERR_NOT_READY ||
        hw.cmds[6] != MMC_SEND_CSD) {
        return 1;
    }

    /* SEND_CSD (SDv2, READ_BL_LEN=9, C_SIZE=1, DSR_IMP=0) -> SELECT_CARD */
    vsf_sdio_csd_t csd;
    memset(&csd, 0, sizeof(csd));
    csd.sd_v2.CSD_STRUCTURE = 1;
    csd.sd_v2.READ_BL_LEN = 9;
    csd.sd_v2.C_SIZE = 1;
    memcpy(resp, &csd, sizeof(resp));
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp) != VSF_ERR_NOT_READY ||
        hw.cmds[7] != MMC_SELECT_CARD) {
        return 1;
    }

    /* SELECT_CARD -> APP_CMD -> SET_BUS_WIDTH */
    resp[0] = R1_READY_FOR_DATA;
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp) != VSF_ERR_NOT_READY ||
        hw.cmds[8] != MMC_APP_CMD) {
        return 1;
    }
    resp[0] = R1_APP_CMD;
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp) != VSF_ERR_NOT_READY ||
        hw.cmds[9] != SD_APP_SET_BUS_WIDTH) {
        return 1;
    }

    /* SET_BUS_WIDTH -> SET_BLOCKLEN */
    resp[0] = R1_APP_CMD | R1_READY_FOR_DATA | R1_CUR_STATE(R1_STATE_TRAN);
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp) != VSF_ERR_NOT_READY ||
        hw.cmds[10] != MMC_SET_BLOCKLEN || hw.bus_width != 4) {
        return 1;
    }

    /* SET_BLOCKLEN -> delay_ms=1 -> DONE */
    resp[0] = R1_READY_FOR_DATA | R1_CUR_STATE(R1_STATE_TRAN);
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp) != VSF_ERR_NOT_READY ||
        probe.delay_ms != 1 || hw.clock_hz != 25000000u) {
        return 1;
    }
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, 0, 0, resp) != VSF_ERR_NONE) {
        return 1;
    }

    /* 8-bit width on SD card must return VSF_ERR_NOT_SUPPORT */
    probe.bus_width = 8;
    if (vsf_sdio_probe_start(&hw.use_as__vsf_sdio_t, &probe) != VSF_ERR_NONE) {
        return 1;
    }
    resp[0] = 0;
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp) != VSF_ERR_NOT_READY) {
        return 1;
    }
    resp[0] = 0x1AA;
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp) != VSF_ERR_NOT_READY) {
        return 1;
    }
    resp[0] = R1_APP_CMD;
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp) != VSF_ERR_NOT_READY) {
        return 1;
    }
    resp[0] = (1u << 31) | SD_OCR_VDD_32_33;
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp) != VSF_ERR_NOT_READY) {
        return 1;
    }
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp) != VSF_ERR_NOT_READY) {
        return 1;
    }
    resp[0] = 0x22220000u;
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp) != VSF_ERR_NOT_READY) {
        return 1;
    }
    memcpy(resp, &csd, sizeof(resp));
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp) != VSF_ERR_NOT_READY) {
        return 1;
    }
    resp[0] = R1_READY_FOR_DATA;
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp) != VSF_ERR_NOT_SUPPORT) {
        fprintf(stderr, "FAIL sdio_probe_sd_v2[sd_8bit_unsupported]\n");
        return 1;
    }

    printf("PASS sdio_probe_sd_v2\n");
    return 0;
}

static int test_sd_v1_mmc_and_retry_limit(void)
{
    mock_hw_sdio_t hw;
    memset(&hw, 0, sizeof(hw));
    hw.use_as__vsf_sdio_t.op = &s_mock_sdio_op;

    vsf_sdio_probe_t probe = {
        .voltage = SD_OCR_VDD_32_33,
        .working_clock_hz = 20000000u,
        .bus_width = 1,
    };

    if (vsf_sdio_probe_start(&hw.use_as__vsf_sdio_t, &probe) != VSF_ERR_NONE) {
        return 1;
    }
    uint32_t resp[4] = { 0 };
    /* GO_IDLE -> SEND_IF_COND */
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp) != VSF_ERR_NOT_READY) {
        return 1;
    }
    /* SEND_IF_COND fails (SDv1 / MMC) -> falls back to SD_VERSION_1_0 & sends APP_CMD */
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe,
                                  SDIO_IRQ_MASK_HOST_RESP_DONE, SDIO_REQSTS_ERR_MASK, resp) != VSF_ERR_NOT_READY ||
        probe.version != SD_VERSION_1_0 || hw.cmds[2] != MMC_APP_CMD) {
        fprintf(stderr, "FAIL sdio_probe_mmc[sd_v1_fallback]: ver=0x%x cmd=%u\n",
                (unsigned)probe.version, (unsigned)hw.cmds[2]);
        return 1;
    }
    /* APP_CMD -> ACMD41 -> ACMD41 fails -> transitions to MMC_GO_IDLE */
    resp[0] = R1_APP_CMD;
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp) != VSF_ERR_NOT_READY) {
        return 1;
    }
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe,
                                  SDIO_IRQ_MASK_HOST_RESP_DONE, SDIO_REQSTS_ERR_MASK, resp) != VSF_ERR_NOT_READY ||
        probe.delay_ms != 1) {
        return 1;
    }
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, 0, 0, resp) != VSF_ERR_NOT_READY ||
        hw.cmds[4] != MMC_GO_IDLE_STATE) {
        return 1;
    }
    /* MMC GO_IDLE -> MMC_SEND_OP_COND */
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp) != VSF_ERR_NOT_READY ||
        hw.cmds[5] != MMC_SEND_OP_COND) {
        return 1;
    }
    /* MMC_SEND_OP_COND ready -> ALL_SEND_CID -> SET_RELATIVE_ADDR -> SEND_CSD -> SELECT_CARD -> SET_BLOCKLEN */
    resp[0] = (1u << 31) | 0x40000000u;
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp) != VSF_ERR_NOT_READY ||
        hw.cmds[6] != MMC_ALL_SEND_CID) {
        return 1;
    }
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp) != VSF_ERR_NOT_READY ||
        hw.cmds[7] != MMC_SET_RELATIVE_ADDR) {
        return 1;
    }
    resp[0] = R1_READY_FOR_DATA;
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp) != VSF_ERR_NOT_READY ||
        hw.cmds[8] != MMC_SEND_CSD) {
        return 1;
    }
    vsf_sdio_csd_t csd;
    memset(&csd, 0, sizeof(csd));
    csd.mmc.SPEC_VERS = 4;
    csd.sd_v1.READ_BL_LEN = 9;
    csd.sd_v1.C_SIZE = 10;
    csd.sd_v1.C_SIZE_MULT = 2;
    memcpy(resp, &csd, sizeof(resp));
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp) != VSF_ERR_NOT_READY ||
        hw.cmds[9] != MMC_SELECT_CARD) {
        return 1;
    }
    resp[0] = R1_READY_FOR_DATA;
    if (vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp) != VSF_ERR_NOT_READY ||
        hw.cmds[10] != MMC_SET_BLOCKLEN) {
        fprintf(stderr, "FAIL sdio_probe_mmc[select_to_blocklen]: cmd10=%u\n", (unsigned)hw.cmds[10]);
        return 1;
    }

    /* Verify retry limit bounds polling */
    if (vsf_sdio_probe_start(&hw.use_as__vsf_sdio_t, &probe) != VSF_ERR_NONE) {
        return 1;
    }
    resp[0] = 0;
    vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp);
    resp[0] = 0x1AA;
    vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp);
    vsf_err_t err = VSF_ERR_NOT_READY;
    for (int i = 0; i < VSF_SDIO_PROBE_CFG_MAX_RETRY + 5; i++) {
        resp[0] = R1_APP_CMD;
        err = vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp);
        if (err != VSF_ERR_NOT_READY) {
            break;
        }
        resp[0] = 0; /* busy bit clear */
        err = vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, SDIO_IRQ_MASK_HOST_RESP_DONE, 0, resp);
        if (err != VSF_ERR_NOT_READY) {
            break;
        }
        err = vsf_sdio_probe_irqhandler(&hw.use_as__vsf_sdio_t, &probe, 0, 0, resp);
        if (err != VSF_ERR_NOT_READY) {
            break;
        }
    }
    if (err != VSF_ERR_FAIL) {
        fprintf(stderr, "FAIL sdio_probe_mmc[retry_limit]: err=%d\n", (int)err);
        return 1;
    }

    printf("PASS sdio_probe_mmc\n");
    return 0;
}

static int test_sdio_remap_template(void)
{
    test_remap_sdio_t dev;
    memset(&dev, 0, sizeof(dev));
    dev.use_as__vsf_sdio_t.op = &s_remap_mock_sdio_op;

    vsf_sdio_req_t req = { .cmd = MMC_GO_IDLE_STATE, .op = MMC_GO_IDLE_STATE_OP };
    if (test_remap_sdio_set_clock(&dev, 12000000u, true) != VSF_ERR_NONE ||
        !dev.is_ddr || dev.clock_hz != 12000000u ||
        test_remap_sdio_host_request(&dev, &req) != VSF_ERR_NONE ||
        dev.last_req != &req) {
        return 1;
    }
    test_remap_sdio_fini(&dev);
    if (dev.fini_cnt != 1) {
        return 1;
    }

    printf("PASS sdio_template_remap\n");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        return test_sd_v2_and_spurious_irq() | test_sd_v1_mmc_and_retry_limit() | test_sdio_remap_template();
    }
    if (strcmp(argv[1], "sd_v2") == 0) return test_sd_v2_and_spurious_irq();
    if (strcmp(argv[1], "mmc_fallback") == 0) return test_sd_v1_mmc_and_retry_limit();
    if (strcmp(argv[1], "remap") == 0) return test_sdio_remap_template();
    return 2;
}
