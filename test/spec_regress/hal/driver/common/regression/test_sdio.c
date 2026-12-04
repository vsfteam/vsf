#include "hal/driver/driver.h"
#include "hal/driver/common/sdio/sdio_probe.h"
#include <stdio.h>
#include <string.h>

extern bool g_vsf_test_irq_disabled;

typedef struct mock_sdio_host_t {
    vsf_sdio_t use_as__vsf_sdio_t;
    uint8_t cmds[64];
    uint32_t args[64];
    int cmd_cnt;
    uint8_t last_cmd;
    uint32_t last_arg;
    bool host_req_seen_irq_disabled;
    bool prev_was_cmd55;
    bool saw_bare_acmd6;
    bool saw_sd_8bit_acmd6;
    bool saw_mmc_cmd0_after_select;
    bool saw_select_card;
} mock_sdio_host_t;

static vsf_sdio_capability_t mock_capability(vsf_sdio_t *sdio_ptr)
{
    (void)sdio_ptr;
    vsf_sdio_capability_t cap;
    memset(&cap, 0, sizeof(cap));
    cap.max_freq_hz = 50 * 1000 * 1000;
    cap.bus_width = SDIO_CAP_BUS_WIDTH_1 | SDIO_CAP_BUS_WIDTH_4 | SDIO_CAP_BUS_WIDTH_8;
    return cap;
}

static vsf_err_t mock_set_clock(vsf_sdio_t *sdio_ptr, uint32_t clock_hz, bool is_ddr)
{
    (void)sdio_ptr; (void)clock_hz; (void)is_ddr;
    return VSF_ERR_NONE;
}

static vsf_err_t mock_set_bus_width(vsf_sdio_t *sdio_ptr, uint8_t bus_width)
{
    (void)sdio_ptr; (void)bus_width;
    return VSF_ERR_NONE;
}

static void mock_irq_enable(vsf_sdio_t *sdio_ptr, vsf_sdio_irq_mask_t irq_mask)
{
    (void)sdio_ptr; (void)irq_mask;
}

static vsf_err_t mock_host_request(vsf_sdio_t *sdio_ptr, vsf_sdio_req_t *req)
{
    mock_sdio_host_t *h = (mock_sdio_host_t *)sdio_ptr;
    if (g_vsf_test_irq_disabled) {
        h->host_req_seen_irq_disabled = true;
    }
    if (h->cmd_cnt < 64) {
        h->cmds[h->cmd_cnt] = req->cmd;
        h->args[h->cmd_cnt] = req->arg;
    }
    h->cmd_cnt++;
    h->last_cmd = req->cmd;
    h->last_arg = req->arg;

    if (h->saw_select_card && req->cmd == MMC_GO_IDLE_STATE) {
        h->saw_mmc_cmd0_after_select = true;
    }
    if (req->cmd == MMC_SELECT_CARD) {
        h->saw_select_card = true;
    }
    if (req->cmd == SD_APP_SET_BUS_WIDTH) {
        if (!h->prev_was_cmd55) {
            h->saw_bare_acmd6 = true;
        }
        if (req->arg == SD_BUS_WIDTH_8) {
            h->saw_sd_8bit_acmd6 = true;
        }
    }
    h->prev_was_cmd55 = (req->cmd == MMC_APP_CMD);
    return VSF_ERR_NONE;
}

static vsf_sdio_op_t s_mock_op = {
    .capability = mock_capability,
    .set_clock = mock_set_clock,
    .set_bus_width = mock_set_bus_width,
    .irq_enable = mock_irq_enable,
    .host_request = mock_host_request,
};

static void init_host(mock_sdio_host_t *h)
{
    memset(h, 0, sizeof(*h));
    h->use_as__vsf_sdio_t.op = &s_mock_op;
}

typedef enum {
    CARD_SDV2,
    CARD_SDV1,
    CARD_MMC,
} card_kind_t;

