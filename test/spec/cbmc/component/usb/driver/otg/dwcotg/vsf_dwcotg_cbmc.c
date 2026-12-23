/* @cbmc-json {"sources": [], "flags": ["-DVSF_CBMC_USE_DWCOTG_DCD=1", "-std=gnu11"], "unwind": 3, "cfg": "usb_ext", "lower_plooc": true} */
/* Direct-link CBMC proof for real VSF component/usb/driver/otg/dwcotg:
 * vsf_dwcotg_common.c and vsf_dwcotg_dcd.c:
 * 1. vk_dwcotg_phy_init clears only USB_OTG_GCCFG_PWRDWN (~PWRDWN mask) and
 *    preserves all other GCCFG bits for both ULPI and UTMI PHYs.
 * 2. vk_dwcotg_dcd_reset clears daintmsk, and vk_dwcotg_dcd_ep_add rejects
 *    FIFO underflow (buffer_word_pos < size -> VSF_ERR_NOT_ENOUGH_RESOURCES).
 * 3. Odd-tail 1..3B PIO writes/reads on exact-sized malloc buffers cause 0 OOB.
 * 4. vk_dwcotg_dcd_irq guards IN/OUT completion with trans->armed.
 *
 * Note: Self-clearing hardware busy-wait bits (CSRST/TXFFLSH/RXFFLSH) in
 * grstctl are modeled as 0u after dwcotg_regs.h inclusion so CBMC bounded
 * loop unwinding models immediate hardware completion without source edits. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define __VSF_DWCOTG_DCD_CLASS_IMPLEMENT
#include "component/usb/driver/otg/dwcotg/vsf_dwcotg_dcd.h"

#undef USB_OTG_GRSTCTL_CSRST
#define USB_OTG_GRSTCTL_CSRST   0u
#undef USB_OTG_GRSTCTL_TXFFLSH
#define USB_OTG_GRSTCTL_TXFFLSH 0u
#undef USB_OTG_GRSTCTL_RXFFLSH
#define USB_OTG_GRSTCTL_RXFFLSH 0u

vsf_gint_state_t vsf_disable_interrupt(void) { return 0u; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state) { return state; }

static vsf_protect_t __dwcotg_prot_enter(void) { return 0; }
static void __dwcotg_prot_leave(vsf_protect_t orig) { (void)orig; }
const vsf_protect_region_t vsf_protect_region_int = {
    .enter = __dwcotg_prot_enter,
    .leave = __dwcotg_prot_leave,
};

uint_fast32_t get_unaligned_cpu32(const void *p)
{
    uint32_t v = 0u;
    memcpy(&v, p, sizeof(v));
    return v;
}

void put_unaligned_cpu32(uint_fast32_t val, void *p)
{
    uint32_t v = (uint32_t)val;
    memcpy(p, &v, sizeof(v));
}

#include "component/usb/driver/otg/dwcotg/vsf_dwcotg_common.c"
#include "component/usb/driver/otg/dwcotg/vsf_dwcotg_dcd.c"

typedef struct __dwcotg_reg_bank_t {
    struct dwcotg_core_global_regs_t global;
    struct dwcotg_dev_global_regs_t dev_global;
    struct dwcotg_dev_in_ep_regs_t in_eps[VSF_DWCOTG_DCD_CFG_EP_NUM];
    struct dwcotg_dev_out_ep_regs_t out_eps[VSF_DWCOTG_DCD_CFG_EP_NUM];
    volatile uint32_t dfifo[VSF_DWCOTG_DCD_CFG_EP_NUM];
} __dwcotg_reg_bank_t;

static __dwcotg_reg_bank_t __regs;
static uint16_t __info_buf_words = 128u;
static uint32_t __evt_in_cnt = 0u;
static uint32_t __evt_out_cnt = 0u;

static vsf_err_t __ip_init(usb_dc_ip_cfg_t *cfg) { (void)cfg; return VSF_ERR_NONE; }
static void __ip_fini(void) {}
static void __ip_get_info(usb_dc_ip_info_t *info)
{
    vk_dwcotg_dc_ip_info_t *dw = (vk_dwcotg_dc_ip_info_t *)info;
    memset(dw, 0, sizeof(*dw));
    dw->ep_num = 2u * VSF_DWCOTG_DCD_CFG_EP_NUM;
    dw->buffer_word_size = __info_buf_words;
    dw->speed = USB_DC_SPEED_HIGH;
    dw->ulpi_en = 1u;
    dw->utmi_en = 1u;
}
static void __ip_noop(void) {}

static const i_usb_dc_ip_t __ip_op = {
    .Init = __ip_init,
    .Fini = __ip_fini,
    .GetInfo = __ip_get_info,
    .Connect = __ip_noop,
    .Disconnect = __ip_noop,
    .IrqEnable = __ip_noop,
    .IrqDisable = __ip_noop,
};

static const vk_dwcotg_dcd_param_t __dcd_param = {
    .op = &__ip_op,
    .speed = USB_DC_SPEED_HIGH,
};

static void __dcd_evthandler(void *param, usb_evt_t evt, uint_fast8_t value)
{
    (void)param;
    (void)value;
    if (evt == USB_ON_IN) {
        __evt_in_cnt++;
    } else if (evt == USB_ON_OUT) {
        __evt_out_cnt++;
    }
}

static uint8_t __nondet_u8(void) { uint8_t v; __CPROVER_havoc_object(&v); return v; }
static uint16_t __nondet_u16(void) { uint16_t v; __CPROVER_havoc_object(&v); return v; }
static uint32_t __nondet_u32(void) { uint32_t v; __CPROVER_havoc_object(&v); return v; }

static void __setup_dcd(vk_dwcotg_dcd_t *dcd)
{
    memset(&__regs.global, 0, sizeof(__regs.global));
    memset(&__regs.dev_global, 0, sizeof(__regs.dev_global));
    memset(__regs.in_eps, 0, sizeof(__regs.in_eps));
    memset(__regs.out_eps, 0, sizeof(__regs.out_eps));
    for (uint8_t i = 0u; i < VSF_DWCOTG_DCD_CFG_EP_NUM; i++) {
        __regs.dfifo[i] = 0u;
    }
    __regs.global.grstctl = USB_OTG_GRSTCTL_AHBIDL;

    *(const vk_dwcotg_dcd_param_t **)&dcd->param = &__dcd_param;
    dcd->reg.global_regs = &__regs.global;
    dcd->reg.dev.global_regs = &__regs.dev_global;
    dcd->reg.dev.ep.in_regs = __regs.in_eps;
    dcd->reg.dev.ep.out_regs = __regs.out_eps;
    for (uint8_t i = 0u; i < VSF_DWCOTG_DCD_CFG_EP_NUM; i++) {
        dcd->reg.dfifo[i] = &__regs.dfifo[i];
    }
    dcd->callback.evthandler = __dcd_evthandler;
    dcd->callback.param = dcd;
    dcd->ep_num = VSF_DWCOTG_DCD_CFG_EP_NUM;
    dcd->dma_en = false;
    dcd->ctrl_transfer_state = DWCOTG_SETUP_STAGE;
    dcd->buffer_word_pos = 128u;
    memset(dcd->trans, 0, sizeof(dcd->trans));
}

static void __verify_phy_pwrdwn_mask(vk_dwcotg_dcd_t *dcd)
{
    uint32_t orig_gccfg = __nondet_u32();
    bool use_ulpi = (__nondet_u8() & 1u) != 0u;
    __regs.global.gccfg = orig_gccfg;
    __regs.global.grstctl = USB_OTG_GRSTCTL_AHBIDL;

    vk_dwcotg_param_t param = {
        .speed = USB_DC_SPEED_HIGH,
        .ulpi_en = use_ulpi ? 1u : 0u,
        .utmi_en = use_ulpi ? 0u : 1u,
    };
    vk_dwcotg_hw_info_t hw_info = {
        .speed = USB_DC_SPEED_HIGH,
        .ulpi_en = 1u,
        .utmi_en = 1u,
    };

    vk_dwcotg_phy_init(&dcd->use_as__vk_dwcotg_t, &param, &hw_info);
    __CPROVER_assert(__regs.global.gccfg == (orig_gccfg & ~USB_OTG_GCCFG_PWRDWN),
                     "phy_init clears only PWRDWN bit and preserves all other GCCFG bits");
}

static void __verify_fifo_underflow(vk_dwcotg_dcd_t *dcd)
{
    __regs.dev_global.daintmsk = 0xFFFFFFFFu;
    usb_dc_cfg_t cfg = { .evthandler = __dcd_evthandler, .param = dcd };
    vk_dwcotg_dcd_reset(dcd, &cfg);
    __CPROVER_assert(__regs.dev_global.daintmsk == 0u, "dcd_reset clears daintmsk");

    uint16_t init_words = __nondet_u16();
    uint16_t ep_size = __nondet_u16();
    __CPROVER_assume(init_words <= 128u);
    __CPROVER_assume((ep_size >= 1u) && (ep_size <= 512u));
    dcd->buffer_word_pos = init_words;
    __regs.dev_global.daintmsk = 0u;

    uint16_t need_words = (uint16_t)(((ep_size + 3u) & ~3u) >> 2u);
    vsf_err_t err = vk_dwcotg_dcd_ep_add(dcd, 0x81u, USB_EP_TYPE_BULK, ep_size);
    if (init_words < need_words) {
        __CPROVER_assert(err == VSF_ERR_NOT_ENOUGH_RESOURCES,
                         "ep_add rejects FIFO underflow with NOT_ENOUGH_RESOURCES");
        __CPROVER_assert(dcd->buffer_word_pos == init_words,
                         "rejected ep_add does not underflow buffer_word_pos");
        __CPROVER_assert(__regs.dev_global.daintmsk == 0u,
                         "rejected ep_add leaves daintmsk unchanged");
    } else {
        __CPROVER_assert(err == VSF_ERR_NONE, "ep_add succeeds when FIFO space fits");
        __CPROVER_assert(dcd->buffer_word_pos == (uint16_t)(init_words - need_words),
                         "ep_add subtracts exact FIFO words");
        __CPROVER_assert((__regs.dev_global.daintmsk & (1u << 1u)) != 0u,
                         "ep_add enables EP1 IN daintmsk");
    }
}

static void __verify_odd_tail_pio_oob(vk_dwcotg_dcd_t *dcd)
{
    uint16_t sz = __nondet_u16();
    __CPROVER_assume((sz >= 1u) && (sz <= 7u));
    uint8_t *buf = malloc((size_t)sz);
    __CPROVER_assume(buf != NULL);
    buf[0] = 0x31u;
    if (sz > 1u) {
        buf[sz - 1u] = 0x39u;
    }

    __regs.in_eps[1].diepctl = 64u;
    __regs.in_eps[1].dtxfsts = 16u;
    __regs.out_eps[1].doepctl = 64u;

    __CPROVER_assert(vk_dwcotg_dcd_ep_transfer_send(dcd, 0x81u, buf, sz, false) == VSF_ERR_NONE,
                     "odd-tail PIO send succeeds without OOB read");
    __CPROVER_assert(dcd->trans[VSF_DWCOTG_DCD_CFG_EP_NUM + 1u].buffer == buf + sz,
                     "PIO write advances trans->buffer by exact size");

    __CPROVER_assert(vk_dwcotg_dcd_ep_transfer_recv(dcd, 0x01u, buf, sz) == VSF_ERR_NONE,
                     "odd-tail PIO recv arm succeeds");
    __regs.dfifo[0] = 0xDDCCBBAAu;
    __regs.global.gintmsk = USB_OTG_GINTMSK_RXFLVLM;
    __regs.global.gintsts = USB_OTG_GINTSTS_RXFLVL;
    __regs.global.grxstsp = (1u & USB_OTG_GRXSTSP_EPNUM)
                          | (((uint32_t)sz << 4u) & USB_OTG_GRXSTSP_BCNT)
                          | (2u << 17u);
    vk_dwcotg_dcd_irq(dcd);

    __CPROVER_assert(dcd->trans[1].remain == 0u, "PIO read consumes exact byte count");
    __CPROVER_assert(dcd->trans[1].buffer == buf + sz,
                     "PIO read advances trans->buffer by exact size without OOB write");
    free(buf);
}

static void __verify_armed_irq_guard(vk_dwcotg_dcd_t *dcd)
{
    bool is_in = (__nondet_u8() & 1u) != 0u;
    bool pre_armed = (__nondet_u8() & 1u) != 0u;
    uint8_t dummy = 0u;

    __regs.in_eps[1].diepctl = 64u;
    __regs.out_eps[1].doepctl = 64u;
    __regs.dev_global.daintmsk = (1u << 1u) | (1u << 17u);

    if (is_in) {
        vk_dwcotg_dcd_trans_t *t = &dcd->trans[VSF_DWCOTG_DCD_CFG_EP_NUM + 1u];
        t->armed = pre_armed ? 1u : 0u;
        t->remain = 0u;
        t->zlp = false;
        __regs.dev_global.daint = (1u << 1u);
        __regs.dev_global.diepmsk = USB_OTG_DIEPMSK_XFRCM;
        __regs.in_eps[1].diepint = USB_OTG_DIEPINT_XFRC;
        __regs.global.gintmsk = USB_OTG_GINTMSK_IEPINT;
        __regs.global.gintsts = USB_OTG_GINTSTS_IEPINT;

        vk_dwcotg_dcd_irq(dcd);
        __CPROVER_assert(t->armed == 0u, "IN IRQ clears armed");
        __CPROVER_assert(__evt_in_cnt == (pre_armed ? 1u : 0u),
                         "IN completion fires iff trans->armed was set");
    } else {
        vk_dwcotg_dcd_trans_t *t = &dcd->trans[1];
        t->armed = pre_armed ? 1u : 0u;
        t->zlp = true;
        t->buffer = &dummy;
        __regs.dev_global.daint = (1u << 17u);
        __regs.dev_global.doepmsk = USB_OTG_DOEPMSK_XFRCM;
        __regs.out_eps[1].doepint = USB_OTG_DOEPINT_XFRC;
        __regs.global.gintmsk = USB_OTG_GINTMSK_OEPINT;
        __regs.global.gintsts = USB_OTG_GINTSTS_OEPINT;

        vk_dwcotg_dcd_irq(dcd);
        __CPROVER_assert(t->armed == 0u, "OUT IRQ clears armed");
        __CPROVER_assert(__evt_out_cnt == (pre_armed ? 1u : 0u),
                         "OUT completion fires iff trans->armed was set");
    }
}

int main(void)
{
    vk_dwcotg_dcd_t dcd;
    __setup_dcd(&dcd);

    uint8_t scenario = __nondet_u8();
    __CPROVER_assume(scenario <= 3u);
    if (scenario == 0u) {
        __verify_phy_pwrdwn_mask(&dcd);
    } else if (scenario == 1u) {
        __verify_fifo_underflow(&dcd);
    } else if (scenario == 2u) {
        __verify_odd_tail_pio_oob(&dcd);
    } else {
        __verify_armed_irq_guard(&dcd);
    }
    return 0;
}
