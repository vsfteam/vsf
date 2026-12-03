#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT_HCD__
#define __VSF_USBH_CLASS_IMPLEMENT_HUB__

#include "component/usb/driver/otg/musb/fdrc/vsf_musb_fdrc_hcd.h"
#include "component/usb/driver/otg/musb/fdrc/__vsf_musb_fdrc_common.h"

#include <assert.h>
#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern bool g_vsf_test_catch_assert;
extern int g_vsf_test_assert_count;
extern const char *g_vsf_test_last_assert_expr;
extern const char *g_vsf_test_last_assert_file;
extern int g_vsf_test_last_assert_line;
extern jmp_buf g_vsf_test_assert_jmp;

extern vsf_eda_t *g_mock_registered_teda;
extern bool g_mock_timer_armed;
extern uint32_t g_mock_timer_ms;
extern int g_mock_timer_set_count;
extern int g_mock_timer_cancel_count;
extern int g_mock_post_msg_fail_count;
extern int g_mock_post_msg_rejected_total;

extern void mock_eda_reset(void);
extern int mock_eda_pending_count(void);
extern bool mock_eda_step_one(void);
extern int mock_eda_drain(int max_steps);
extern bool mock_eda_fire_timer(void);

#define MOCK_EP_NUM         4
#define MOCK_FIFO_SLOTS     8

typedef struct mock_musb_hw_t {
    vk_musb_fdrc_common_reg_t common;
    vk_musb_fdrc_ep_reg_t ep_regs[16];
    vk_musb_fdrc_fifo_reg_t fifo_reg;
    vk_musb_fdrc_epn_dynfifo_reg_t dyn_fifo;
    usb_ip_irqhandler_t irqhandler;
    void *irq_param;
    uint8_t ep_num;
    bool irq_enabled;
} mock_musb_hw_t;

static mock_musb_hw_t g_hw;

static bool g_fifo_used[MOCK_FIFO_SLOTS];
static int g_fifo_alloc_count = 0;
static int g_fifo_free_count = 0;
static int g_fifo_free_zero_count = 0;
static int g_fifo_double_free_count = 0;

static vk_usbh_dev_t g_mock_dev;
static int g_new_dev_count = 0;
static enum usb_device_speed_t g_last_dev_speed = USB_SPEED_UNKNOWN;
static int g_disconn_dev_count = 0;
static int g_urb_complete_count = 0;
static vk_usbh_hcd_urb_t *g_last_completed_urb = NULL;
static int16_t g_last_completed_status = 0;
static uint32_t g_last_completed_actual = 0;
static int g_urb_free_buf_count = 0;

static void mock_reset_all(uint8_t ep_num)
{
    memset(&g_hw, 0, sizeof(g_hw));
    g_hw.ep_num = ep_num;
    memset(g_fifo_used, 0, sizeof(g_fifo_used));
    g_fifo_alloc_count = 0;
    g_fifo_free_count = 0;
    g_fifo_free_zero_count = 0;
    g_fifo_double_free_count = 0;

    memset(&g_mock_dev, 0, sizeof(g_mock_dev));
    g_new_dev_count = 0;
    g_last_dev_speed = USB_SPEED_UNKNOWN;
    g_disconn_dev_count = 0;
    g_urb_complete_count = 0;
    g_last_completed_urb = NULL;
    g_last_completed_status = 0;
    g_last_completed_actual = 0;
    g_urb_free_buf_count = 0;

    g_vsf_test_catch_assert = false;
    g_vsf_test_assert_count = 0;
    mock_eda_reset();
}

static void *mock_get_ep_reg(void *param, uint8_t ep)
{
    mock_musb_hw_t *hw = (mock_musb_hw_t *)param;
    return &hw->ep_regs[ep & 0x0F];
}

static vsf_err_t mock_hc_ip_init(usb_hc_ip_cfg_t *cfg)
{
    g_hw.irqhandler = cfg->irqhandler;
    g_hw.irq_param = cfg->param;
    g_hw.common.Power = 0;
    return VSF_ERR_NONE;
}

static void mock_hc_ip_get_info(usb_hc_ip_info_t *info)
{
    vk_musb_fdrc_hc_ip_info_t *minfo = (vk_musb_fdrc_hc_ip_info_t *)info;
    memset(minfo, 0, sizeof(*minfo));
    minfo->ep_num = g_hw.ep_num;
    minfo->Common = &g_hw.common;
    minfo->EP = &g_hw.ep_regs[0];
    minfo->FIFO = &g_hw.fifo_reg;
    minfo->DynFIFO = &g_hw.dyn_fifo;
    minfo->param = &g_hw;
    minfo->get_ep_reg = mock_get_ep_reg;
}

static void mock_hc_ip_irq_enable(void) { g_hw.irq_enabled = true; }
static void mock_hc_ip_irq_disable(void) { g_hw.irq_enabled = false; }
static void mock_hc_ip_irq(void)
{
    if (g_hw.irqhandler != NULL) {
        g_hw.irqhandler(g_hw.irq_param);
    }
}

static const i_usb_hc_ip_t g_mock_hc_ip_op = {
    .Init = mock_hc_ip_init,
    .GetInfo = mock_hc_ip_get_info,
    .IrqEnable = mock_hc_ip_irq_enable,
    .IrqDisable = mock_hc_ip_irq_disable,
    .Irq = mock_hc_ip_irq,
};

uint_fast16_t vsf_musb_fdrc_hcd_alloc_fifo(vk_usbh_hcd_t *hcd, vk_usbh_pipe_t pipe)
{
    (void)hcd;
    (void)pipe;
    for (int i = 0; i < MOCK_FIFO_SLOTS; i++) {
        if (!g_fifo_used[i]) {
            g_fifo_used[i] = true;
            g_fifo_alloc_count++;
            return (uint_fast16_t)(8 * (i + 1));
        }
    }
    return 0;
}

void vsf_musb_fdrc_hcd_free_fifo(vk_usbh_hcd_t *hcd, uint_fast16_t fifo)
{
    (void)hcd;
    if (fifo == 0) {
        g_fifo_free_zero_count++;
        return;
    }
    int idx = (int)(fifo / 8) - 1;
    if (idx < 0 || idx >= MOCK_FIFO_SLOTS) {
        g_fifo_double_free_count++;
        return;
    }
    if (!g_fifo_used[idx]) {
        g_fifo_double_free_count++;
        return;
    }
    g_fifo_used[idx] = false;
    g_fifo_free_count++;
}

vk_usbh_dev_t *vk_usbh_new_device(vk_usbh_t *usbh, enum usb_device_speed_t speed,
                                  vk_usbh_dev_t *dev_parent, uint_fast8_t idx)
{
    (void)usbh;
    (void)dev_parent;
    (void)idx;
    g_new_dev_count++;
    g_last_dev_speed = speed;
    return &g_mock_dev;
}

void vk_usbh_disconnect_device(vk_usbh_t *usbh, vk_usbh_dev_t *dev)
{
    (void)usbh;
    (void)dev;
    g_disconn_dev_count++;
}

void vk_usbh_hcd_urb_complete(vk_usbh_hcd_urb_t *urb)
{
    g_urb_complete_count++;
    g_last_completed_urb = urb;
    g_last_completed_status = urb->status;
    g_last_completed_actual = urb->actual_length;
}

void vk_usbh_hcd_urb_free_buffer(vk_usbh_hcd_urb_t *urb)
{
    g_urb_free_buf_count++;
    if (urb->free_buffer != NULL) {
        urb->free_buffer(urb->free_buffer_param);
        urb->free_buffer = NULL;
    }
    urb->buffer = NULL;
}

