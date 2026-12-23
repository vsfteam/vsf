#define __VSF_DWCOTG_DCD_CLASS_IMPLEMENT

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "component/usb/driver/otg/dwcotg/vsf_dwcotg_dcd.h"
#include "usb_unit_os.h"

/*============================ TYPES =========================================*/

typedef struct mock_dwcotg_hw_t {
    uint8_t reg_mem[0x9000];
    uint8_t valid_dma_buf[256];
    uint8_t flash_ro_buf[256];

    usb_unit_thread_t *watcher;
    volatile bool watcher_stop;
    volatile bool watcher_ready;
    volatile uint32_t csrst_cnt;
    volatile uint32_t tx_flush_cnt;
    volatile uint32_t rx_flush_cnt;

    usb_evt_t events[32];
    uint8_t event_vals[32];
    int event_cnt;
} mock_dwcotg_hw_t;

static mock_dwcotg_hw_t __g_dwcotg;

/*============================ ASSERT / CHECK ================================*/

void usb_unit_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    fflush(stderr);
    abort();
}

static void __check_true(bool cond, const char *msg, int line)
{
    if (!cond) {
        fprintf(stderr, "FAIL at line %d: %s\n", line, msg);
        fflush(stderr);
        abort();
    }
}

#define CHECK(cond) __check_true((cond), #cond, __LINE__)

bool dwcotg_test_dma_addr_is_valid(const void *addr)
{
    uintptr_t p = (uintptr_t)addr;
    uintptr_t base = (uintptr_t)__g_dwcotg.valid_dma_buf;
    return (p >= base) && (p < (base + sizeof(__g_dwcotg.valid_dma_buf)));
}

/*============================ FAKE HAL DC IP & WATCHER ======================*/

static struct dwcotg_core_global_regs_t *__core_regs(void)
{
    return (struct dwcotg_core_global_regs_t *)__g_dwcotg.reg_mem;
}

static struct dwcotg_dev_global_regs_t *__dev_regs(void)
{
    return (struct dwcotg_dev_global_regs_t *)(__g_dwcotg.reg_mem + 0x800);
}

static struct dwcotg_dev_in_ep_regs_t *__in_regs(void)
{
    return (struct dwcotg_dev_in_ep_regs_t *)(__g_dwcotg.reg_mem + 0x900);
}

static struct dwcotg_dev_out_ep_regs_t *__out_regs(void)
{
    return (struct dwcotg_dev_out_ep_regs_t *)(__g_dwcotg.reg_mem + 0xB00);
}

static void __dwcotg_watcher_fn(void *arg)
{
    (void)arg;
    struct dwcotg_core_global_regs_t *g = __core_regs();
    __g_dwcotg.watcher_ready = true;
    while (!__g_dwcotg.watcher_stop) {
        uint32_t rst = g->grstctl;
        if (rst & USB_OTG_GRSTCTL_CSRST) {
            /* Real DWCOTG hardware clears GCCFG on CSFTRST. */
            g->gccfg = 0;
            g->grstctl = USB_OTG_GRSTCTL_AHBIDL;
            __g_dwcotg.csrst_cnt++;
        } else if (rst & (USB_OTG_GRSTCTL_TXFFLSH | USB_OTG_GRSTCTL_RXFFLSH)) {
            if (rst & USB_OTG_GRSTCTL_TXFFLSH) {
                __g_dwcotg.tx_flush_cnt++;
            }
            if (rst & USB_OTG_GRSTCTL_RXFFLSH) {
                __g_dwcotg.rx_flush_cnt++;
            }
            g->grstctl = (rst & ~(USB_OTG_GRSTCTL_TXFFLSH | USB_OTG_GRSTCTL_RXFFLSH)) | USB_OTG_GRSTCTL_AHBIDL;
        }
        usb_unit_sleep_ms(0);
    }
}

static vsf_err_t __mock_ip_init(usb_dc_ip_cfg_t *cfg)
{
    (void)cfg;
    return VSF_ERR_NONE;
}