static vsf_err_t run_probe(mock_sdio_host_t *h, vsf_sdio_probe_t *probe, card_kind_t kind,
                           bool fail_acmd6_r1, bool always_busy, int max_steps)
{
    vsf_err_t err = vsf_sdio_probe_start(&h->use_as__vsf_sdio_t, probe);
    if (err != VSF_ERR_NONE) {
        return err;
    }
    bool in_tran = false;
    for (int step = 0; step < max_steps; step++) {
        uint32_t resp[4] = { 0 };
        vsf_sdio_reqsts_t sts = SDIO_REQSTS_DONE;
        vsf_sdio_irq_mask_t mask = SDIO_IRQ_MASK_HOST_RESP_DONE;

        if (probe->delay_ms > 0) {
            mask = (vsf_sdio_irq_mask_t)0;
            sts = (vsf_sdio_reqsts_t)0;
        } else {
            uint8_t cmd = h->last_cmd;
            if (cmd == SD_SEND_IF_COND) {
                if (kind == CARD_SDV2) {
                    resp[0] = 0x1AA;
                } else {
                    sts = SDIO_REQSTS_ERR_RESP_NONE;
                }
            } else if (cmd == MMC_APP_CMD) {
                resp[0] = R1_APP_CMD | R1_READY_FOR_DATA | (in_tran ? R1_CUR_STATE(R1_STATE_TRAN) : R1_CUR_STATE(R1_STATE_IDLE));
            } else if (cmd == SD_APP_OP_COND) {
                if (kind == CARD_MMC) {
                    sts = SDIO_REQSTS_ERR_RESP_NONE;
                } else if (always_busy) {
                    resp[0] = 0x00FF8000UL;
                } else {
                    resp[0] = (1UL << 31) | (kind == CARD_SDV2 ? (1UL << 30) : 0) | 0x00FF8000UL;
                }
            } else if (cmd == MMC_SEND_OP_COND) {
                if (always_busy) {
                    resp[0] = 0x00FF8000UL;
                } else {
                    resp[0] = (1UL << 31) | 0x40FF8000UL;
                }
            } else if (cmd == SD_SEND_RELATIVE_ADDR) {
                resp[0] = 0x12340000UL;
            } else if (cmd == MMC_SEND_CSD) {
                vsf_sdio_csd_t csd;
                memset(&csd, 0, sizeof(csd));
                csd.sd_v2.READ_BL_LEN = 9;
                if (kind == CARD_SDV2) {
                    csd.sd_v2.CSD_STRUCTURE = 1;
                    csd.sd_v2.C_SIZE = 100;
                } else {
                    csd.sd_v1.C_SIZE = 100;
                    csd.sd_v1.C_SIZE_MULT = 2;
                }
                memcpy(resp, &csd, sizeof(resp));
            } else if (cmd == MMC_SELECT_CARD) {
                resp[0] = R1_READY_FOR_DATA | R1_CUR_STATE(R1_STATE_TRAN);
                in_tran = true;
            } else if (cmd == SD_APP_SET_BUS_WIDTH) {
                if (fail_acmd6_r1) {
                    resp[0] = 0;
                } else {
                    resp[0] = R1_APP_CMD | R1_READY_FOR_DATA | R1_CUR_STATE(R1_STATE_TRAN);
                }
            } else if (cmd == MMC_SET_BLOCKLEN) {
                resp[0] = R1_READY_FOR_DATA | R1_CUR_STATE(R1_STATE_TRAN);
            }
        }

        err = vsf_sdio_probe_irqhandler(&h->use_as__vsf_sdio_t, probe, mask, sts, resp);
        if (err != VSF_ERR_NOT_READY) {
            return err;
        }
    }
    return VSF_ERR_NOT_READY;
}