static void hcd_init_to_connected(vk_usbh_hcd_t *hcd, vk_musb_fdrc_hcd_param_t *param,
                                  uint8_t ep_num, uint8_t speed_bit)
{
    mock_reset_all(ep_num);
    memset(hcd, 0, sizeof(*hcd));
    param->op = &g_mock_hc_ip_op;
    param->priority = vsf_arch_prio_0;
    hcd->drv = &vk_musb_fdrc_hcd_drv;
    hcd->param = param;

    vsf_err_t err = hcd->drv->init_evthandler(NULL, VSF_EVT_INIT, hcd);
    assert(err == VSF_ERR_NOT_READY);
    assert(g_mock_timer_armed);

    g_hw.common.DevCtl |= MUSB_DEVCTL_HOSTMODE;
    err = hcd->drv->init_evthandler(NULL, VSF_EVT_TIMER, hcd);
    assert(err == VSF_ERR_NONE);
    assert(g_hw.common.IntrUSBE == MUSB_INTRUSBE_CONN);
    assert(g_hw.common.IntrTx1E == 0x01);

    g_hw.common.IntrUSB = MUSB_INTRUSB_CONN;
    mock_hc_ip_irq();
    g_hw.common.IntrUSB = 0;
    assert(mock_eda_drain(10) == 1);
    assert((g_hw.common.Power & MUSB_POWER_RESET) != 0);
    assert(g_mock_timer_armed && g_mock_timer_ms == 100);

    assert(mock_eda_fire_timer());
    assert((g_hw.common.Power & MUSB_POWER_RESET) == 0);
    assert(g_mock_timer_armed && g_mock_timer_ms == 100);

    g_hw.common.DevCtl |= speed_bit;
    assert(mock_eda_fire_timer());
    assert(g_new_dev_count == 1);
    assert(g_hw.common.IntrUSBE == MUSB_INTRUSBE_DISCON);
}

static void hcd_teardown(vk_usbh_hcd_t *hcd)
{
    if (hcd->priv != NULL) {
        free(hcd->priv);
        hcd->priv = NULL;
    }
}

static void fire_ep0_irq(void)
{
    g_hw.common.IntrTx1 = 0x01;
    mock_hc_ip_irq();
    g_hw.common.IntrTx1 = 0;
}

static void fire_epn_tx_irq(uint8_t epidx)
{
    if (epidx < 8) {
        g_hw.common.IntrTx1 = (uint8_t)(1u << epidx);
    } else {
        g_hw.common.IntrTx2 = (uint8_t)(1u << (epidx - 8));
    }
    mock_hc_ip_irq();
    g_hw.common.IntrTx1 = 0;
    g_hw.common.IntrTx2 = 0;
}

static void fire_epn_rx_irq(uint8_t epidx)
{
    if (epidx < 8) {
        g_hw.common.IntrRx1 = (uint8_t)(1u << epidx);
    } else {
        g_hw.common.IntrRx2 = (uint8_t)(1u << (epidx - 8));
    }
    mock_hc_ip_irq();
    g_hw.common.IntrRx1 = 0;
    g_hw.common.IntrRx2 = 0;
}

static void test_init_connect_reset_disconnect(void)
{
    vk_usbh_hcd_t hcd;
    vk_musb_fdrc_hcd_param_t param;
    hcd_init_to_connected(&hcd, &param, MOCK_EP_NUM, MUSB_DEVCTL_FSDEV);
    assert(g_last_dev_speed == USB_SPEED_FULL);
    assert(!hcd.drv->is_dev_reset(&hcd, NULL));

    g_hw.common.Frame1 = 0x34;
    g_hw.common.Frame2 = 0x05;
    assert(hcd.drv->get_frame_number(&hcd) == 0x0534);

    assert(hcd.drv->reset_dev(&hcd, NULL) == VSF_ERR_NONE);
    assert(mock_eda_drain(10) == 1);
    assert(hcd.drv->is_dev_reset(&hcd, NULL));
    assert(mock_eda_fire_timer());
    assert(mock_eda_fire_timer());
    assert(!hcd.drv->is_dev_reset(&hcd, NULL));
    assert(g_new_dev_count == 1);

    g_hw.common.IntrUSB = MUSB_INTRUSB_DISCON;
    mock_hc_ip_irq();
    g_hw.common.IntrUSB = 0;
    assert(mock_eda_drain(10) == 1);
    assert(g_disconn_dev_count == 1);
    assert(g_hw.common.FAddr == 0);
    assert(g_hw.common.IntrUSBE == MUSB_INTRUSBE_CONN);

    hcd_teardown(&hcd);
    printf("[PASS] test_init_connect_reset_disconnect\n");
}

static void test_ep0_control_in_3stage(void)
{
    vk_usbh_hcd_t hcd;
    vk_musb_fdrc_hcd_param_t param;
    hcd_init_to_connected(&hcd, &param, MOCK_EP_NUM, MUSB_DEVCTL_FSDEV);

    vk_usbh_hcd_urb_t *urb = hcd.drv->alloc_urb(&hcd);
    assert(urb != NULL);
    uint8_t buf[18];
    memset(buf, 0, sizeof(buf));
    urb->pipe.endpoint = 0;
    urb->pipe.type = USB_ENDPOINT_XFER_CONTROL;
    urb->pipe.size = 8;
    urb->pipe.dir_in1out0 = 1;
    urb->buffer = buf;
    urb->transfer_length = 18;
    urb->setup_packet.bRequestType = 0x80;
    urb->setup_packet.bRequest = 0x06;
    urb->setup_packet.wLength = 18;

    assert(hcd.drv->submit_urb(&hcd, urb) == VSF_ERR_NONE);
    assert((g_hw.ep_regs[0].EP0.CSR0 & (MUSBH_CSR0_TXPKTRDY | MUSBH_CSR0_SETUPPKT)) ==
           (MUSBH_CSR0_TXPKTRDY | MUSBH_CSR0_SETUPPKT));

    g_hw.ep_regs[0].EP0.CSR0 &= ~MUSBH_CSR0_TXPKTRDY;
    fire_ep0_irq();
    assert((g_hw.ep_regs[0].EP0.CSR0 & MUSBH_CSR0_REQPKT) != 0);

    g_hw.fifo_reg.FIFO[0] = 0xAA;
    g_hw.ep_regs[0].EP0.Count0 = 8;
    g_hw.ep_regs[0].EP0.CSR0 = MUSBH_CSR0_RXPKTRDY;
    fire_ep0_irq();
    assert(urb->actual_length == 8);
    assert((g_hw.ep_regs[0].EP0.CSR0 & MUSBH_CSR0_REQPKT) != 0);

    g_hw.fifo_reg.FIFO[0] = 0xBB;
    g_hw.ep_regs[0].EP0.Count0 = 8;
    g_hw.ep_regs[0].EP0.CSR0 = MUSBH_CSR0_RXPKTRDY;
    fire_ep0_irq();
    assert(urb->actual_length == 16);

    g_hw.fifo_reg.FIFO[0] = 0xCC;
    g_hw.ep_regs[0].EP0.Count0 = 2;
    g_hw.ep_regs[0].EP0.CSR0 = MUSBH_CSR0_RXPKTRDY;
    fire_ep0_irq();
    assert(urb->actual_length == 18);
    assert((g_hw.ep_regs[0].EP0.CSR0 & (MUSBH_CSR0_TXPKTRDY | MUSBH_CSR0_STATUSPKT)) ==
           (MUSBH_CSR0_TXPKTRDY | MUSBH_CSR0_STATUSPKT));

    g_hw.ep_regs[0].EP0.CSR0 &= ~MUSBH_CSR0_TXPKTRDY;
    fire_ep0_irq();
    assert(g_urb_complete_count == 1);
    assert(g_last_completed_status == URB_OK);
    assert(g_last_completed_actual == 18);
    assert(buf[0] == 0xAA && buf[8] == 0xBB && buf[16] == 0xCC);

    urb->transfer_flags = __URB_NEED_FREE;
    hcd.drv->free_urb(&hcd, urb);
    hcd_teardown(&hcd);
    printf("[PASS] test_ep0_control_in_3stage\n");
}

