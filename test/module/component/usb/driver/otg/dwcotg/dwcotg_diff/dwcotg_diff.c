#define __VSF_DWCOTG_DCD_CLASS_IMPLEMENT
#include "component/usb/driver/otg/dwcotg/vsf_dwcotg_dcd.h"
#include "component/usb/driver/otg/dwcotg/dwcotg_regs.h"

#include <pthread.h>
#include <sched.h>
#include <setjmp.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(cond)                                                             \
    do {                                                                        \
        if (!(cond)) {                                                          \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);     \
            exit(1);                                                            \
        }                                                                       \
    } while (0)

static bool g_expect_assert = false;
static jmp_buf g_assert_jmp;

void dwcotg_diff_assert_fail(const char *expr, const char *file, int line)
{
    if (g_expect_assert) {
        g_expect_assert = false;
        longjmp(g_assert_jmp, 1);
    }
    fprintf(stderr, "UNEXPECTED ASSERT %s:%d: %s\n", file, line, expr);
    exit(2);
}

vsf_gint_state_t vsf_disable_interrupt(void) { return 0; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level) { return level; }

uint_fast32_t get_unaligned_cpu32(const void *p)
{
    uint32_t v;
    memcpy(&v, p, sizeof(v));
    return v;
}

void put_unaligned_cpu32(uint_fast32_t val, void *p)
{
    uint32_t v = (uint32_t)val;
    memcpy(p, &v, sizeof(v));
}

#define REG_MEM_SIZE 0x10000
static uint8_t g_reg_mem[REG_MEM_SIZE] __attribute__((aligned(4096)));

typedef struct {
    usb_evt_t evt;
    uint8_t value;
} evt_rec_t;

#define MAX_EVTS 64
static evt_rec_t g_evts[MAX_EVTS];
static int g_evt_count = 0;
static bool g_hw_dma_en = false;
static bool g_hw_ulpi_en = false;
static atomic_bool g_hw_thread_run = false;

static void *hw_grstctl_thread(void *arg)
{
    (void)arg;
    struct dwcotg_core_global_regs_t *g = (struct dwcotg_core_global_regs_t *)g_reg_mem;
    while (atomic_load(&g_hw_thread_run)) {
        uint32_t v = g->grstctl;
        if ((v & (USB_OTG_GRSTCTL_CSRST | USB_OTG_GRSTCTL_TXFFLSH | USB_OTG_GRSTCTL_RXFFLSH)) ||
            ((v & USB_OTG_GRSTCTL_AHBIDL) == 0)) {
            g->grstctl = (v & ~(USB_OTG_GRSTCTL_CSRST | USB_OTG_GRSTCTL_TXFFLSH | USB_OTG_GRSTCTL_RXFFLSH))
                | USB_OTG_GRSTCTL_AHBIDL;
        }
        sched_yield();
    }
    return NULL;
}

static void mock_evthandler(void *param, usb_evt_t evt, uint_fast8_t value)
{
    (void)param;
    if (g_evt_count < MAX_EVTS) {
        g_evts[g_evt_count].evt = evt;
        g_evts[g_evt_count].value = (uint8_t)value;
        g_evt_count++;
    }
}

static vsf_err_t mock_ip_init(usb_dc_ip_cfg_t *cfg) { (void)cfg; return VSF_ERR_NONE; }
static void mock_ip_fini(void) {}
static void mock_ip_irq_enable(void) {}
static void mock_ip_irq_disable(void) {}

static void mock_ip_get_info(usb_dc_ip_info_t *info)
{
    vk_dwcotg_dc_ip_info_t *dinfo = (vk_dwcotg_dc_ip_info_t *)info;
    memset(dinfo, 0, sizeof(*dinfo));
    dinfo->regbase = g_reg_mem;
    dinfo->ep_num = 8;
    dinfo->buffer_word_size = 256;
    dinfo->speed = USB_DC_SPEED_HIGH;
    dinfo->dma_en = g_hw_dma_en;
    dinfo->ulpi_en = g_hw_ulpi_en;
    dinfo->utmi_en = false;
}

static const i_usb_dc_ip_t g_mock_ip = {
    .Init = mock_ip_init,
    .Fini = mock_ip_fini,
    .GetInfo = mock_ip_get_info,
    .IrqEnable = mock_ip_irq_enable,
    .IrqDisable = mock_ip_irq_disable,
};