static void __mock_ip_fini(void) {}
static void __mock_ip_irq_enable(void) {}
static void __mock_ip_irq_disable(void) {}

static void __mock_ip_get_info(usb_dc_ip_info_t *info)
{
    vk_dwcotg_dc_ip_info_t *dw_info = (vk_dwcotg_dc_ip_info_t *)info;
    memset(dw_info, 0, sizeof(*dw_info));
    dw_info->regbase = __g_dwcotg.reg_mem;
    dw_info->ep_num = 8; /* 4 IN + 4 OUT */
    dw_info->buffer_word_size = 512;
    dw_info->speed = USB_DC_SPEED_HIGH;
    dw_info->utmi_en = 1;
    dw_info->dma_en = 1;
}

static void __mock_ip_connect(void) {}
static void __mock_ip_disconnect(void) {}

static const i_usb_dc_ip_t __mock_dc_ip_op = {
    .Init = __mock_ip_init,
    .Fini = __mock_ip_fini,
    .IrqEnable = __mock_ip_irq_enable,
    .IrqDisable = __mock_ip_irq_disable,
    .GetInfo = __mock_ip_get_info,
    .Connect = __mock_ip_connect,
    .Disconnect = __mock_ip_disconnect,
};

static const vk_dwcotg_dcd_param_t __mock_dcd_param = {
    .op = &__mock_dc_ip_op,
    .speed = USB_DC_SPEED_HIGH,
    .utmi_en = 1,
    .dma_en = 1,
};

static void __usbd_evthandler(void *param, usb_evt_t evt, uint_fast8_t value)
{
    (void)param;
    if (__g_dwcotg.event_cnt < 32) {
        __g_dwcotg.events[__g_dwcotg.event_cnt] = evt;
        __g_dwcotg.event_vals[__g_dwcotg.event_cnt] = (uint8_t)value;
        __g_dwcotg.event_cnt++;
    }
}

static void __hw_start(void)
{
    memset(&__g_dwcotg, 0, sizeof(__g_dwcotg));
    __core_regs()->grstctl = USB_OTG_GRSTCTL_AHBIDL;
    __g_dwcotg.watcher = usb_unit_thread_create(__dwcotg_watcher_fn, NULL);
    CHECK(__g_dwcotg.watcher != NULL);
    while (!__g_dwcotg.watcher_ready) {
        usb_unit_sleep_ms(1);
    }
}

static void __hw_stop(void)
{
    __g_dwcotg.watcher_stop = true;
    usb_unit_thread_join_and_destroy(__g_dwcotg.watcher);
    __g_dwcotg.watcher = NULL;
}

/*============================ TESTS =========================================*/

static void __test_utmi_phy_power_order_and_trdt(void)
{
    __hw_start();

    vk_dwcotg_t dw = {
        .reg.global_regs = __core_regs(),
    };
    vk_dwcotg_hw_info_t hw_info = {
        .buffer_word_size = 512,
        .speed = USB_DC_SPEED_HIGH,
        .utmi_en = 1,
        .dma_en = 1,
    };
    vk_dwcotg_param_t phy_param = {
        .speed = USB_DC_SPEED_HIGH,
        .utmi_en = 1,
        .dma_en = 1,
    };

    /* Pre-set PWRDWN to verify CSFTRST wipes GCCFG and vk_dwcotg_phy_init re-enables it AFTER reset. */
    __core_regs()->gccfg = USB_OTG_GCCFG_PWRDWN;
    vk_dwcotg_phy_init(&dw, &phy_param, &hw_info);
    CHECK(__g_dwcotg.csrst_cnt == 1);
    CHECK((__core_regs()->gccfg & USB_OTG_GCCFG_PWRDWN) != 0);

    vk_dwcotg_dcd_t dcd = { .param = &__mock_dcd_param };
    usb_dc_cfg_t cfg = {
        .speed = USB_DC_SPEED_HIGH,
        .evthandler = __usbd_evthandler,
        .param = &dcd,
    };
    CHECK(vk_dwcotg_dcd_init(&dcd, &cfg) == VSF_ERR_NONE);
    CHECK(__g_dwcotg.csrst_cnt == 2);
    CHECK((__core_regs()->gccfg & USB_OTG_GCCFG_PWRDWN) != 0);
    CHECK((__core_regs()->gahbcfg & (USB_OTG_GAHBCFG_HBSTLEN_0 | USB_OTG_GAHBCFG_HBSTLEN_1 | USB_OTG_GAHBCFG_DMAEN)) ==
          (USB_OTG_GAHBCFG_HBSTLEN_0 | USB_OTG_GAHBCFG_HBSTLEN_1 | USB_OTG_GAHBCFG_DMAEN));
    CHECK((__core_regs()->gusbcfg & USB_OTG_GUSBCFG_FDMOD) != 0);
    CHECK(((__core_regs()->gusbcfg & USB_OTG_GUSBCFG_TRDT) >> 10) == 0x9u);
    CHECK((__core_regs()->gintmsk & USB_OTG_GINTMSK_RXFLVLM) == 0);

    __hw_stop();
    printf("[PASS] dwcotg_utmi_phy_power_order_and_trdt\n");
}