static void test_ep0_control_in_short_prefix_and_zlp(void)
{
    vk_usbh_hcd_t hcd;
    vk_musb_fdrc_hcd_param_t param;
    hcd_init_to_connected(&hcd, &param, MOCK_EP_NUM, MUSB_DEVCTL_FSDEV);

    vk_usbh_hcd_urb_t *urb = hcd.drv->alloc_urb(&hcd);
    assert(urb != NULL);
    uint8_t buf[18];
    urb->pipe.endpoint = 0;
    urb->pipe.type = USB_ENDPOINT_XFER_CONTROL;
    urb->pipe.size = 8;
    urb->pipe.dir_in1out0 = 1;
    urb->buffer = buf;
    urb->transfer_length = 18;
    urb->setup_packet.bRequestType = 0x80;
    urb->setup_packet.bRequest = 0x06;
    urb->setup_packet.wLength = 18;

    memset(buf, 0x55, sizeof(buf));
    assert(hcd.drv->submit_urb(&hcd, urb) == VSF_ERR_NONE);
    g_hw.ep_regs[0].EP0.CSR0 &= ~MUSBH_CSR0_TXPKTRDY;
    fire_ep0_irq();
    assert((g_hw.ep_regs[0].EP0.CSR0 & MUSBH_CSR0_REQPKT) != 0);

    g_hw.fifo_reg.FIFO[0] = 0xA1;
    g_hw.ep_regs[0].EP0.Count0 = 3;
    g_hw.ep_regs[0].EP0.CSR0 = MUSBH_CSR0_RXPKTRDY;
    fire_ep0_irq();
    assert(urb->actual_length == 3);
    assert((g_hw.ep_regs[0].EP0.CSR0 & MUSBH_CSR0_REQPKT) == 0);
    assert((g_hw.ep_regs[0].EP0.CSR0 & (MUSBH_CSR0_TXPKTRDY | MUSBH_CSR0_STATUSPKT)) ==
           (MUSBH_CSR0_TXPKTRDY | MUSBH_CSR0_STATUSPKT));
    assert(buf[0] == 0xA1 && buf[2] == 0xA1 && buf[3] == 0x55);

    g_hw.ep_regs[0].EP0.CSR0 &= ~MUSBH_CSR0_TXPKTRDY;
    fire_ep0_irq();
    assert(g_urb_complete_count == 1);
    assert(g_last_completed_status == URB_OK);
    assert(g_last_completed_actual == 3);

    memset(buf, 0x55, sizeof(buf));
    assert(hcd.drv->submit_urb(&hcd, urb) == VSF_ERR_NONE);
    g_hw.ep_regs[0].EP0.CSR0 &= ~MUSBH_CSR0_TXPKTRDY;
    fire_ep0_irq();
    assert((g_hw.ep_regs[0].EP0.CSR0 & MUSBH_CSR0_REQPKT) != 0);

    g_hw.ep_regs[0].EP0.Count0 = 0;
    g_hw.ep_regs[0].EP0.CSR0 = MUSBH_CSR0_RXPKTRDY;
    fire_ep0_irq();
    assert(urb->actual_length == 0);
    assert((g_hw.ep_regs[0].EP0.CSR0 & MUSBH_CSR0_REQPKT) == 0);
    assert((g_hw.ep_regs[0].EP0.CSR0 & (MUSBH_CSR0_TXPKTRDY | MUSBH_CSR0_STATUSPKT)) ==
           (MUSBH_CSR0_TXPKTRDY | MUSBH_CSR0_STATUSPKT));
    assert(buf[0] == 0x55);

    g_hw.ep_regs[0].EP0.CSR0 &= ~MUSBH_CSR0_TXPKTRDY;
    fire_ep0_irq();
    assert(g_urb_complete_count == 2);
    assert(g_last_completed_status == URB_OK);
    assert(g_last_completed_actual == 0);

    memset(buf, 0x55, sizeof(buf));
    assert(hcd.drv->submit_urb(&hcd, urb) == VSF_ERR_NONE);
    g_hw.ep_regs[0].EP0.CSR0 &= ~MUSBH_CSR0_TXPKTRDY;
    fire_ep0_irq();
    g_hw.fifo_reg.FIFO[0] = 0xB2;
    g_hw.ep_regs[0].EP0.Count0 = 8;
    g_hw.ep_regs[0].EP0.CSR0 = MUSBH_CSR0_RXPKTRDY;
    fire_ep0_irq();
    assert(urb->actual_length == 8);
    assert((g_hw.ep_regs[0].EP0.CSR0 & MUSBH_CSR0_REQPKT) != 0);
    assert((g_hw.ep_regs[0].EP0.CSR0 & MUSBH_CSR0_STATUSPKT) == 0);

    g_hw.fifo_reg.FIFO[0] = 0xC3;
    g_hw.ep_regs[0].EP0.Count0 = 5;
    g_hw.ep_regs[0].EP0.CSR0 = MUSBH_CSR0_RXPKTRDY;
    fire_ep0_irq();
    assert(urb->actual_length == 13);
    assert((g_hw.ep_regs[0].EP0.CSR0 & MUSBH_CSR0_REQPKT) == 0);
    assert((g_hw.ep_regs[0].EP0.CSR0 & (MUSBH_CSR0_TXPKTRDY | MUSBH_CSR0_STATUSPKT)) ==
           (MUSBH_CSR0_TXPKTRDY | MUSBH_CSR0_STATUSPKT));
    assert(buf[0] == 0xB2 && buf[7] == 0xB2 && buf[8] == 0xC3 && buf[12] == 0xC3 && buf[13] == 0x55);

    g_hw.ep_regs[0].EP0.CSR0 &= ~MUSBH_CSR0_TXPKTRDY;
    fire_ep0_irq();
    assert(g_urb_complete_count == 3);
    assert(g_last_completed_status == URB_OK);
    assert(g_last_completed_actual == 13);

    urb->transfer_flags = __URB_NEED_FREE;
    hcd.drv->free_urb(&hcd, urb);
    hcd_teardown(&hcd);
    printf("[PASS] test_ep0_control_in_short_prefix_and_zlp\n");
}

