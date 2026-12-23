#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT_HCD__
#define __VSF_USBH_CLASS_IMPLEMENT_HUB__
#define __VSF_MUSB_FDRC_DCD_CLASS_IMPLEMENT
#define VSF_MUSB_FDRC_IMPLEMENT

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "component/usb/driver/otg/musb/fdrc/vsf_musb_fdrc_dcd.h"
#include "component/usb/driver/otg/musb/fdrc/vsf_musb_fdrc_hcd.h"
#include "component/usb/driver/otg/musb/fdrc/__vsf_musb_fdrc_common.h"

/*============================ TYPES =========================================*/

typedef struct mock_musb_hw_t {
    vk_musb_fdrc_common_reg_t common;
    vk_musb_fdrc_ep_reg_t ep;
    vk_musb_fdrc_fifo_reg_t fifo;
    vk_musb_fdrc_epn_dynfifo_reg_t dyn_fifo;

    uint16_t fifo_alloc_ptr;
    int dc_fini_cnt;
    int hc_irq_dis_cnt;

    int alloc_cnt;
    int free_cnt;

    usb_evt_t dcd_events[32];
    uint8_t dcd_event_vals[32];
    int dcd_event_cnt;

    vk_usbh_dev_t fake_dev;
    vsf_teda_t *last_teda;
    int new_dev_cnt;
    int disconn_dev_cnt;
    int urb_complete_cnt;
    int timer_cancel_cnt;
    vsf_systimer_tick_t last_timer_ms;

    vsf_eda_t *posted_evts_eda[32];
    vsf_evt_t posted_evts[32];
    int posted_evt_head;
    int posted_evt_tail;
} mock_musb_hw_t;

static mock_musb_hw_t __g_musb;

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

/*============================ KERNEL / HEAP / USBH STUBS ====================*/

void *vsf_heap_malloc_imp(uint_fast32_t size)
{
    __g_musb.alloc_cnt++;
    return malloc(size ? size : 1);
}