static void test_pio_lifecycle_and_bugs(void)
{
    memset(g_reg_mem, 0, sizeof(g_reg_mem));
    g_evt_count = 0;
    g_hw_dma_en = false;
    g_hw_ulpi_en = false;

    static const vk_dwcotg_dcd_param_t param = {
        .op = &g_mock_ip,
        .speed = USB_DC_SPEED_FULL,
        .ulpi_en = 0,
        .utmi_en = 0,
        .vbus_en = 0,
        .dma_en = 0,
    };
    vk_dwcotg_dcd_t dcd = { .param = &param };
    usb_dc_cfg_t cfg = {
        .speed = USB_DC_SPEED_FULL,
        .evthandler = mock_evthandler,
        .param = &dcd,
    };

    CHECK(vk_dwcotg_dcd_init(&dcd, &cfg) == VSF_ERR_NONE);
    vk_dwcotg_dcd_reset(&dcd, &cfg);
    CHECK(dcd.ep_num == 4);
    CHECK(dcd.buffer_word_pos == 256);

    CHECK(vk_dwcotg_dcd_ep_add(&dcd, 0x00, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
    CHECK(vk_dwcotg_dcd_ep_add(&dcd, 0x80, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
    CHECK(vk_dwcotg_dcd_ep_add(&dcd, 0x81, USB_EP_TYPE_BULK, 64) == VSF_ERR_NONE);
    CHECK(vk_dwcotg_dcd_ep_add(&dcd, 0x01, USB_EP_TYPE_BULK, 64) == VSF_ERR_NONE);
    CHECK(vk_dwcotg_dcd_ep_get_size(&dcd, 0x81) == 64);
    CHECK(vk_dwcotg_dcd_ep_get_size(&dcd, 0x01) == 64);

    struct dwcotg_core_global_regs_t *g = dcd.reg.global_regs;
    struct dwcotg_dev_global_regs_t *dg = dcd.reg.dev.global_regs;
    struct dwcotg_dev_in_ep_regs_t *in_regs = dcd.reg.dev.ep.in_regs;
    struct dwcotg_dev_out_ep_regs_t *out_regs = dcd.reg.dev.ep.out_regs;

    uint32_t setup_words[2] = { 0x00050500u, 0x00000000u };
    *dcd.reg.dfifo[0] = setup_words[0];
    g->gintsts = USB_OTG_GINTSTS_RXFLVL;
    g->grxstsp = (6u << 17) | (8u << 4) | 0u;
    vk_dwcotg_dcd_irq(&dcd);
    g->gintsts = 0;

    ((uint32_t *)dcd.setup)[0] = setup_words[0];
    ((uint32_t *)dcd.setup)[1] = setup_words[1];
    dg->daint = (1u << 16);
    out_regs[0].doepint = USB_OTG_DOEPINT_STUP;
    g->gintsts = USB_OTG_GINTSTS_OEPINT;
    vk_dwcotg_dcd_irq(&dcd);
    CHECK(vk_dwcotg_dcd_get_address(&dcd) == 5);
    CHECK(g_evt_count == 1 && g_evts[0].evt == USB_ON_SETUP);

    in_regs[0].dtxfsts = 64;
    vk_dwcotg_dcd_status_stage(&dcd, true);
    dg->daint = 1u;
    in_regs[0].diepint = USB_OTG_DIEPINT_XFRC;
    g->gintsts = USB_OTG_GINTSTS_IEPINT;
    vk_dwcotg_dcd_irq(&dcd);
    CHECK(g_evt_count == 2 && g_evts[1].evt == USB_ON_STATUS);

    uint8_t tx_buf[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    in_regs[1].dtxfsts = 64;
    CHECK(vk_dwcotg_dcd_ep_transfer_send(&dcd, 0x81, tx_buf, 8, false) == VSF_ERR_NONE);
    dg->daint = (1u << 1);
    in_regs[1].diepint = USB_OTG_DIEPINT_XFRC;
    g->gintsts = USB_OTG_GINTSTS_IEPINT;
    vk_dwcotg_dcd_irq(&dcd);
    CHECK(g_evt_count == 3 && g_evts[2].evt == USB_ON_IN && g_evts[2].value == 1);

    dg->daint = (1u << 1);
    in_regs[1].diepint = USB_OTG_DIEPINT_XFRC;
    g->gintsts = USB_OTG_GINTSTS_IEPINT;
    vk_dwcotg_dcd_irq(&dcd);
    CHECK(g_evt_count == 3);

    uint8_t rx_buf[8] = { 0 };
    CHECK(vk_dwcotg_dcd_ep_transfer_recv(&dcd, 0x01, rx_buf, 8) == VSF_ERR_NONE);
    *dcd.reg.dfifo[0] = 0x44332211u;
    g->grxstsp = (2u << 17) | (8u << 4) | 1u;
    g->gintsts = USB_OTG_GINTSTS_RXFLVL;
    vk_dwcotg_dcd_irq(&dcd);
    g->gintsts = 0;

    dg->daint = (1u << 17);
    out_regs[1].doepint = USB_OTG_DOEPINT_XFRC;
    g->gintsts = USB_OTG_GINTSTS_OEPINT;
    vk_dwcotg_dcd_irq(&dcd);
    CHECK(g_evt_count == 4 && g_evts[3].evt == USB_ON_OUT && g_evts[3].value == 1);
    CHECK(dcd.trans[1].armed == 0);

    uint32_t daintmsk_before_reset = dg->daintmsk;
    CHECK(daintmsk_before_reset != 0);
    vk_dwcotg_dcd_reset(&dcd, &cfg);
    CHECK(dg->daintmsk == 0);

    bool hit_fifo_limit = false;
    for (int i = 0; i < 20; i++) {
        uint32_t prev_ctl = in_regs[2].diepctl;
        vsf_err_t err = vk_dwcotg_dcd_ep_add(&dcd, 0x82, USB_EP_TYPE_BULK, 64);
        if (err == VSF_ERR_NOT_ENOUGH_RESOURCES) {
            CHECK(in_regs[2].diepctl == prev_ctl);
            hit_fifo_limit = true;
            break;
        }
        CHECK(err == VSF_ERR_NONE);
    }
    CHECK(hit_fifo_limit);
}

static void test_ulpi_pwrdwn_bug(void)
{
    memset(g_reg_mem, 0, sizeof(g_reg_mem));
    g_hw_dma_en = false;
    g_hw_ulpi_en = true;
    struct dwcotg_core_global_regs_t *g = (struct dwcotg_core_global_regs_t *)g_reg_mem;
    g->gccfg = USB_OTG_GCCFG_PWRDWN | USB_OTG_GCCFG_VBDEN;

    vk_dwcotg_t dwcotg = { 0 };
    dwcotg.reg.global_regs = g;
    vk_dwcotg_param_t param = { .speed = USB_DC_SPEED_HIGH, .ulpi_en = 1 };
    vk_dwcotg_hw_info_t hw = { .speed = USB_DC_SPEED_HIGH, .ulpi_en = 1 };
    vk_dwcotg_phy_init(&dwcotg, &param, &hw);
    CHECK((g->gccfg & USB_OTG_GCCFG_PWRDWN) == 0);
    CHECK((g->gccfg & USB_OTG_GCCFG_VBDEN) != 0);
}

static void repro_pio_write_oob(void)
{
    memset(g_reg_mem, 0, sizeof(g_reg_mem));
    g_hw_dma_en = false;
    g_hw_ulpi_en = false;

    static const vk_dwcotg_dcd_param_t param = {
        .op = &g_mock_ip,
        .speed = USB_DC_SPEED_FULL,
        .dma_en = 0,
    };
    vk_dwcotg_dcd_t dcd = { .param = &param };
    usb_dc_cfg_t cfg = { .speed = USB_DC_SPEED_FULL, .evthandler = mock_evthandler, .param = &dcd };
    CHECK(vk_dwcotg_dcd_init(&dcd, &cfg) == VSF_ERR_NONE);
    vk_dwcotg_dcd_reset(&dcd, &cfg);
    CHECK(vk_dwcotg_dcd_ep_add(&dcd, 0x81, USB_EP_TYPE_BULK, 64) == VSF_ERR_NONE);

    uint8_t *small = (uint8_t *)malloc(5);
    CHECK(small != NULL);
    memset(small, 0xAA, 5);
    dcd.reg.dev.ep.in_regs[1].dtxfsts = 64;
    vk_dwcotg_dcd_ep_transfer_send(&dcd, 0x81, small, 5, false);
    free(small);
}

static void repro_pio_read_oob(void)
{
    memset(g_reg_mem, 0, sizeof(g_reg_mem));
    g_hw_dma_en = false;
    g_hw_ulpi_en = false;

    static const vk_dwcotg_dcd_param_t param = {
        .op = &g_mock_ip,
        .speed = USB_DC_SPEED_FULL,
        .dma_en = 0,
    };
    vk_dwcotg_dcd_t dcd = { .param = &param };
    usb_dc_cfg_t cfg = { .speed = USB_DC_SPEED_FULL, .evthandler = mock_evthandler, .param = &dcd };
    CHECK(vk_dwcotg_dcd_init(&dcd, &cfg) == VSF_ERR_NONE);
    vk_dwcotg_dcd_reset(&dcd, &cfg);
    CHECK(vk_dwcotg_dcd_ep_add(&dcd, 0x01, USB_EP_TYPE_BULK, 64) == VSF_ERR_NONE);

    uint8_t *small = (uint8_t *)malloc(5);
    CHECK(small != NULL);
    vk_dwcotg_dcd_ep_transfer_recv(&dcd, 0x01, small, 5);
    dcd.reg.global_regs->grxstsp = (2u << 17) | (5u << 4) | 1u;
    dcd.reg.global_regs->gintsts = USB_OTG_GINTSTS_RXFLVL;
    vk_dwcotg_dcd_irq(&dcd);
    free(small);
}

int main(int argc, char **argv)
{
    pthread_t th;
    atomic_store(&g_hw_thread_run, true);
    CHECK(pthread_create(&th, NULL, hw_grstctl_thread, NULL) == 0);

    if ((argc > 1) && (strcmp(argv[1], "--repro-write-oob") == 0)) {
        repro_pio_write_oob();
        atomic_store(&g_hw_thread_run, false);
        pthread_join(th, NULL);
        return 0;
    }
    if ((argc > 1) && (strcmp(argv[1], "--repro-read-oob") == 0)) {
        repro_pio_read_oob();
        atomic_store(&g_hw_thread_run, false);
        pthread_join(th, NULL);
        return 0;
    }

    test_pio_lifecycle_and_bugs();
    test_ulpi_pwrdwn_bug();
    repro_pio_write_oob();
    repro_pio_read_oob();

    atomic_store(&g_hw_thread_run, false);
    pthread_join(th, NULL);
    printf("dwcotg_diff: PASS\n");
    return 0;
}