static void test_ep0_set_address_and_out_data(void)
{
    vk_usbh_hcd_t hcd;
    vk_musb_fdrc_hcd_param_t param;
    hcd_init_to_connected(&hcd, &param, MOCK_EP_NUM, MUSB_DEVCTL_FSDEV);

    vk_usbh_hcd_urb_t *urb = hcd.drv->alloc_urb(&hcd);
    assert(urb != NULL);
    urb->pipe.endpoint = 0;
    urb->pipe.type = USB_ENDPOINT_XFER_CONTROL;
    urb->pipe.size = 8;
    urb->pipe.dir_in1out0 = 0;
    urb->transfer_length = 0;
    urb->setup_packet.bRequestType = 0x00;
    urb->setup_packet.bRequest = 0x05;
    urb->setup_packet.wValue = 7;

    assert(hcd.drv->submit_urb(&hcd, urb) == VSF_ERR_NONE);
    g_hw.ep_regs[0].EP0.CSR0 &= ~MUSBH_CSR0_TXPKTRDY;
    fire_ep0_irq();
    assert((g_hw.ep_regs[0].EP0.CSR0 & (MUSBH_CSR0_REQPKT | MUSBH_CSR0_STATUSPKT)) ==
           (MUSBH_CSR0_REQPKT | MUSBH_CSR0_STATUSPKT));

    g_hw.ep_regs[0].EP0.CSR0 |= MUSBH_CSR0_RXPKTRDY;
    fire_ep0_irq();
    assert(g_urb_complete_count == 1);
    assert(g_last_completed_status == URB_OK);
    assert(g_hw.common.FAddr == 7);

    uint8_t out_buf[12];
    memset(out_buf, 0x5A, sizeof(out_buf));
    urb->setup_packet.bRequest = 0x09;
    urb->buffer = out_buf;
    urb->transfer_length = 12;
    assert(hcd.drv->submit_urb(&hcd, urb) == VSF_ERR_NONE);
    g_hw.ep_regs[0].EP0.CSR0 &= ~MUSBH_CSR0_TXPKTRDY;
    fire_ep0_irq();
    assert((g_hw.ep_regs[0].EP0.CSR0 & MUSBH_CSR0_TXPKTRDY) != 0);
    fire_ep0_irq();
    assert(urb->actual_length == 8);
    fire_ep0_irq();
    assert(urb->actual_length == 12);
    assert((g_hw.ep_regs[0].EP0.CSR0 & (MUSBH_CSR0_REQPKT | MUSBH_CSR0_STATUSPKT)) ==
           (MUSBH_CSR0_REQPKT | MUSBH_CSR0_STATUSPKT));
    g_hw.ep_regs[0].EP0.CSR0 |= MUSBH_CSR0_RXPKTRDY;
    fire_ep0_irq();
    assert(g_urb_complete_count == 2);
    assert(g_last_completed_status == URB_OK);
    assert(g_last_completed_actual == 12);

    urb->transfer_flags = __URB_NEED_FREE;
    hcd.drv->free_urb(&hcd, urb);
    hcd_teardown(&hcd);
    printf("[PASS] test_ep0_set_address_and_out_data\n");
}

static void test_epn_bulk_in_out_and_short_pkt(void)
{
    vk_usbh_hcd_t hcd;
    vk_musb_fdrc_hcd_param_t param;
    hcd_init_to_connected(&hcd, &param, MOCK_EP_NUM, MUSB_DEVCTL_FSDEV);

    vk_usbh_hcd_urb_t *urb_out = hcd.drv->alloc_urb(&hcd);
    uint8_t tx_buf[16];
    memset(tx_buf, 0x33, sizeof(tx_buf));
    urb_out->pipe.endpoint = 2;
    urb_out->pipe.type = USB_ENDPOINT_XFER_BULK;
    urb_out->pipe.size = 8;
    urb_out->pipe.dir_in1out0 = 0;
    urb_out->buffer = tx_buf;
    urb_out->transfer_length = 16;

    assert(hcd.drv->submit_urb(&hcd, urb_out) == VSF_ERR_NONE);
    assert((g_hw.common.IntrTx1E & (1u << 1)) != 0);
    assert(g_hw.ep_regs[1].EPN.TxType == ((USB_ENDPOINT_XFER_BULK << 4) | 2));
    assert(g_hw.ep_regs[1].EPN.TxMAXP == 1);
    assert((g_hw.ep_regs[1].EPN.TxCSR1 & MUSBH_TXCSR1_TXPKTRDY) != 0);

    fire_epn_tx_irq(1);
    assert(urb_out->actual_length == 8);
    fire_epn_tx_irq(1);
    assert(g_urb_complete_count == 1);
    assert(g_last_completed_status == URB_OK);
    assert(g_last_completed_actual == 16);

    vk_usbh_hcd_urb_t *urb_in = hcd.drv->alloc_urb(&hcd);
    uint8_t rx_buf[16];
    memset(rx_buf, 0, sizeof(rx_buf));
    urb_in->pipe.endpoint = 3;
    urb_in->pipe.type = USB_ENDPOINT_XFER_BULK;
    urb_in->pipe.size = 8;
    urb_in->pipe.dir_in1out0 = 1;
    urb_in->buffer = rx_buf;
    urb_in->transfer_length = 16;

    assert(hcd.drv->submit_urb(&hcd, urb_in) == VSF_ERR_NONE);
    assert((g_hw.common.IntrRx1E & (1u << 1)) != 0);
    assert(g_hw.ep_regs[1].EPN.RxType == ((USB_ENDPOINT_XFER_BULK << 4) | 3));
    assert((g_hw.ep_regs[1].EPN.RxCSR1 & MUSBH_RXCSR1_REQPKT) != 0);

    g_hw.fifo_reg.FIFO[1] = 0x77;
    g_hw.ep_regs[1].EPN.RxCount1 = 5;
    g_hw.ep_regs[1].EPN.RxCount2 = 0;
    g_hw.ep_regs[1].EPN.RxCSR1 = MUSBH_RXCSR1_RXPKTRDY;
    fire_epn_rx_irq(1);
    assert(g_urb_complete_count == 2);
    assert(g_last_completed_status == URB_OK);
    assert(g_last_completed_actual == 5);
    assert(rx_buf[0] == 0x77 && rx_buf[4] == 0x77);

    urb_out->transfer_flags = __URB_NEED_FREE;
    urb_in->transfer_flags = __URB_NEED_FREE;
    hcd.drv->free_urb(&hcd, urb_out);
    hcd.drv->free_urb(&hcd, urb_in);
    hcd_teardown(&hcd);
    printf("[PASS] test_epn_bulk_in_out_and_short_pkt\n");
}

static void test_error_handling_stall_nak_buserr(void)
{
    vk_usbh_hcd_t hcd;
    vk_musb_fdrc_hcd_param_t param;
    hcd_init_to_connected(&hcd, &param, MOCK_EP_NUM, MUSB_DEVCTL_FSDEV);

    vk_usbh_hcd_urb_t *urb0 = hcd.drv->alloc_urb(&hcd);
    urb0->pipe.endpoint = 0;
    urb0->pipe.type = USB_ENDPOINT_XFER_CONTROL;
    urb0->pipe.size = 8;
    urb0->pipe.dir_in1out0 = 1;
    urb0->transfer_length = 0;

    uint8_t ep0_errs[3] = { MUSBH_CSR0_RXSTALL, MUSBH_CSR0_NAKTIMEOUT, MUSBH_CSR0_ERROR };
    for (int i = 0; i < 3; i++) {
        assert(hcd.drv->submit_urb(&hcd, urb0) == VSF_ERR_NONE);
        g_hw.ep_regs[0].EP0.CSR0 = ep0_errs[i];
        fire_ep0_irq();
        assert(g_urb_complete_count == i + 1);
        assert(g_last_completed_status == VSF_ERR_FAIL);
        assert((g_hw.ep_regs[0].EP0.CSR0 & MUSBH_CSR0_ERRMASK) == 0);
    }

    vk_usbh_hcd_urb_t *urb_in = hcd.drv->alloc_urb(&hcd);
    uint8_t rx_buf[8];
    urb_in->pipe.endpoint = 1;
    urb_in->pipe.type = USB_ENDPOINT_XFER_BULK;
    urb_in->pipe.size = 8;
    urb_in->pipe.dir_in1out0 = 1;
    urb_in->buffer = rx_buf;
    urb_in->transfer_length = 8;

    uint8_t rx_errs[3] = { MUSBH_RXCSR1_RXSTALL, MUSBH_RXCSR1_NAKTIMEOUT, MUSBH_RXCSR1_ERROR };
    for (int i = 0; i < 3; i++) {
        assert(hcd.drv->submit_urb(&hcd, urb_in) == VSF_ERR_NONE);
        g_hw.ep_regs[1].EPN.RxCSR1 = rx_errs[i];
        fire_epn_rx_irq(1);
        assert(g_urb_complete_count == 4 + i);
        assert(g_last_completed_status == VSF_ERR_FAIL);
        assert((g_hw.ep_regs[1].EPN.RxCSR1 & MUSBH_RXCSR1_ERRMASK) == 0);
    }

    urb0->transfer_flags = __URB_NEED_FREE;
    urb_in->transfer_flags = __URB_NEED_FREE;
    hcd.drv->free_urb(&hcd, urb0);
    hcd.drv->free_urb(&hcd, urb_in);
    hcd_teardown(&hcd);
    printf("[PASS] test_error_handling_stall_nak_buserr\n");
}