static int test_mmc_full(void)
{
    mock_sdio_host_t h;
    vsf_sdio_probe_t probe;
    init_host(&h);
    memset(&probe, 0, sizeof(probe));
    probe.voltage = SD_OCR_VDD_32_33;
    probe.working_clock_hz = 25 * 1000 * 1000;
    probe.bus_width = 4;

    vsf_err_t err = run_probe(&h, &probe, CARD_MMC, false, false, 40);
    if (err != VSF_ERR_NONE || h.saw_mmc_cmd0_after_select || !IS_MMC(probe.version)) {
        fprintf(stderr, "FAIL sdio_probe_mmc_full: err=%d cmd0_after_select=%d version=0x%x cmds=%d\n",
                (int)err, (int)h.saw_mmc_cmd0_after_select, (unsigned)probe.version, h.cmd_cnt);
        return 1;
    }
    for (int i = 0; i < h.cmd_cnt && i < 64; i++) {
        if (h.cmds[i] == SD_APP_SET_BUS_WIDTH) {
            fprintf(stderr, "FAIL sdio_probe_mmc_full: sent SD ACMD6 to MMC card!\n");
            return 1;
        }
    }
    printf("PASS sdio_probe_mmc_full\n");
    return 0;
}

static int test_sdv1_cmd8(void)
{
    mock_sdio_host_t h;
    vsf_sdio_probe_t probe;
    init_host(&h);
    memset(&probe, 0, sizeof(probe));
    probe.voltage = SD_OCR_VDD_32_33;
    probe.working_clock_hz = 25 * 1000 * 1000;
    probe.bus_width = 4;

    vsf_err_t err = run_probe(&h, &probe, CARD_SDV1, false, false, 40);
    if (err != VSF_ERR_NONE || !IS_SD(probe.version) || probe.version == SD_VERSION_2) {
        fprintf(stderr, "FAIL sdio_probe_sdv1_cmd8: err=%d version=0x%x\n", (int)err, (unsigned)probe.version);
        return 1;
    }
    printf("PASS sdio_probe_sdv1_cmd8\n");
    return 0;
}

static int test_retry_leak(void)
{
    mock_sdio_host_t h;
    vsf_sdio_probe_t probe;
    init_host(&h);
    memset(&probe, 0, sizeof(probe));
    probe.voltage = SD_OCR_VDD_32_33;
    probe.working_clock_hz = 25 * 1000 * 1000;
    probe.bus_width = 4;

    vsf_err_t err = run_probe(&h, &probe, CARD_SDV2, true, false, 40);
    if (err != VSF_ERR_FAIL || h.saw_bare_acmd6) {
        fprintf(stderr, "FAIL sdio_probe_retry_leak: err=%d saw_bare_acmd6=%d\n",
                (int)err, (int)h.saw_bare_acmd6);
        return 1;
    }
    printf("PASS sdio_probe_retry_leak\n");
    return 0;
}

static int test_reprobe_clean(void)
{
    mock_sdio_host_t h;
    vsf_sdio_probe_t probe;
    init_host(&h);
    memset(&probe, 0, sizeof(probe));
    probe.voltage = SD_OCR_VDD_32_33;
    probe.working_clock_hz = 25 * 1000 * 1000;
    probe.bus_width = 4;

    vsf_err_t e1 = run_probe(&h, &probe, CARD_SDV2, false, false, 40);
    if (e1 != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL sdio_probe_reprobe_clean[run1]: err=%d\n", (int)e1);
        return 1;
    }
    init_host(&h);
    vsf_err_t e2 = run_probe(&h, &probe, CARD_SDV2, false, false, 40);
    if (e2 != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL sdio_probe_reprobe_clean[run2]: err=%d (stale r1_mask/fields)\n", (int)e2);
        return 1;
    }
    printf("PASS sdio_probe_reprobe_clean\n");
    return 0;
}

static int test_bounded_retry(void)
{
    mock_sdio_host_t h;
    vsf_sdio_probe_t probe;
    init_host(&h);
    memset(&probe, 0, sizeof(probe));
    probe.voltage = SD_OCR_VDD_32_33;
    probe.working_clock_hz = 25 * 1000 * 1000;
    probe.bus_width = 4;

    vsf_err_t err = run_probe(&h, &probe, CARD_SDV2, false, true, 5000);
    if (err != VSF_ERR_FAIL) {
        fprintf(stderr, "FAIL sdio_probe_bounded_retry: err=%d (unbounded retry!)\n", (int)err);
        return 1;
    }
    printf("PASS sdio_probe_bounded_retry\n");
    return 0;
}