static void __test_stpcnt_setup_arming_status_and_set_addr_retry(void)
{
    __hw_start();

    vk_dwcotg_dcd_t dcd = { .param = &__mock_dcd_param };
    usb_dc_cfg_t cfg = {
        .speed = USB_DC_SPEED_HIGH,
        .evthandler = __usbd_evthandler,
        .param = &dcd,
    };
    CHECK(vk_dwcotg_dcd_init(&dcd, &cfg) == VSF_ERR_NONE);
    vk_dwcotg_dcd_reset(&dcd, &cfg);

    /* Reset must arm EP0 OUT with STPCNT=3 and doepdma = setup buffer. */
    CHECK((__out_regs()[0].doeptsiz >> 29) == VSF_DWCOTG_DCD_SETUP_PACKET_COUNT);
    CHECK(((__out_regs()[0].doeptsiz >> 19) & 0x3FFu) == 1u);
    CHECK((__out_regs()[0].doeptsiz & 0x7Fu) == sizeof(dcd.setup));
    CHECK(__out_regs()[0].doepdma == (uint32_t)(uintptr_t)&dcd.setup);
    CHECK((__out_regs()[0].doepctl & USB_OTG_DOEPCTL_EPENA) != 0);
    CHECK(!dcd.trans[0].armed);

    CHECK(vk_dwcotg_dcd_ep_add(&dcd, 0x00, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
    CHECK(vk_dwcotg_dcd_ep_add(&dcd, 0x80, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);

    /* SET_ADDRESS #1 (addr = 5) then retry (addr = 7) without resetting DAD. */
    uint8_t set_addr1[8] = { 0x00, 0x05, 5, 0, 0, 0, 0, 0 };
    memcpy(dcd.setup, set_addr1, 8);
    __out_regs()[0].doepctl &= ~USB_OTG_DOEPCTL_EPENA;
    __dev_regs()->daint = (1u << 16);
    __out_regs()[0].doepint = USB_OTG_DOEPINT_STUP;
    __core_regs()->gintsts = USB_OTG_GINTSTS_OEPINT;
    __g_dwcotg.event_cnt = 0;
    vk_dwcotg_dcd_irq(&dcd);
    CHECK(vk_dwcotg_dcd_get_address(&dcd) == 5);
    CHECK((__g_dwcotg.event_cnt == 1) && (__g_dwcotg.events[0] == USB_ON_SETUP));
    CHECK((__out_regs()[0].doepctl & USB_OTG_DOEPCTL_EPENA) != 0);
    CHECK((__out_regs()[0].doeptsiz >> 29) == 3u);

    uint8_t set_addr2[8] = { 0x00, 0x05, 7, 0, 0, 0, 0, 0 };
    memcpy(dcd.setup, set_addr2, 8);
    __out_regs()[0].doepctl &= ~USB_OTG_DOEPCTL_EPENA;
    __out_regs()[0].doepint = USB_OTG_DOEPINT_STUP;
    __core_regs()->gintsts = USB_OTG_GINTSTS_OEPINT;
    vk_dwcotg_dcd_irq(&dcd);
    CHECK(vk_dwcotg_dcd_get_address(&dcd) == 7);

    /* Status stage IN in DMA mode must NOT clobber EP0 OUT STPCNT arm. */
    uint32_t saved_doeptsiz = __out_regs()[0].doeptsiz;
    vk_dwcotg_dcd_status_stage(&dcd, true);
    CHECK(dcd.ctrl_transfer_state == DWCOTG_STATUS_STAGE);
    CHECK(__out_regs()[0].doeptsiz == saved_doeptsiz);

    /* IEPINT XFRC on EP0 in STATUS_STAGE emits USB_ON_STATUS and re-arms SETUP. */
    __dev_regs()->daint = 1u;
    __in_regs()[0].diepint = USB_OTG_DIEPINT_XFRC;
    __core_regs()->gintsts = USB_OTG_GINTSTS_IEPINT;
    __g_dwcotg.event_cnt = 0;
    vk_dwcotg_dcd_irq(&dcd);
    CHECK((__g_dwcotg.event_cnt == 1) && (__g_dwcotg.events[0] == USB_ON_STATUS));
    CHECK(dcd.ctrl_transfer_state == DWCOTG_SETUP_STAGE);

    /* OEPINT XFRC on EP0 during DATA_STAGE when trans[0].armed == false
     * (STPCNT catch completing status phase) emits USB_ON_STATUS and re-arms. */
    dcd.ctrl_transfer_state = DWCOTG_DATA_STAGE;
    dcd.trans[0].use_dma = 1;
    dcd.trans[0].armed = 0;
    __out_regs()[0].doepctl &= ~USB_OTG_DOEPCTL_EPENA;
    __dev_regs()->daint = (1u << 16);
    __out_regs()[0].doepint = USB_OTG_DOEPINT_XFRC;
    __core_regs()->gintsts = USB_OTG_GINTSTS_OEPINT;
    __g_dwcotg.event_cnt = 0;
    vk_dwcotg_dcd_irq(&dcd);
    CHECK((__g_dwcotg.event_cnt == 1) && (__g_dwcotg.events[0] == USB_ON_STATUS));
    CHECK(dcd.ctrl_transfer_state == DWCOTG_SETUP_STAGE);
    CHECK((__out_regs()[0].doepctl & USB_OTG_DOEPCTL_EPENA) != 0);

    __hw_stop();
    printf("[PASS] dwcotg_stpcnt_setup_and_set_address_retry\n");
}

static void __test_dma_bounce_armed_xfrc_and_reconfigure(void)
{
    __hw_start();

    vk_dwcotg_dcd_t dcd = { .param = &__mock_dcd_param };
    usb_dc_cfg_t cfg = {
        .speed = USB_DC_SPEED_HIGH,
        .evthandler = __usbd_evthandler,
        .param = &dcd,
    };
    CHECK(vk_dwcotg_dcd_init(&dcd, &cfg) == VSF_ERR_NONE);
    vk_dwcotg_dcd_reset(&dcd, &cfg);
    CHECK(vk_dwcotg_dcd_ep_add(&dcd, 0x00, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
    CHECK(vk_dwcotg_dcd_ep_add(&dcd, 0x80, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
    CHECK(vk_dwcotg_dcd_ep_add(&dcd, 0x81, USB_EP_TYPE_BULK, 64) == VSF_ERR_NONE);
    CHECK(vk_dwcotg_dcd_ep_add(&dcd, 0x01, USB_EP_TYPE_BULK, 64) == VSF_ERR_NONE);

    /* EP0 IN with "flash" (invalid DMA) buffer must bounce to dcd.dma_bounce. */
    for (int i = 0; i < 18; i++) {
        __g_dwcotg.flash_ro_buf[i] = (uint8_t)(0xA0 + i);
    }
    CHECK(vk_dwcotg_dcd_ep_transfer_send(&dcd, 0x80, __g_dwcotg.flash_ro_buf, 18, false) == VSF_ERR_NONE);
    CHECK(dcd.trans[VSF_DWCOTG_DCD_CFG_EP_NUM + 0].use_dma == 1);
    CHECK(__in_regs()[0].diepdma == (uint32_t)(uintptr_t)dcd.dma_bounce);
    CHECK(memcmp(dcd.dma_bounce, __g_dwcotg.flash_ro_buf, 18) == 0);

    /* EP0 IN with unaligned valid DMA buffer must also bounce to dcd.dma_bounce. */
    for (int i = 0; i < 8; i++) {
        __g_dwcotg.valid_dma_buf[1 + i] = (uint8_t)(0x20 + i);
    }
    CHECK(vk_dwcotg_dcd_ep_transfer_send(&dcd, 0x80, __g_dwcotg.valid_dma_buf + 1, 8, false) == VSF_ERR_NONE);
    CHECK(dcd.trans[VSF_DWCOTG_DCD_CFG_EP_NUM + 0].use_dma == 1);
    CHECK(__in_regs()[0].diepdma == (uint32_t)(uintptr_t)dcd.dma_bounce);
    CHECK(memcmp(dcd.dma_bounce, __g_dwcotg.valid_dma_buf + 1, 8) == 0);

    /* EP1 IN with invalid DMA buffer falls back to PIO FIFO write (use_dma == 0). */
    __in_regs()[1].dtxfsts = 16;
    CHECK(vk_dwcotg_dcd_ep_transfer_send(&dcd, 0x81, __g_dwcotg.flash_ro_buf, 8, false) == VSF_ERR_NONE);
    CHECK(dcd.trans[VSF_DWCOTG_DCD_CFG_EP_NUM + 1].use_dma == 0);
    CHECK(*dcd.reg.dfifo[1] == 0xA3A2A1A0u || *dcd.reg.dfifo[1] == 0xA7A6A5A4u);

    /* EP1 IN with aligned valid DMA buffer uses zero-copy DMA. */
    CHECK(vk_dwcotg_dcd_ep_transfer_send(&dcd, 0x81, __g_dwcotg.valid_dma_buf, 16, false) == VSF_ERR_NONE);
    CHECK(dcd.trans[VSF_DWCOTG_DCD_CFG_EP_NUM + 1].use_dma == 1);
    CHECK(__in_regs()[1].diepdma == (uint32_t)(uintptr_t)__g_dwcotg.valid_dma_buf);
    CHECK(dcd.trans[VSF_DWCOTG_DCD_CFG_EP_NUM + 1].armed == 1);

    /* Armed XFRC notifies USB_ON_IN once; a second spurious XFRC with armed==0 is ignored. */
    __dev_regs()->daint = (1u << 1);
    __in_regs()[1].diepint = USB_OTG_DIEPINT_XFRC;
    __core_regs()->gintsts = USB_OTG_GINTSTS_IEPINT;
    __g_dwcotg.event_cnt = 0;
    vk_dwcotg_dcd_irq(&dcd);
    CHECK((__g_dwcotg.event_cnt == 1) && (__g_dwcotg.events[0] == USB_ON_IN) && (__g_dwcotg.event_vals[0] == 1));
    CHECK(dcd.trans[VSF_DWCOTG_DCD_CFG_EP_NUM + 1].armed == 0);

    __in_regs()[1].diepint = USB_OTG_DIEPINT_XFRC;
    __core_regs()->gintsts = USB_OTG_GINTSTS_IEPINT;
    __g_dwcotg.event_cnt = 0;
    vk_dwcotg_dcd_irq(&dcd);
    CHECK(__g_dwcotg.event_cnt == 0);

    __hw_stop();
    printf("[PASS] dwcotg_dma_bounce_and_armed_xfrc\n");
}

int main(void)
{
    __test_utmi_phy_power_order_and_trdt();
    __test_stpcnt_setup_arming_status_and_set_addr_retry();
    __test_dma_bounce_armed_xfrc_and_reconfigure();
    printf("ALL VSF DWCOTG UNIT TESTS PASSED\n");
    return 0;
}