static void test_disconnect_cleanup_in_flight(void)
{
    vk_usbh_hcd_t hcd;
    vk_musb_fdrc_hcd_param_t param;
    hcd_init_to_connected(&hcd, &param, MOCK_EP_NUM, MUSB_DEVCTL_FSDEV);

    vk_usbh_hcd_urb_t *urb_in = hcd.drv->alloc_urb(&hcd);
    uint8_t rx_buf[8];
    urb_in->pipe.endpoint = 1;
    urb_in->pipe.type = USB_ENDPOINT_XFER_BULK;
    urb_in->pipe.size = 8;
    urb_in->pipe.dir_in1out0 = 1;
    urb_in->buffer = rx_buf;
    urb_in->transfer_length = 8;
    assert(hcd.drv->submit_urb(&hcd, urb_in) == VSF_ERR_NONE);
    assert(g_fifo_alloc_count == 1);

    hcd.drv->free_device(&hcd, NULL);
    assert(g_hw.common.IntrRx1E == 0);
    assert(g_hw.common.IntrTx1E == 0x01);
    assert(g_fifo_free_count == 1);
    assert(g_urb_complete_count == 1);
    assert(g_last_completed_status == URB_CANCELED);

    free(urb_in);
    hcd_teardown(&hcd);
    printf("[PASS] test_disconnect_cleanup_in_flight\n");
}

static void probe_bug1_cancel_inflight_uaf(bool trigger_asan_uaf)
{
    vk_usbh_hcd_t hcd;
    vk_musb_fdrc_hcd_param_t param;
    hcd_init_to_connected(&hcd, &param, MOCK_EP_NUM, MUSB_DEVCTL_FSDEV);

    vk_usbh_hcd_urb_t *urb = hcd.drv->alloc_urb(&hcd);
    urb->pipe.endpoint = 0;
    urb->pipe.type = USB_ENDPOINT_XFER_CONTROL;
    urb->pipe.size = 8;
    urb->pipe.dir_in1out0 = 0;
    urb->transfer_length = 0;
    urb->transfer_flags = __URB_NEED_FREE;

    assert(hcd.drv->submit_urb(&hcd, urb) == VSF_ERR_NONE);
    hcd.drv->free_urb(&hcd, urb);
    fire_ep0_irq();
    assert(mock_eda_pending_count() == 1);
    assert(mock_eda_drain(10) == 1);

    if (trigger_asan_uaf) {
        hcd.drv->free_device(&hcd, NULL);
    }

    hcd_teardown(&hcd);
    printf("[BUG-CONFIRMED] B1: cancel in-flight URB leaves freed node dangling in urb_list (vsf_musb_fdrc_hcd.c:357-360,461-466)\n");
}

static void probe_bug2_ep_mask_leak_on_free_urb(void)
{
    vk_usbh_hcd_t hcd;
    vk_musb_fdrc_hcd_param_t param;
    hcd_init_to_connected(&hcd, &param, MOCK_EP_NUM, MUSB_DEVCTL_FSDEV);

    uint8_t buf[8];
    memset(buf, 0, sizeof(buf));
    for (int i = 0; i < MOCK_EP_NUM - 1; i++) {
        vk_usbh_hcd_urb_t *urb = hcd.drv->alloc_urb(&hcd);
        urb->pipe.endpoint = (uint8_t)(i + 1);
        urb->pipe.type = USB_ENDPOINT_XFER_BULK;
        urb->pipe.size = 8;
        urb->pipe.dir_in1out0 = 1;
        urb->buffer = buf;
        urb->transfer_length = 8;
        assert(hcd.drv->submit_urb(&hcd, urb) == VSF_ERR_NONE);
        g_hw.ep_regs[i + 1].EPN.RxCount1 = 8;
        g_hw.ep_regs[i + 1].EPN.RxCSR1 = MUSBH_RXCSR1_RXPKTRDY;
        fire_epn_rx_irq((uint8_t)(i + 1));
        urb->transfer_flags = __URB_NEED_FREE;
        hcd.drv->free_urb(&hcd, urb);
    }
    assert(g_fifo_alloc_count == MOCK_EP_NUM - 1);
    assert(g_fifo_free_count == MOCK_EP_NUM - 1);
    assert(g_hw.common.IntrRx1E == 0x0E);

    vk_usbh_hcd_urb_t *urb_extra = hcd.drv->alloc_urb(&hcd);
    urb_extra->pipe.endpoint = 1;
    urb_extra->pipe.type = USB_ENDPOINT_XFER_BULK;
    urb_extra->pipe.size = 8;
    urb_extra->pipe.dir_in1out0 = 1;
    urb_extra->buffer = buf;
    urb_extra->transfer_length = 8;

    g_vsf_test_catch_assert = true;
    int caught = setjmp(g_vsf_test_assert_jmp);
    if (caught == 0) {
        (void)hcd.drv->submit_urb(&hcd, urb_extra);
    }
    g_vsf_test_catch_assert = false;
    assert(caught != 0);
    assert(g_vsf_test_last_assert_line == 761);

    free(urb_extra);
    hcd_teardown(&hcd);
    printf("[BUG-CONFIRMED] B2: free_urb leaks ep_in_mask/ep_out_mask & IntrRx1E/IntrTx1E (vsf_musb_fdrc_hcd.c:155-172,724)\n");
}

static void probe_bug3_free_unsubmitted_non_ep0_frees_fifo_zero(void)
{
    vk_usbh_hcd_t hcd;
    vk_musb_fdrc_hcd_param_t param;
    hcd_init_to_connected(&hcd, &param, MOCK_EP_NUM, MUSB_DEVCTL_FSDEV);

    vk_usbh_hcd_urb_t *urb = hcd.drv->alloc_urb(&hcd);
    urb->pipe.endpoint = 1;
    urb->pipe.type = USB_ENDPOINT_XFER_BULK;
    urb->pipe.size = 8;
    urb->pipe.dir_in1out0 = 1;
    urb->transfer_flags = __URB_NEED_FREE;

    hcd.drv->free_urb(&hcd, urb);
    assert(g_fifo_free_zero_count == 1);

    hcd_teardown(&hcd);
    printf("[BUG-CONFIRMED] B3: free_urb on unsubmitted non-EP0 URB calls free_fifo(0) (vsf_musb_fdrc_hcd.c:159-163)\n");
}

static void probe_bug4_dynfifo_host_direction_inverted_and_size_zero(void)
{
    vk_usbh_hcd_t hcd;
    vk_musb_fdrc_hcd_param_t param;
    hcd_init_to_connected(&hcd, &param, MOCK_EP_NUM, MUSB_DEVCTL_FSDEV);

    vk_usbh_hcd_urb_t *urb_in = hcd.drv->alloc_urb(&hcd);
    uint8_t rx_buf[64];
    urb_in->pipe.endpoint = 1;
    urb_in->pipe.type = USB_ENDPOINT_XFER_BULK;
    urb_in->pipe.size = 64;
    urb_in->pipe.dir_in1out0 = 1;
    urb_in->buffer = rx_buf;
    urb_in->transfer_length = 64;

    memset(&g_hw.dyn_fifo, 0, sizeof(g_hw.dyn_fifo));
    assert(hcd.drv->submit_urb(&hcd, urb_in) == VSF_ERR_NONE);
    assert(g_hw.dyn_fifo.TxFIFO1 == 8);
    assert(g_hw.dyn_fifo.TxFIFO2 == 0);
    assert(g_hw.dyn_fifo.RxFIFO1 == 0);
    assert(g_hw.dyn_fifo.RxFIFO2 == 0);

    hcd.drv->free_device(&hcd, NULL);
    free(urb_in);
    hcd_teardown(&hcd);
    printf("[BUG-CONFIRMED] B4: DYNAMIC_FIFO Host IN writes TxFIFO1/2 instead of RxFIFO1/2 with size_msk=0 (__vsf_musb_fdrc_common.c:127-133, vsf_musb_fdrc_hcd.c:215,227)\n");
}