static int test_sd_8bit_reject(void)
{
    mock_sdio_host_t h;
    vsf_sdio_probe_t probe;
    init_host(&h);
    memset(&probe, 0, sizeof(probe));
    probe.voltage = SD_OCR_VDD_32_33;
    probe.working_clock_hz = 25 * 1000 * 1000;
    probe.bus_width = 8;

    vsf_err_t err = run_probe(&h, &probe, CARD_SDV2, false, false, 40);
    if (h.saw_sd_8bit_acmd6) {
        fprintf(stderr, "FAIL sdio_probe_sd_8bit_reject: sent reserved SD_BUS_WIDTH_8 (3) in ACMD6 (err=%d)\n", (int)err);
        return 1;
    }
    printf("PASS sdio_probe_sd_8bit_reject (err=%d)\n", (int)err);
    return 0;
}

static int test_spurious_irq(void)
{
    mock_sdio_host_t h;
    vsf_sdio_probe_t probe;
    init_host(&h);
    memset(&probe, 0, sizeof(probe));
    probe.voltage = SD_OCR_VDD_32_33;
    probe.working_clock_hz = 25 * 1000 * 1000;
    probe.bus_width = 4;

    if (vsf_sdio_probe_start(&h.use_as__vsf_sdio_t, &probe) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL sdio_probe_spurious_irq[start]\n");
        return 1;
    }
    int before_cmds = h.cmd_cnt;
    uint32_t resp[4] = { 0 };
    vsf_err_t err = vsf_sdio_probe_irqhandler(&h.use_as__vsf_sdio_t, &probe,
                                              SDIO_IRQ_MASK_HOST_DATA_DONE, SDIO_REQSTS_DONE, resp);
    if (err != VSF_ERR_NOT_READY || h.cmd_cnt != before_cmds) {
        fprintf(stderr, "FAIL sdio_probe_spurious_irq: err=%d cmds=%d->%d\n", (int)err, before_cmds, h.cmd_cnt);
        return 1;
    }
    printf("PASS sdio_probe_spurious_irq\n");
    return 0;
}

static int test_protect_active(void)
{
    mock_sdio_host_t h;
    vsf_sdio_probe_t probe;
    init_host(&h);
    memset(&probe, 0, sizeof(probe));
    probe.voltage = SD_OCR_VDD_32_33;
    probe.working_clock_hz = 25 * 1000 * 1000;
    probe.bus_width = 4;

    vsf_sdio_probe_start(&h.use_as__vsf_sdio_t, &probe);
    h.host_req_seen_irq_disabled = false;
    uint32_t resp[4] = { 0 };
    vsf_sdio_probe_irqhandler(&h.use_as__vsf_sdio_t, &probe,
                              SDIO_IRQ_MASK_HOST_RESP_DONE, SDIO_REQSTS_DONE, resp);
    if (!h.host_req_seen_irq_disabled) {
        fprintf(stderr, "FAIL sdio_probe_protect_active: host_request called outside vsf_protect_int\n");
        return 1;
    }
    printf("PASS sdio_probe_protect_active\n");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        return test_mmc_full() | test_sdv1_cmd8() | test_retry_leak() | test_reprobe_clean()
             | test_bounded_retry() | test_sd_8bit_reject() | test_spurious_irq() | test_protect_active();
    }
    if (strcmp(argv[1], "mmc_full") == 0) return test_mmc_full();
    if (strcmp(argv[1], "sdv1_cmd8") == 0) return test_sdv1_cmd8();
    if (strcmp(argv[1], "retry_leak") == 0) return test_retry_leak();
    if (strcmp(argv[1], "reprobe_clean") == 0) return test_reprobe_clean();
    if (strcmp(argv[1], "bounded_retry") == 0) return test_bounded_retry();
    if (strcmp(argv[1], "sd_8bit_reject") == 0) return test_sd_8bit_reject();
    if (strcmp(argv[1], "spurious_irq") == 0) return test_spurious_irq();
    if (strcmp(argv[1], "protect_active") == 0) return test_protect_active();
    fprintf(stderr, "Unknown test: %s\n", argv[1]);
    return 2;
}