void vsf_heap_free_imp(void *buffer)
{
    if (buffer != NULL) {
        __g_musb.free_cnt++;
        free(buffer);
    }
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (vsf_systimer_tick_t)time_ms;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)priority;
    (void)feature;
    __g_musb.last_teda = vsf_container_of(this_ptr, vsf_teda_t, use_as__vsf_eda_t);
    if (this_ptr->fn.evthandler != NULL) {
        this_ptr->fn.evthandler(this_ptr, VSF_EVT_INIT);
    }
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_fini(vsf_eda_t *this_ptr)
{
    if ((this_ptr != NULL) && (this_ptr->on_terminate != NULL)) {
        this_ptr->on_terminate(this_ptr);
    }
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt)
{
    CHECK((__g_musb.posted_evt_tail - __g_musb.posted_evt_head) < 32);
    int idx = __g_musb.posted_evt_tail++ % 32;
    __g_musb.posted_evts_eda[idx] = this_ptr;
    __g_musb.posted_evts[idx] = evt;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_msg(vsf_eda_t *this_ptr, void *msg)
{
    (void)this_ptr;
    (void)msg;
    return VSF_ERR_NONE;
}

void *vsf_eda_get_cur_msg(void)
{
    return NULL;
}

vsf_err_t vsf_teda_set_timer(vsf_systimer_tick_t tick)
{
    __g_musb.last_timer_ms = tick;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_teda_cancel_timer(void)
{
    __g_musb.timer_cancel_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_teda_cancel_timer(vsf_teda_t *pthis)
{
    (void)pthis;
    __g_musb.timer_cancel_cnt++;
    return VSF_ERR_NONE;
}

void vk_usbh_hcd_urb_free_buffer(vk_usbh_hcd_urb_t *urb_hcd)
{
    (void)urb_hcd;
}

void vk_usbh_hcd_urb_complete(vk_usbh_hcd_urb_t *hcd_urb)
{
    (void)hcd_urb;
    __g_musb.urb_complete_cnt++;
}

vk_usbh_dev_t *vk_usbh_new_device(vk_usbh_t *usbh, enum usb_device_speed_t speed,
        vk_usbh_dev_t *dev_parent, uint_fast8_t idx)
{
    (void)usbh;
    (void)speed;
    (void)dev_parent;
    (void)idx;
    __g_musb.new_dev_cnt++;
    return &__g_musb.fake_dev;
}

void vk_usbh_disconnect_device(vk_usbh_t *usbh, vk_usbh_dev_t *dev)
{
    (void)usbh;
    (void)dev;
    __g_musb.disconn_dev_cnt++;
}

uint_fast16_t vsf_musb_fdrc_hcd_alloc_fifo(vk_usbh_hcd_t *hcd, vk_usbh_pipe_t pipe)
{
    (void)hcd;
    uint16_t pos = __g_musb.fifo_alloc_ptr;
    uint16_t units = (uint16_t)(((pipe.size + 7u) & ~7u) >> 3);
    __g_musb.fifo_alloc_ptr = (uint16_t)(__g_musb.fifo_alloc_ptr + units);
    return pos;
}

void vsf_musb_fdrc_hcd_free_fifo(vk_usbh_hcd_t *hcd, uint_fast16_t fifo)
{
    (void)hcd;
    (void)fifo;
}

/*============================ FAKE DC/HC IP OPS =============================*/

static void __fill_reg_info(vk_musb_fdrc_reg_info_t *reg_info)
{
    reg_info->Common = &__g_musb.common;
    reg_info->EP = &__g_musb.ep;
    reg_info->FIFO = &__g_musb.fifo;
    reg_info->DynFIFO = &__g_musb.dyn_fifo;
}

static vsf_err_t __dc_ip_init(usb_dc_ip_cfg_t *cfg) { (void)cfg; return VSF_ERR_NONE; }
static void __dc_ip_fini(void) { __g_musb.dc_fini_cnt++; }
static void __dc_ip_irq_en(void) {}
static void __dc_ip_irq_dis(void) {}
static void __dc_ip_connect(void) {}
static void __dc_ip_disconnect(void) {}
static void __dc_ip_get_info(usb_dc_ip_info_t *info)
{
    vk_musb_fdrc_dc_ip_info_t *mi = (vk_musb_fdrc_dc_ip_info_t *)info;
    memset(mi, 0, sizeof(*mi));
    mi->ep_num = 8; /* 4 pairs */
    __fill_reg_info(&mi->use_as__vk_musb_fdrc_reg_info_t);
}

static const i_usb_dc_ip_t __mock_dc_op = {
    .Init = __dc_ip_init,
    .Fini = __dc_ip_fini,
    .IrqEnable = __dc_ip_irq_en,
    .IrqDisable = __dc_ip_irq_dis,
    .GetInfo = __dc_ip_get_info,
    .Connect = __dc_ip_connect,
    .Disconnect = __dc_ip_disconnect,
};

static const vk_musb_fdrc_dcd_param_t __mock_dcd_param = {
    .op = &__mock_dc_op,
};

static vsf_err_t __hc_ip_init(usb_hc_ip_cfg_t *cfg) { (void)cfg; return VSF_ERR_NONE; }
static void __hc_ip_irq_en(void) {}
static void __hc_ip_irq_dis(void) { __g_musb.hc_irq_dis_cnt++; }
static void __hc_ip_get_info(usb_hc_ip_info_t *info)
{
    vk_musb_fdrc_hc_ip_info_t *mi = (vk_musb_fdrc_hc_ip_info_t *)info;
    memset(mi, 0, sizeof(*mi));
    mi->ep_num = 4;
    __fill_reg_info(&mi->use_as__vk_musb_fdrc_reg_info_t);
}

static const i_usb_hc_ip_t __mock_hc_op = {
    .Init = __hc_ip_init,
    .IrqEnable = __hc_ip_irq_en,
    .IrqDisable = __hc_ip_irq_dis,
    .GetInfo = __hc_ip_get_info,
};

static const vk_musb_fdrc_hcd_param_t __mock_hcd_param = {
    .op = &__mock_hc_op,
    .priority = vsf_arch_prio_0,
};

static void __reset_hw(void)
{
    memset(&__g_musb, 0, sizeof(__g_musb));
    __g_musb.fifo_alloc_ptr = 8;
}

static void __dcd_evthandler(void *param, usb_evt_t evt, uint_fast8_t value)
{
    (void)param;
    if (__g_musb.dcd_event_cnt < 32) {
        __g_musb.dcd_events[__g_musb.dcd_event_cnt] = evt;
        __g_musb.dcd_event_vals[__g_musb.dcd_event_cnt] = (uint8_t)value;
        __g_musb.dcd_event_cnt++;
    }
}

static void __pump_posted_evts(void)
{
    while (__g_musb.posted_evt_head < __g_musb.posted_evt_tail) {
        int idx = __g_musb.posted_evt_head++ % 32;
        vsf_eda_t *eda = __g_musb.posted_evts_eda[idx];
        vsf_evt_t evt = __g_musb.posted_evts[idx];
        if ((eda != NULL) && (eda->fn.evthandler != NULL)) {
            eda->fn.evthandler(eda, evt);
        }
    }
}

/*============================ TESTS =========================================*/

static void __test_common_fifo_size_msk_and_direction(void)
{
    __reset_hw();

    /* Exact powers of two: log2(size) - 3 */
    CHECK(vk_musb_fdrc_fifo_size_msk(8) == 0);
    CHECK(vk_musb_fdrc_fifo_size_msk(16) == 1);
    CHECK(vk_musb_fdrc_fifo_size_msk(64) == 3);
    CHECK(vk_musb_fdrc_fifo_size_msk(512) == 6);
    CHECK(vk_musb_fdrc_fifo_size_msk(1024) == 7);

    /* Non-powers-of-two round UP */
    CHECK(vk_musb_fdrc_fifo_size_msk(9) == 1);
    CHECK(vk_musb_fdrc_fifo_size_msk(63) == 3);
    CHECK(vk_musb_fdrc_fifo_size_msk(65) == 4);
    CHECK(vk_musb_fdrc_fifo_size_msk(513) == 7);

    vk_musb_fdrc_reg_t reg = { 0 };
    __fill_reg_info(&reg.info);

    /* Device mode: IN (0x81) -> TxFIFO, OUT (0x01) -> RxFIFO */
    __g_musb.common.DevCtl = 0;
    memset(&__g_musb.dyn_fifo, 0, sizeof(__g_musb.dyn_fifo));
    vk_musb_fdrc_set_fifo(&reg, 0x81, USB_EP_TYPE_BULK, 8, 64, 3);
    CHECK(__g_musb.dyn_fifo.TxFIFO1 == 8);
    CHECK(__g_musb.dyn_fifo.TxFIFO2 == (3u << 5));
    CHECK(__g_musb.dyn_fifo.RxFIFO1 == 0 && __g_musb.dyn_fifo.RxFIFO2 == 0);

    memset(&__g_musb.dyn_fifo, 0, sizeof(__g_musb.dyn_fifo));
    vk_musb_fdrc_set_fifo(&reg, 0x01, USB_EP_TYPE_BULK, 16, 64, 3);
    CHECK(__g_musb.dyn_fifo.RxFIFO1 == 16);
    CHECK(__g_musb.dyn_fifo.RxFIFO2 == (3u << 5));
    CHECK(__g_musb.dyn_fifo.TxFIFO1 == 0 && __g_musb.dyn_fifo.TxFIFO2 == 0);

    /* Host mode: IN (0x81) -> RxFIFO, OUT (0x01) -> TxFIFO */
    __g_musb.common.DevCtl = MUSB_DEVCTL_HOSTMODE;
    memset(&__g_musb.dyn_fifo, 0, sizeof(__g_musb.dyn_fifo));
    vk_musb_fdrc_set_fifo(&reg, 0x81, USB_EP_TYPE_BULK, 24, 64, 3);
    CHECK(__g_musb.dyn_fifo.RxFIFO1 == 24);
    CHECK(__g_musb.dyn_fifo.RxFIFO2 == (3u << 5));
    CHECK(__g_musb.dyn_fifo.TxFIFO1 == 0 && __g_musb.dyn_fifo.TxFIFO2 == 0);

    memset(&__g_musb.dyn_fifo, 0, sizeof(__g_musb.dyn_fifo));
    vk_musb_fdrc_set_fifo(&reg, 0x01, USB_EP_TYPE_BULK, 32, 64, 3);
    CHECK(__g_musb.dyn_fifo.TxFIFO1 == 32);
    CHECK(__g_musb.dyn_fifo.TxFIFO2 == (3u << 5));
    CHECK(__g_musb.dyn_fifo.RxFIFO1 == 0 && __g_musb.dyn_fifo.RxFIFO2 == 0);

    printf("[PASS] musb_fdrc_common_fifo_size_msk_and_dir\n");
}

static void __test_dcd_mps_roundup_ep0_race_and_irqs(void)
{
    __reset_hw();

    vk_musb_fdrc_dcd_t dcd = { .param = &__mock_dcd_param };
    usb_dc_cfg_t cfg = {
        .evthandler = __dcd_evthandler,
        .param = &dcd,
    };
    CHECK(vk_musb_fdrc_usbd_init(&dcd, &cfg) == VSF_ERR_NONE);
    CHECK((__g_musb.common.IntrUSBE &
          (MUSB_INTRUSBE_RESET | MUSB_INTRUSBE_SUSPEND | MUSB_INTRUSBE_RESUME | MUSB_INTRUSBE_SOF)) ==
          (MUSB_INTRUSBE_RESET | MUSB_INTRUSBE_SUSPEND | MUSB_INTRUSBE_RESUME | MUSB_INTRUSBE_SOF));

    /* Suspend / Resume / SOF / Reset IRQs */
    __g_musb.common.IntrUSB = MUSB_INTRUSB_SUSPEND | MUSB_INTRUSB_RESUME | MUSB_INTRUSB_SOF;
    __g_musb.common.IntrTx1 = 0;
    __g_musb.common.IntrRx1 = 0;
    __g_musb.dcd_event_cnt = 0;
    vk_musb_fdrc_usbd_irq(&dcd);
    CHECK(__g_musb.dcd_event_cnt == 3);
    CHECK(__g_musb.dcd_events[0] == USB_ON_SOF);
    CHECK(__g_musb.dcd_events[1] == USB_ON_RESUME);
    CHECK(__g_musb.dcd_events[2] == USB_ON_SUSPEND);
    CHECK((__g_musb.common.Power & MUSB_POWER_ENABLESUSPEND) != 0);

    /* Non-8B-aligned wMaxPacketSize rounds UP to 8-byte boundary */
    CHECK(vk_musb_fdrc_usbd_ep_add(&dcd, 0x80, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
    CHECK(vk_musb_fdrc_usbd_ep_add(&dcd, 0x81, USB_EP_TYPE_BULK, 13) == VSF_ERR_NONE);
    CHECK(vk_musb_fdrc_usbd_ep_get_size(&dcd, 0x81) == 16);
    CHECK(vk_musb_fdrc_usbd_ep_add(&dcd, 0x01, USB_EP_TYPE_BULK, 63) == VSF_ERR_NONE);
    CHECK(vk_musb_fdrc_usbd_ep_get_size(&dcd, 0x01) == 64);
    CHECK(vk_musb_fdrc_usbd_ep_add(&dcd, 0x82, USB_EP_TYPE_ISO, 1023) == VSF_ERR_NONE);
    CHECK(vk_musb_fdrc_usbd_ep_get_size(&dcd, 0x82) == 1024);

    /* EP0 SETUP race: second RXPKTRDY before get_setup() must NOT misclassify as DATA_OUT. */
    __g_musb.common.IntrUSB = 0;
    __g_musb.common.IntrTx1 = 0x01; /* EP0 */
    __g_musb.common.IntrRx1 = 0;
    __g_musb.ep.EP0.CSR0 = MUSBD_CSR0_RXPKTRDY;
    __g_musb.ep.EP0.Count0 = 8;
    __g_musb.dcd_event_cnt = 0;
    vk_musb_fdrc_usbd_irq(&dcd);
    CHECK((__g_musb.dcd_event_cnt == 1) && (__g_musb.dcd_events[0] == USB_ON_SETUP));
    CHECK(dcd.is_ep0_setup_pending);
    CHECK(dcd.out_mask == 0);

    /* Re-triggered RXPKTRDY while is_ep0_setup_pending == true */
    __g_musb.dcd_event_cnt = 0;
    vk_musb_fdrc_usbd_irq(&dcd);
    CHECK(__g_musb.dcd_event_cnt == 0);
    CHECK(dcd.out_mask == 0);

    /* Thread consumes SETUP via get_setup() -> clears is_ep0_setup_pending */
    uint8_t setup_bytes[8] = { 0x00, 0x09, 0x01, 0x00, 0x00, 0x00, 0x08, 0x00 };
    uint8_t *fifo0 = (uint8_t *)&__g_musb.fifo.FIFO[0];
    memcpy(fifo0, setup_bytes, 4);
    uint8_t read_setup[8] = { 0 };
    vk_musb_fdrc_usbd_get_setup(&dcd, read_setup);
    CHECK(!dcd.is_ep0_setup_pending);
    CHECK((__g_musb.ep.EP0.CSR0 & MUSBD_CSR0_SERVICEDRXPKGRDY) != 0);

    /* Now arm EP0 OUT and deliver data-stage RXPKTRDY -> must fire USB_ON_OUT */
    CHECK(vk_musb_fdrc_usbd_ep_transaction_enable_out(&dcd, 0) == VSF_ERR_NONE);
    __g_musb.ep.EP0.CSR0 = MUSBD_CSR0_RXPKTRDY;
    __g_musb.dcd_event_cnt = 0;
    vk_musb_fdrc_usbd_irq(&dcd);
    CHECK((__g_musb.dcd_event_cnt == 1) && (__g_musb.dcd_events[0] == USB_ON_OUT));

    /* Fini */
    vk_musb_fdrc_usbd_fini(&dcd);
    CHECK(__g_musb.common.IntrUSBE == 0);
    CHECK(__g_musb.dc_fini_cnt == 1);

    printf("[PASS] musb_fdrc_dcd_mps_ep0_race_and_irqs\n");
}

static void __test_hcd_iso_and_clean_fini(void)
{
    __reset_hw();

    vk_usbh_hcd_t hcd = {
        .drv = &vk_musb_fdrc_hcd_drv,
        .param = (void *)&__mock_hcd_param,
    };

    /* Init waits for HOSTMODE, then sets up teda and detects FSDEV connection. */
    CHECK(vk_musb_fdrc_hcd_drv.init_evthandler(NULL, VSF_EVT_INIT, &hcd) == VSF_ERR_NOT_READY);
    __g_musb.common.DevCtl |= MUSB_DEVCTL_HOSTMODE | MUSB_DEVCTL_FSDEV;
    CHECK(vk_musb_fdrc_hcd_drv.init_evthandler(NULL, VSF_EVT_TIMER, &hcd) == VSF_ERR_NONE);
    __pump_posted_evts(); /* VSF_MUSB_FDRC_HCD_EVT_CONN -> MUSB_POWER_RESET */
    CHECK((__g_musb.common.Power & MUSB_POWER_RESET) != 0);

    CHECK(hcd.priv != NULL);
    CHECK(__g_musb.last_teda != NULL);
    CHECK(vk_musb_fdrc_hcd_drv.is_dev_reset(&hcd, NULL));

    /* Submitting while not yet CONNECTED must return VSF_ERR_FAIL. */
    vk_usbh_hcd_urb_t *urb_early = vk_musb_fdrc_hcd_drv.alloc_urb(&hcd);
    CHECK(urb_early != NULL);
    CHECK(vk_musb_fdrc_hcd_drv.submit_urb(&hcd, urb_early) == VSF_ERR_FAIL);
    urb_early->transfer_flags |= __URB_NEED_FREE;
    vk_musb_fdrc_hcd_drv.free_urb(&hcd, urb_early);

    __g_musb.last_teda->use_as__vsf_eda_t.fn.evthandler(&__g_musb.last_teda->use_as__vsf_eda_t, VSF_EVT_TIMER);
    CHECK((__g_musb.common.Power & MUSB_POWER_RESET) == 0);
    __g_musb.last_teda->use_as__vsf_eda_t.fn.evthandler(&__g_musb.last_teda->use_as__vsf_eda_t, VSF_EVT_TIMER);
    CHECK(__g_musb.new_dev_cnt == 1);
    CHECK(!vk_musb_fdrc_hcd_drv.is_dev_reset(&hcd, NULL));

    /* ISO IN URB sets RxCSR2 ISO bit and non-zero RxFIFO2 size_msk. */
    vk_usbh_hcd_urb_t *urb_in = vk_musb_fdrc_hcd_drv.alloc_urb(&hcd);
    CHECK(urb_in != NULL);
    uint8_t in_buf[64] = { 0 };
    urb_in->pipe.is_pipe = 1;
    urb_in->pipe.endpoint = 1;
    urb_in->pipe.dir_in1out0 = 1;
    urb_in->pipe.type = USB_ENDPOINT_XFER_ISOC;
    urb_in->pipe.size = 64;
    urb_in->pipe.interval = 1;
    urb_in->buffer = in_buf;
    urb_in->transfer_length = 64;
    memset(&__g_musb.ep, 0, sizeof(__g_musb.ep));
    memset(&__g_musb.dyn_fifo, 0, sizeof(__g_musb.dyn_fifo));
    CHECK(vk_musb_fdrc_hcd_drv.submit_urb(&hcd, urb_in) == VSF_ERR_NONE);
    CHECK((__g_musb.ep.EPN.RxCSR2 & MUSBD_RXCSR2_ISO) != 0);
    CHECK((__g_musb.dyn_fifo.RxFIFO2 >> 5) == 3u);
    CHECK((__g_musb.ep.EPN.RxCSR1 & MUSBH_RXCSR1_REQPKT) != 0);

    /* ISO OUT URB sets TxCSR2 ISO | MODE and non-zero TxFIFO2 size_msk. */
    vk_usbh_hcd_urb_t *urb_out = vk_musb_fdrc_hcd_drv.alloc_urb(&hcd);
    CHECK(urb_out != NULL);
    uint8_t out_buf[64] = { 1, 2, 3 };
    urb_out->pipe.is_pipe = 1;
    urb_out->pipe.endpoint = 2;
    urb_out->pipe.dir_in1out0 = 0;
    urb_out->pipe.type = USB_ENDPOINT_XFER_ISOC;
    urb_out->pipe.size = 64;
    urb_out->pipe.interval = 1;
    urb_out->buffer = out_buf;
    urb_out->transfer_length = 64;
    memset(&__g_musb.ep, 0, sizeof(__g_musb.ep));
    memset(&__g_musb.dyn_fifo, 0, sizeof(__g_musb.dyn_fifo));
    CHECK(vk_musb_fdrc_hcd_drv.submit_urb(&hcd, urb_out) == VSF_ERR_NONE);
    CHECK((__g_musb.ep.EPN.TxCSR2 & (MUSBD_TXCSR2_ISO | MUSB_TXCSR2_MODE)) ==
          (MUSBD_TXCSR2_ISO | MUSB_TXCSR2_MODE));
    CHECK((__g_musb.dyn_fifo.TxFIFO2 >> 5) == 3u);
    CHECK((__g_musb.ep.EPN.TxCSR1 & MUSBH_TXCSR1_TXPKTRDY) != 0);

    /* Clean free_device + HCD fini() disconnects device, clears DevCtl/IRQs, frees musb. */
    vk_musb_fdrc_hcd_drv.free_device(&hcd, NULL);
    CHECK(__g_musb.urb_complete_cnt == 2);
    vsf_heap_free(urb_in);
    vsf_heap_free(urb_out);

    CHECK(vk_musb_fdrc_hcd_drv.fini(&hcd) == VSF_ERR_NONE);
    CHECK(hcd.priv == NULL);
    CHECK(__g_musb.disconn_dev_cnt == 1);
    CHECK(__g_musb.hc_irq_dis_cnt == 1);
    CHECK(__g_musb.timer_cancel_cnt >= 1);
    CHECK(__g_musb.common.IntrUSBE == 0);
    CHECK((__g_musb.common.DevCtl & (MUSB_DEVCTL_SESSION | MUSB_DEVCTL_HOSTREQ)) == 0);
    CHECK(__g_musb.alloc_cnt == __g_musb.free_cnt);

    printf("[PASS] musb_fdrc_hcd_iso_and_clean_fini\n");
}

int main(void)
{
    __test_common_fifo_size_msk_and_direction();
    __test_dcd_mps_roundup_ep0_race_and_irqs();
    __test_hcd_iso_and_clean_fini();
    printf("ALL VSF MUSB_FDRC UNIT TESTS PASSED\n");
    return 0;
}