static void probe_bug5_rx_fifo_buffer_overflow(bool trigger_asan_overflow)
{
    vk_usbh_hcd_t hcd;
    vk_musb_fdrc_hcd_param_t param;
    hcd_init_to_connected(&hcd, &param, MOCK_EP_NUM, MUSB_DEVCTL_FSDEV);

    vk_usbh_hcd_urb_t *urb_in = hcd.drv->alloc_urb(&hcd);
    uint8_t *rx_buf = (uint8_t *)malloc(trigger_asan_overflow ? 4 : 16);
    memset(rx_buf, 0x11, trigger_asan_overflow ? 4 : 16);
    urb_in->pipe.endpoint = 1;
    urb_in->pipe.type = USB_ENDPOINT_XFER_BULK;
    urb_in->pipe.size = 8;
    urb_in->pipe.dir_in1out0 = 1;
    urb_in->buffer = rx_buf;
    urb_in->transfer_length = 4;

    assert(hcd.drv->submit_urb(&hcd, urb_in) == VSF_ERR_NONE);
    g_hw.fifo_reg.FIFO[1] = 0xEE;
    g_hw.ep_regs[1].EPN.RxCount1 = 8;
    g_hw.ep_regs[1].EPN.RxCount2 = 0;
    g_hw.ep_regs[1].EPN.RxCSR1 = MUSBH_RXCSR1_RXPKTRDY;
    fire_epn_rx_irq(1);

    assert(urb_in->actual_length == 8);
    assert(urb_in->actual_length > urb_in->transfer_length);
    assert(rx_buf[4] == 0xEE && rx_buf[7] == 0xEE);

    free(rx_buf);
    urb_in->transfer_flags = __URB_NEED_FREE;
    hcd.drv->free_urb(&hcd, urb_in);
    hcd_teardown(&hcd);
    printf("[BUG-CONFIRMED] B5: RX FIFO read overwrites beyond transfer_length (4 -> 8 bytes, vsf_musb_fdrc_hcd.c:249-251,303-305)\n");
}

static void test_reset_clear_timeout_exit_and_reconnect(void)
{
    vk_usbh_hcd_t hcd;
    vk_musb_fdrc_hcd_param_t param;
    mock_reset_all(MOCK_EP_NUM);
    memset(&hcd, 0, sizeof(hcd));
    param.op = &g_mock_hc_ip_op;
    param.priority = vsf_arch_prio_0;
    hcd.drv = &vk_musb_fdrc_hcd_drv;
    hcd.param = &param;

    assert(hcd.drv->init_evthandler(NULL, VSF_EVT_INIT, &hcd) == VSF_ERR_NOT_READY);
    g_hw.common.DevCtl |= MUSB_DEVCTL_HOSTMODE;
    assert(hcd.drv->init_evthandler(NULL, VSF_EVT_TIMER, &hcd) == VSF_ERR_NONE);

    g_hw.common.IntrUSB = MUSB_INTRUSB_CONN;
    mock_hc_ip_irq();
    g_hw.common.IntrUSB = 0;
    g_hw.common.IntrUSBE = 0;
    assert(mock_eda_drain(10) == 1);
    assert(mock_eda_fire_timer());

    int ticks = 0;
    while (g_mock_timer_armed && ticks < 20) {
        assert(g_mock_timer_ms == 100);
        assert(mock_eda_fire_timer());
        assert(g_new_dev_count == 0);
        assert(hcd.drv->is_dev_reset(&hcd, NULL));
        ticks++;
    }
    assert(!g_mock_timer_armed);
    assert(ticks == 11);
    assert(g_hw.common.IntrUSBE == MUSB_INTRUSBE_CONN);
    assert(g_hw.common.FAddr == 0);

    g_hw.common.IntrUSB = MUSB_INTRUSB_CONN;
    mock_hc_ip_irq();
    g_hw.common.IntrUSB = 0;
    assert(mock_eda_drain(10) == 1);
    assert(mock_eda_fire_timer());
    assert(mock_eda_fire_timer());
    g_hw.common.DevCtl |= MUSB_DEVCTL_FSDEV;
    assert(mock_eda_fire_timer());
    assert(g_new_dev_count == 1);
    assert(g_last_dev_speed == USB_SPEED_FULL);
    assert(!hcd.drv->is_dev_reset(&hcd, NULL));
    assert(g_hw.common.IntrUSBE == MUSB_INTRUSBE_DISCON);

    hcd_teardown(&hcd);
    printf("[PASS] test_reset_clear_timeout_exit_and_reconnect\n");
}

static void test_cancel_free_msg_reject_and_recovery(void)
{
    vk_usbh_hcd_t hcd;
    vk_musb_fdrc_hcd_param_t param;
    hcd_init_to_connected(&hcd, &param, MOCK_EP_NUM, MUSB_DEVCTL_FSDEV);

    vk_usbh_hcd_urb_t *urb = hcd.drv->alloc_urb(&hcd);
    uint8_t rx_buf[8];
    urb->pipe.endpoint = 1;
    urb->pipe.type = USB_ENDPOINT_XFER_BULK;
    urb->pipe.size = 8;
    urb->pipe.dir_in1out0 = 1;
    urb->buffer = rx_buf;
    urb->transfer_length = 8;

    assert(hcd.drv->submit_urb(&hcd, urb) == VSF_ERR_NONE);
    assert(g_fifo_alloc_count == 1);
    hcd.drv->free_urb(&hcd, urb);
    g_mock_post_msg_fail_count = 1;
    fire_epn_rx_irq(1);

    assert(g_mock_post_msg_rejected_total == 1);
    assert(mock_eda_pending_count() == 0);
    assert(g_fifo_free_count == 0);
    assert(g_urb_complete_count == 0);
    assert(g_mock_timer_armed);

    assert(mock_eda_fire_timer());
    assert(g_fifo_free_count == 1);
    assert(g_fifo_double_free_count == 0);
    assert(g_urb_complete_count == 1);
    assert(g_last_completed_status == URB_CANCELED);

    hcd.drv->free_device(&hcd, NULL);
    assert(g_fifo_free_count == 1);
    assert(g_fifo_double_free_count == 0);
    assert(g_urb_complete_count == 1);
    free(urb);
    hcd_teardown(&hcd);

    hcd_init_to_connected(&hcd, &param, MOCK_EP_NUM, MUSB_DEVCTL_FSDEV);
    urb = hcd.drv->alloc_urb(&hcd);
    urb->pipe.endpoint = 1;
    urb->pipe.type = USB_ENDPOINT_XFER_BULK;
    urb->pipe.size = 8;
    urb->pipe.dir_in1out0 = 1;
    urb->buffer = rx_buf;
    urb->transfer_length = 8;
    urb->transfer_flags = __URB_NEED_FREE;

    assert(hcd.drv->submit_urb(&hcd, urb) == VSF_ERR_NONE);
    hcd.drv->free_urb(&hcd, urb);
    g_mock_post_msg_fail_count = 1;
    fire_epn_rx_irq(1);
    assert(g_mock_post_msg_rejected_total == 1);
    assert(g_fifo_free_count == 0);
    assert(g_urb_free_buf_count == 0);
    assert(g_mock_timer_armed);

    hcd.drv->free_device(&hcd, NULL);
    assert(g_fifo_free_count == 1);
    assert(g_urb_free_buf_count == 1);
    assert(mock_eda_fire_timer());
    assert(g_fifo_free_count == 1);
    assert(g_fifo_double_free_count == 0);
    assert(g_urb_free_buf_count == 1);

    hcd_teardown(&hcd);
    printf("[PASS] test_cancel_free_msg_reject_and_recovery\n");
}

static void test_disconn_with_pending_free_msg_no_double_free(void)
{
    vk_usbh_hcd_t hcd;
    vk_musb_fdrc_hcd_param_t param;
    hcd_init_to_connected(&hcd, &param, MOCK_EP_NUM, MUSB_DEVCTL_FSDEV);

    vk_usbh_hcd_urb_t *urb = hcd.drv->alloc_urb(&hcd);
    uint8_t rx_buf[8];
    urb->pipe.endpoint = 1;
    urb->pipe.type = USB_ENDPOINT_XFER_BULK;
    urb->pipe.size = 8;
    urb->pipe.dir_in1out0 = 1;
    urb->buffer = rx_buf;
    urb->transfer_length = 8;

    assert(hcd.drv->submit_urb(&hcd, urb) == VSF_ERR_NONE);
    hcd.drv->free_urb(&hcd, urb);
    fire_epn_rx_irq(1);
    assert(mock_eda_pending_count() == 1);

    hcd.drv->free_device(&hcd, NULL);
    assert(g_fifo_free_count == 1);
    assert(g_urb_complete_count == 1);

    assert(mock_eda_drain(10) == 1);
    assert(g_fifo_double_free_count == 0);
    assert(g_urb_complete_count == 1);

    free(urb);
    hcd_teardown(&hcd);
    printf("[PASS] test_disconn_with_pending_free_msg_no_double_free\n");
}

static uint32_t xorshift32(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static void test_random_differential(int num_seeds, int steps_per_seed)
{
    int total_ep0_ops = 0;
    int total_epn_ops = 0;
    int total_err_ops = 0;
    int total_disconns = 0;

    for (int seed = 1; seed <= num_seeds; seed++) {
        uint32_t rng = (uint32_t)(seed * 2654435761u) ^ 0xA5A55A5Au;
        vk_usbh_hcd_t hcd;
        vk_musb_fdrc_hcd_param_t param;
        hcd_init_to_connected(&hcd, &param, MOCK_EP_NUM,
                              (rng & 1) ? MUSB_DEVCTL_FSDEV : MUSB_DEVCTL_LSDEV);

        bool ref_connected = true;
        uint8_t ref_faddr = 0;
        vk_usbh_hcd_urb_t *urb0 = hcd.drv->alloc_urb(&hcd);
        vk_usbh_hcd_urb_t *urb_in = hcd.drv->alloc_urb(&hcd);
        vk_usbh_hcd_urb_t *urb_out = hcd.drv->alloc_urb(&hcd);
        uint8_t buf0[16], buf_in[16], buf_out[16];
        memset(buf0, 0, sizeof(buf0));
        memset(buf_in, 0, sizeof(buf_in));
        memset(buf_out, 0, sizeof(buf_out));

        bool ep0_in_flight = false;
        int ep0_stage = 0;
        uint32_t ep0_total = 0, ep0_actual = 0;
        bool ep0_dir_in = false, ep0_is_setaddr = false;
        uint8_t ep0_target_addr = 0;

        bool epn_in_flight = false;
        uint32_t epn_in_total = 0, epn_in_actual = 0;
        bool epn_in_bound = false;

        bool epn_out_flight = false;
        uint32_t epn_out_total = 0, epn_out_actual = 0;
        bool epn_out_bound = false;

        for (int step = 0; step < steps_per_seed; step++) {
            uint32_t r = xorshift32(&rng);
            uint32_t op = r % 6;

            if (!ref_connected) {
                g_hw.common.IntrUSB = MUSB_INTRUSB_CONN;
                mock_hc_ip_irq();
                g_hw.common.IntrUSB = 0;
                mock_eda_drain(10);
                mock_eda_fire_timer();
                g_hw.common.DevCtl |= MUSB_DEVCTL_FSDEV;
                mock_eda_fire_timer();
                ref_connected = true;
                ref_faddr = 0;
                assert(g_hw.common.FAddr == 0);
                continue;
            }

            if (op == 0 && !ep0_in_flight) {
                ep0_dir_in = ((r >> 8) & 1) != 0;
                ep0_total = ep0_dir_in ? (((r >> 9) % 2) ? 12u : 0u) : (((r >> 9) % 2) ? 8u : 0u);
                ep0_is_setaddr = (!ep0_dir_in && ep0_total == 0 && ((r >> 10) & 1));
                ep0_target_addr = (uint8_t)(1 + ((r >> 12) % 10));
                ep0_actual = 0;
                ep0_stage = 1;

                memset(urb0, 0, sizeof(*urb0));
                urb0->pipe.endpoint = 0;
                urb0->pipe.type = USB_ENDPOINT_XFER_CONTROL;
                urb0->pipe.size = 8;
                urb0->pipe.dir_in1out0 = ep0_dir_in ? 1 : 0;
                urb0->buffer = buf0;
                urb0->transfer_length = ep0_total;
                if (ep0_is_setaddr) {
                    urb0->setup_packet.bRequestType = 0x00;
                    urb0->setup_packet.bRequest = 0x05;
                    urb0->setup_packet.wValue = ep0_target_addr;
                } else {
                    urb0->setup_packet.bRequestType = ep0_dir_in ? 0x80 : 0x00;
                    urb0->setup_packet.bRequest = 0x06;
                }
                assert(hcd.drv->submit_urb(&hcd, urb0) == VSF_ERR_NONE);
                ep0_in_flight = true;
            } else if (op == 1 && ep0_in_flight) {
                int prev_comp = g_urb_complete_count;
                if ((r >> 16) % 8 == 0) {
                    g_hw.ep_regs[0].EP0.CSR0 = MUSBH_CSR0_RXSTALL;
                    fire_ep0_irq();
                    assert(g_urb_complete_count == prev_comp + 1);
                    assert(g_last_completed_status == VSF_ERR_FAIL);
                    ep0_in_flight = false;
                    total_err_ops++;
                } else if (ep0_stage == 1) {
                    g_hw.ep_regs[0].EP0.CSR0 &= ~MUSBH_CSR0_TXPKTRDY;
                    fire_ep0_irq();
                    ep0_stage = (ep0_total == 0) ? 3 : 2;
                } else if (ep0_stage == 2) {
                    uint32_t rem = ep0_total - ep0_actual;
                    uint32_t chunk = (rem > 8) ? 8 : rem;
                    bool short_pkt = false;
                    if (ep0_dir_in) {
                        if (chunk == 8 && ((r >> 11) % 3) != 0) {
                            chunk = ((r >> 13) & 1) ? 3u : 0u;
                            short_pkt = true;
                        }
                        g_hw.ep_regs[0].EP0.Count0 = (uint8_t)chunk;
                        g_hw.ep_regs[0].EP0.CSR0 = MUSBH_CSR0_RXPKTRDY;
                    }
                    fire_ep0_irq();
                    ep0_actual += chunk;
                    assert(urb0->actual_length == ep0_actual);
                    if (short_pkt || ep0_actual >= ep0_total) {
                        ep0_stage = 3;
                    }
                } else {
                    if (!ep0_dir_in) {
                        g_hw.ep_regs[0].EP0.CSR0 |= MUSBH_CSR0_RXPKTRDY;
                    }
                    fire_ep0_irq();
                    assert(g_urb_complete_count == prev_comp + 1);
                    assert(g_last_completed_status == URB_OK);
                    assert(g_last_completed_actual == ep0_actual);
                    if (ep0_is_setaddr) {
                        ref_faddr = ep0_target_addr;
                    }
                    assert(g_hw.common.FAddr == ref_faddr);
                    ep0_in_flight = false;
                    total_ep0_ops++;
                }
            } else if (op == 2 && !epn_in_flight) {
                epn_in_total = ((r >> 8) % 2) ? 16u : 8u;
                epn_in_actual = 0;
                urb_in->pipe.endpoint = 1;
                urb_in->pipe.type = USB_ENDPOINT_XFER_BULK;
                urb_in->pipe.size = 8;
                urb_in->pipe.dir_in1out0 = 1;
                urb_in->buffer = buf_in;
                urb_in->transfer_length = epn_in_total;
                assert(hcd.drv->submit_urb(&hcd, urb_in) == VSF_ERR_NONE);
                epn_in_flight = true;
                epn_in_bound = true;
            } else if (op == 3 && epn_in_flight) {
                int prev_comp = g_urb_complete_count;
                if ((r >> 16) % 8 == 0) {
                    g_hw.ep_regs[1].EPN.RxCSR1 = MUSBH_RXCSR1_NAKTIMEOUT;
                    fire_epn_rx_irq(1);
                    assert(g_urb_complete_count == prev_comp + 1);
                    assert(g_last_completed_status == VSF_ERR_FAIL);
                    epn_in_flight = false;
                    total_err_ops++;
                } else {
                    uint32_t rem = epn_in_total - epn_in_actual;
                    uint32_t chunk = (rem > 8) ? 8 : rem;
                    bool short_pkt = (chunk == 8 && ((r >> 11) & 1));
                    if (short_pkt) {
                        chunk = 3;
                    }
                    g_hw.ep_regs[1].EPN.RxCount1 = (uint8_t)chunk;
                    g_hw.ep_regs[1].EPN.RxCount2 = 0;
                    g_hw.ep_regs[1].EPN.RxCSR1 = MUSBH_RXCSR1_RXPKTRDY;
                    fire_epn_rx_irq(1);
                    epn_in_actual += chunk;
                    assert(urb_in->actual_length == epn_in_actual);
                    if (short_pkt || epn_in_actual >= epn_in_total) {
                        assert(g_urb_complete_count == prev_comp + 1);
                        assert(g_last_completed_status == URB_OK);
                        assert(g_last_completed_actual == epn_in_actual);
                        epn_in_flight = false;
                        total_epn_ops++;
                    }
                }
            } else if (op == 4 && !epn_out_flight) {
                epn_out_total = ((r >> 8) % 2) ? 16u : 8u;
                epn_out_actual = 0;
                urb_out->pipe.endpoint = 2;
                urb_out->pipe.type = USB_ENDPOINT_XFER_BULK;
                urb_out->pipe.size = 8;
                urb_out->pipe.dir_in1out0 = 0;
                urb_out->buffer = buf_out;
                urb_out->transfer_length = epn_out_total;
                assert(hcd.drv->submit_urb(&hcd, urb_out) == VSF_ERR_NONE);
                epn_out_flight = true;
                epn_out_bound = true;
            } else if (op == 4 && epn_out_flight) {
                int prev_comp = g_urb_complete_count;
                uint32_t rem = epn_out_total - epn_out_actual;
                uint32_t chunk = (rem > 8) ? 8 : rem;
                fire_epn_tx_irq(1);
                epn_out_actual += chunk;
                assert(urb_out->actual_length == epn_out_actual);
                if (epn_out_actual >= epn_out_total) {
                    assert(g_urb_complete_count == prev_comp + 1);
                    assert(g_last_completed_status == URB_OK);
                    epn_out_flight = false;
                    total_epn_ops++;
                }
            } else if (op == 5 && (r >> 20) % 4 == 0) {
                g_hw.common.IntrUSB = MUSB_INTRUSB_DISCON;
                mock_hc_ip_irq();
                g_hw.common.IntrUSB = 0;
                mock_eda_drain(10);
                hcd.drv->free_device(&hcd, NULL);
                assert(g_hw.common.FAddr == 0);
                assert(g_hw.common.IntrRx1E == 0);
                assert(g_hw.common.IntrTx1E == 0x01);

                if (epn_in_bound && !epn_in_flight) {
                    urb_in->transfer_flags = __URB_NEED_FREE;
                    hcd.drv->free_urb(&hcd, urb_in);
                    urb_in = hcd.drv->alloc_urb(&hcd);
                } else {
                    free(urb_in);
                    urb_in = hcd.drv->alloc_urb(&hcd);
                }
                if (epn_out_bound && !epn_out_flight) {
                    urb_out->transfer_flags = __URB_NEED_FREE;
                    hcd.drv->free_urb(&hcd, urb_out);
                    urb_out = hcd.drv->alloc_urb(&hcd);
                } else {
                    free(urb_out);
                    urb_out = hcd.drv->alloc_urb(&hcd);
                }
                free(urb0);
                urb0 = hcd.drv->alloc_urb(&hcd);

                ep0_in_flight = false;
                epn_in_flight = false;
                epn_out_flight = false;
                epn_in_bound = false;
                epn_out_bound = false;
                ref_connected = false;
                ref_faddr = 0;
                total_disconns++;
            }
        }

        hcd.drv->free_device(&hcd, NULL);
        if (epn_in_bound && !epn_in_flight) {
            urb_in->transfer_flags = __URB_NEED_FREE;
            hcd.drv->free_urb(&hcd, urb_in);
        } else {
            free(urb_in);
        }
        if (epn_out_bound && !epn_out_flight) {
            urb_out->transfer_flags = __URB_NEED_FREE;
            hcd.drv->free_urb(&hcd, urb_out);
        } else {
            free(urb_out);
        }
        free(urb0);
        hcd_teardown(&hcd);
    }

    printf("[PASS] test_random_differential (%d seeds x %d steps: ep0=%d, epn=%d, errs=%d, disconns=%d)\n",
           num_seeds, steps_per_seed, total_ep0_ops, total_epn_ops, total_err_ops, total_disconns);
}

int main(int argc, char **argv)
{
    if (argc > 1) {
        if (strcmp(argv[1], "--trigger-uaf") == 0) {
            probe_bug1_cancel_inflight_uaf(true);
            return 0;
        }
        if (strcmp(argv[1], "--trigger-overflow") == 0) {
            probe_bug5_rx_fifo_buffer_overflow(true);
            return 0;
        }
    }

    test_init_connect_reset_disconnect();
    test_ep0_control_in_3stage();
    test_ep0_control_in_short_prefix_and_zlp();
    test_ep0_set_address_and_out_data();
    test_epn_bulk_in_out_and_short_pkt();
    test_error_handling_stall_nak_buserr();
    test_disconnect_cleanup_in_flight();
    test_reset_clear_timeout_exit_and_reconnect();
    test_cancel_free_msg_reject_and_recovery();
    test_disconn_with_pending_free_msg_no_double_free();

    probe_bug1_cancel_inflight_uaf(false);
    probe_bug2_ep_mask_leak_on_free_urb();
    probe_bug3_free_unsubmitted_non_ep0_frees_fifo_zero();
    probe_bug4_dynfifo_host_direction_inverted_and_size_zero();
    probe_bug5_rx_fifo_buffer_overflow(false);

    test_random_differential(500, 40);

    printf("ALL MUSB HCD DIFF TESTS COMPLETED\n");
    return 0;
}
