#define __VSF_MUSB_FDRC_DCD_CLASS_IMPLEMENT
#include "component/usb/driver/otg/musb/fdrc/vsf_musb_fdrc_dcd.h"
#include "component/usb/driver/otg/musb/fdrc/__vsf_musb_fdrc_common.h"

#include <setjmp.h>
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
static const char *g_last_assert_file = NULL;
static int g_last_assert_line = 0;
static const char *g_last_assert_expr = NULL;

void musb_test_assert_fail(const char *file, int line, const char *expr)
{
    g_last_assert_file = file;
    g_last_assert_line = line;
    g_last_assert_expr = expr;
    if (g_expect_assert) {
        g_expect_assert = false;
        longjmp(g_assert_jmp, 1);
    }
    fprintf(stderr, "UNEXPECTED VSF_ASSERT at %s:%d: %s\n", file, line, expr);
    exit(2);
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    return level;
}

int_fast8_t vsf_ffz32(uint_fast32_t m)
{
    uint32_t inv = ~(uint32_t)m;
    return inv ? (int_fast8_t)__builtin_ctz(inv) : -1;
}

int_fast8_t vsf_msb32(uint_fast32_t m)
{
    uint32_t v = (uint32_t)m;
    return v ? (int_fast8_t)(31 - __builtin_clz(v)) : -1;
}

#define MAX_EVTS 64

typedef struct evt_rec_t {
    usb_evt_t evt;
    uint8_t value;
} evt_rec_t;

typedef struct mock_hw_t {
    vk_musb_fdrc_common_reg_t common;
    vk_musb_fdrc_ep_reg_t ep_regs[8];
    vk_musb_fdrc_epn_dynfifo_reg_t dynfifo;
    vk_musb_fdrc_fifo_reg_t hw_fifo;
    bool is_dma;
    bool ip_inited;
    bool connected;
    int init_count;
    int fini_count;
    evt_rec_t evts[MAX_EVTS];
    int evt_count;
    void (*on_evt_hook)(vk_musb_fdrc_dcd_t *usbd, usb_evt_t evt, uint_fast8_t value);
} mock_hw_t;

static mock_hw_t g_hw;
static vk_musb_fdrc_dcd_t *g_active_usbd = NULL;

static void mock_evt_clear(void)
{
    g_hw.evt_count = 0;
}

static void mock_evthandler(void *param, usb_evt_t evt, uint_fast8_t value)
{
    vk_musb_fdrc_dcd_t *usbd = (vk_musb_fdrc_dcd_t *)param;
    if (g_hw.evt_count < MAX_EVTS) {
        g_hw.evts[g_hw.evt_count].evt = evt;
        g_hw.evts[g_hw.evt_count].value = (uint8_t)value;
        g_hw.evt_count++;
    }
    if (g_hw.on_evt_hook != NULL) {
        g_hw.on_evt_hook(usbd, evt, value);
    }
}

#if !defined(MUSB_TEST_INDEX)
static void *mock_get_ep_reg(void *param, uint8_t ep)
{
    mock_hw_t *hw = (mock_hw_t *)param;
    CHECK(ep < 8);
    return &hw->ep_regs[ep];
}
#endif

static vsf_err_t mock_ip_init(usb_dc_ip_cfg_t *cfg)
{
    (void)cfg;
    g_hw.ip_inited = true;
    g_hw.init_count++;
    return VSF_ERR_NONE;
}

static void mock_ip_fini(void)
{
    g_hw.ip_inited = false;
    g_hw.fini_count++;
}

static void mock_ip_get_info(usb_dc_ip_info_t *info)
{
    vk_musb_fdrc_dc_ip_info_t *minfo = (vk_musb_fdrc_dc_ip_info_t *)info;
    memset(minfo, 0, sizeof(*minfo));
    minfo->ep_num = 16;
    minfo->is_dma = g_hw.is_dma;
    minfo->Common = &g_hw.common;
    minfo->EP = &g_hw.ep_regs[0];
    minfo->FIFO = &g_hw.hw_fifo;
    minfo->DynFIFO = &g_hw.dynfifo;
#if !defined(MUSB_TEST_INDEX)
    minfo->param = &g_hw;
    minfo->get_ep_reg = mock_get_ep_reg;
#endif
}

static void mock_ip_connect(void)
{
    g_hw.connected = true;
}

static void mock_ip_disconnect(void)
{
    g_hw.connected = false;
}

static void mock_ip_irq(void)
{
    if (g_active_usbd != NULL) {
        vk_musb_fdrc_usbd_irq(g_active_usbd);
    }
}

static const i_usb_dc_ip_t g_mock_ip_op = {
    .Init       = mock_ip_init,
    .Fini       = mock_ip_fini,
    .GetInfo    = mock_ip_get_info,
    .Connect    = mock_ip_connect,
    .Disconnect = mock_ip_disconnect,
    .Irq        = mock_ip_irq,
};

static const vk_musb_fdrc_dcd_param_t g_mock_param = {
    .op = &g_mock_ip_op,
};

static void setup_usbd(vk_musb_fdrc_dcd_t *usbd, bool is_dma)
{
    memset(&g_hw, 0, sizeof(g_hw));
    g_hw.is_dma = is_dma;
    memset(usbd, 0, sizeof(*usbd));
    *(const vk_musb_fdrc_dcd_param_t **)&usbd->param = &g_mock_param;
    g_active_usbd = usbd;

    usb_dc_cfg_t cfg = {
        .speed      = USB_DC_SPEED_FULL,
        .priority   = vsf_arch_prio_0,
        .evthandler = mock_evthandler,
        .param      = usbd,
    };
    CHECK(vk_musb_fdrc_usbd_init(usbd, &cfg) == VSF_ERR_NONE);
}

#if defined(MUSB_TEST_INDEX)

static void test_index_and_dynfifo_mode(void)
{
    vk_musb_fdrc_dcd_t usbd;
    setup_usbd(&usbd, false);

    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x00, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
    CHECK(usbd.ep_buf_ptr == 0);
    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x80, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
    CHECK(usbd.ep_buf_ptr == 8);

    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x81, USB_EP_TYPE_BULK, 64) == VSF_ERR_NONE);
    CHECK(usbd.ep_buf_ptr == 16);
    CHECK(g_hw.dynfifo.TxFIFO1 == 8);
    CHECK(g_hw.dynfifo.TxFIFO2 == (3 << 5));
    CHECK(g_hw.common.Index == 0);

    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x01, USB_EP_TYPE_BULK, 32) == VSF_ERR_NONE);
    CHECK(usbd.ep_buf_ptr == 20);
    CHECK(g_hw.dynfifo.RxFIFO1 == 16);
    CHECK(g_hw.dynfifo.RxFIFO2 == (2 << 5));
    CHECK(g_hw.common.Index == 0);

    g_hw.common.Index = 3;
    g_hw.ep_regs[0].EP0.CSR0 = MUSBD_CSR0_RXPKTRDY;
    g_hw.ep_regs[0].EP0.Count0 = 8;
    g_hw.hw_fifo.FIFO[0] = 0x00;
    uint8_t setup_buf[8];
    vk_musb_fdrc_usbd_get_setup(&usbd, setup_buf);
    CHECK(g_hw.common.Index == 3);
    printf("CONFIRMED D4 (INDEX): get_setup left Index=%u, wrote CSR0 without set_ep(0)\n",
        (unsigned)g_hw.common.Index);

    uint16_t ptr_before = usbd.ep_buf_ptr;
    g_hw.common.Index = 0;
    g_expect_assert = true;
    int caught = setjmp(g_assert_jmp);
    if (!caught) {
        vk_musb_fdrc_usbd_ep_add(&usbd, 0x82, USB_EP_TYPE_CONTROL, 64);
    }
    CHECK(caught == 1);
    CHECK(usbd.ep_buf_ptr == ptr_before + 8);
    CHECK(g_hw.common.Index == 2);
    printf("CONFIRMED D5 (INDEX): ep_add(0x82, CONTROL) leaked ep_buf_ptr %u->%u and left Index=%u\n",
        (unsigned)ptr_before, (unsigned)usbd.ep_buf_ptr, (unsigned)g_hw.common.Index);

    printf("INDEX+DYNFIFO suite: PASS\n");
}

#else

static void inject_ep0_setup(vk_musb_fdrc_dcd_t *usbd, uint8_t fifo_byte)
{
    g_hw.hw_fifo.FIFO[0] = fifo_byte;
    g_hw.ep_regs[0].EP0.Count0 = 8;
    g_hw.ep_regs[0].EP0.CSR0 |= MUSBD_CSR0_RXPKTRDY;
    g_hw.common.IntrTx1 |= 1;
    vk_musb_fdrc_usbd_irq(usbd);
    g_hw.common.IntrTx1 &= ~1;
}

static void trigger_ep0_irq(vk_musb_fdrc_dcd_t *usbd)
{
    g_hw.common.IntrTx1 |= 1;
    vk_musb_fdrc_usbd_irq(usbd);
    g_hw.common.IntrTx1 &= ~1;
}

static void test_init_addr_frame_and_ep_add(void)
{
    vk_musb_fdrc_dcd_t usbd;
    setup_usbd(&usbd, false);

    CHECK(g_hw.ip_inited);
    CHECK(usbd.ep_buf_ptr == 0);
    CHECK(usbd.ep0_state == MUSB_FDRC_USBD_EP0_WAIT_SETUP);
    CHECK(usbd.is_status_notified == true);
    CHECK(usbd.is_to_notify_status_in_next_isr == false);
    CHECK(g_hw.common.IntrUSBE == MUSB_INTRUSBE_RESET);

    vk_musb_fdrc_usbd_connect(&usbd);
    CHECK(g_hw.connected);
    vk_musb_fdrc_usbd_disconnect(&usbd);
    CHECK(!g_hw.connected);

    vk_musb_fdrc_usbd_set_address(&usbd, 0x2A);
    CHECK(vk_musb_fdrc_usbd_get_address(&usbd) == 0x2A);

    g_hw.common.Frame1 = 0x55;
    g_hw.common.Frame2 = 0x05;
    CHECK(vk_musb_fdrc_usbd_get_frame_number(&usbd) == 0x555);
    CHECK(vk_musb_fdrc_usbd_get_mframe_number(&usbd) == 0);

    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x00, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
    CHECK(usbd.ep_buf_ptr == 0);
    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x80, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
    CHECK(usbd.ep_buf_ptr == 8);
    CHECK(vk_musb_fdrc_usbd_ep_get_size(&usbd, 0x00) == 64);
    CHECK(vk_musb_fdrc_usbd_ep_get_size(&usbd, 0x80) == 64);
    CHECK((g_hw.common.IntrTx1E & 1) != 0);

    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x81, USB_EP_TYPE_BULK, 64) == VSF_ERR_NONE);
    CHECK(usbd.ep_buf_ptr == 16);
    CHECK(vk_musb_fdrc_usbd_ep_get_size(&usbd, 0x81) == 64);
    CHECK((g_hw.ep_regs[1].EPN.TxCSR2 & MUSB_TXCSR2_MODE) != 0);
    CHECK((g_hw.ep_regs[1].EPN.TxCSR2 & (MUSBD_TXCSR2_ISO | MUSB_TXCSR2_FRCDATATOG)) == 0);
    CHECK((g_hw.common.IntrTx1E & (1 << 1)) != 0);

    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x01, USB_EP_TYPE_BULK, 64) == VSF_ERR_NONE);
    CHECK(usbd.ep_buf_ptr == 24);
    CHECK(vk_musb_fdrc_usbd_ep_get_size(&usbd, 0x01) == 64);
    CHECK((g_hw.ep_regs[1].EPN.RxCSR2 & MUSBD_RXCSR2_ISO) == 0);
    CHECK((g_hw.common.IntrRx1E & (1 << 1)) != 0);

    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x82, USB_EP_TYPE_INTERRUPT, 32) == VSF_ERR_NONE);
    CHECK((g_hw.ep_regs[2].EPN.TxCSR2 & MUSB_TXCSR2_FRCDATATOG) != 0);
    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x83, USB_EP_TYPE_ISO, 128) == VSF_ERR_NONE);
    CHECK((g_hw.ep_regs[3].EPN.TxCSR2 & MUSBD_TXCSR2_ISO) != 0);
    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x03, USB_EP_TYPE_ISO, 128) == VSF_ERR_NONE);
    CHECK((g_hw.ep_regs[3].EPN.RxCSR2 & MUSBD_RXCSR2_ISO) != 0);

    vk_musb_fdrc_usbd_fini(&usbd);
    CHECK(!g_hw.ip_inited);
    CHECK(g_hw.common.IntrUSBE == 0);
}

static void test_ep0_control_in_and_out(void)
{
    vk_musb_fdrc_dcd_t usbd;
    setup_usbd(&usbd, false);
    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x00, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x80, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);

    mock_evt_clear();
    inject_ep0_setup(&usbd, 0x80);
    CHECK(g_hw.evt_count == 1 && g_hw.evts[0].evt == USB_ON_SETUP);

    uint8_t setup[8];
    vk_musb_fdrc_usbd_get_setup(&usbd, setup);
    CHECK(usbd.is_control_in == true);
    usbd.control_size = 100;
    g_hw.ep_regs[0].EP0.CSR0 &= ~(MUSBD_CSR0_RXPKTRDY | MUSBD_CSR0_SERVICEDRXPKGRDY);

    uint8_t tx_buf[64];
    memset(tx_buf, 0xA5, sizeof(tx_buf));
    CHECK(vk_musb_fdrc_usbd_ep_transaction_write_buffer(&usbd, 0x80, tx_buf, 64) == VSF_ERR_NONE);
    CHECK(vk_musb_fdrc_usbd_ep_transaction_set_data_size(&usbd, 0x80, 64) == VSF_ERR_NONE);
    CHECK(usbd.ep0_state == MUSB_FDRC_USBD_EP0_DATA_IN);
    CHECK(usbd.is_last_control_in == false);
    CHECK((g_hw.ep_regs[0].EP0.CSR0 & MUSBD_CSR0_TXPKTRDY) != 0);
    CHECK((g_hw.ep_regs[0].EP0.CSR0 & MUSBD_CSR0_DATAEND) == 0);

    mock_evt_clear();
    g_hw.ep_regs[0].EP0.CSR0 &= ~MUSBD_CSR0_TXPKTRDY;
    trigger_ep0_irq(&usbd);
    CHECK(g_hw.evt_count == 1 && g_hw.evts[0].evt == USB_ON_IN && g_hw.evts[0].value == 0);

    CHECK(vk_musb_fdrc_usbd_ep_transaction_write_buffer(&usbd, 0x80, tx_buf, 36) == VSF_ERR_NONE);
    CHECK(vk_musb_fdrc_usbd_ep_transaction_set_data_size(&usbd, 0x80, 36) == VSF_ERR_NONE);
    CHECK(usbd.is_last_control_in == true);
    CHECK((g_hw.ep_regs[0].EP0.CSR0 & (MUSBD_CSR0_TXPKTRDY | MUSBD_CSR0_DATAEND)) == (MUSBD_CSR0_TXPKTRDY | MUSBD_CSR0_DATAEND));

    mock_evt_clear();
    g_hw.ep_regs[0].EP0.CSR0 &= ~(MUSBD_CSR0_TXPKTRDY | MUSBD_CSR0_DATAEND);
    trigger_ep0_irq(&usbd);
    CHECK(g_hw.evt_count == 1 && g_hw.evts[0].evt == USB_ON_IN);
    CHECK(usbd.is_to_notify_status_in_next_isr == true);

    mock_evt_clear();
    trigger_ep0_irq(&usbd);
    CHECK(g_hw.evt_count == 1 && g_hw.evts[0].evt == USB_ON_STATUS);
    CHECK(usbd.ep0_state == MUSB_FDRC_USBD_EP0_WAIT_SETUP);
    CHECK(usbd.is_status_notified == true);

    mock_evt_clear();
    inject_ep0_setup(&usbd, 0x01);
    CHECK(g_hw.evt_count == 1 && g_hw.evts[0].evt == USB_ON_SETUP);
    vk_musb_fdrc_usbd_get_setup(&usbd, setup);
    CHECK(usbd.is_control_in == false);
    usbd.control_size = 80;
    g_hw.ep_regs[0].EP0.CSR0 &= ~(MUSBD_CSR0_RXPKTRDY | MUSBD_CSR0_SERVICEDRXPKGRDY);

    mock_evt_clear();
    CHECK(vk_musb_fdrc_usbd_ep_transaction_enable_out(&usbd, 0x00) == VSF_ERR_NONE);
    CHECK((usbd.out_mask & 1) != 0);
    g_hw.hw_fifo.FIFO[0] = 0x5A;
    g_hw.ep_regs[0].EP0.Count0 = 64;
    g_hw.ep_regs[0].EP0.CSR0 |= MUSBD_CSR0_RXPKTRDY;
    trigger_ep0_irq(&usbd);
    CHECK(g_hw.evt_count == 1 && g_hw.evts[0].evt == USB_ON_OUT && g_hw.evts[0].value == 0);

    uint8_t rx_buf[64];
    CHECK(vk_musb_fdrc_usbd_ep_get_data_size(&usbd, 0x00) == 64);
    CHECK(vk_musb_fdrc_usbd_ep_transaction_read_buffer(&usbd, 0x00, rx_buf, 64) == VSF_ERR_NONE);
    CHECK(rx_buf[0] == 0x5A && rx_buf[63] == 0x5A);
    g_hw.ep_regs[0].EP0.CSR0 &= ~(MUSBD_CSR0_RXPKTRDY | MUSBD_CSR0_SERVICEDRXPKGRDY);

    mock_evt_clear();
    g_hw.hw_fifo.FIFO[0] = 0x3C;
    g_hw.ep_regs[0].EP0.Count0 = 16;
    g_hw.ep_regs[0].EP0.CSR0 |= MUSBD_CSR0_RXPKTRDY;
    trigger_ep0_irq(&usbd);
    CHECK(g_hw.evt_count == 0 && (usbd.out_mask & 1) != 0);
    CHECK(vk_musb_fdrc_usbd_ep_transaction_enable_out(&usbd, 0x00) == VSF_ERR_NONE);
    CHECK(g_hw.evt_count == 1 && g_hw.evts[0].evt == USB_ON_OUT);

    CHECK(vk_musb_fdrc_usbd_ep_transaction_read_buffer(&usbd, 0x00, rx_buf, 16) == VSF_ERR_NONE);
    CHECK(rx_buf[0] == 0x3C && rx_buf[15] == 0x3C);
    CHECK(usbd.ep0_state == MUSB_FDRC_USBD_EP0_STATUS);
    CHECK(usbd.is_to_notify_status_in_next_isr == true);
    CHECK((g_hw.ep_regs[0].EP0.CSR0 & MUSBD_CSR0_DATAEND) != 0);
    g_hw.ep_regs[0].EP0.CSR0 &= ~(MUSBD_CSR0_RXPKTRDY | MUSBD_CSR0_SERVICEDRXPKGRDY | MUSBD_CSR0_DATAEND);

    mock_evt_clear();
    trigger_ep0_irq(&usbd);
    CHECK(g_hw.evt_count == 1 && g_hw.evts[0].evt == USB_ON_STATUS);
    CHECK(usbd.ep0_state == MUSB_FDRC_USBD_EP0_WAIT_SETUP);
}

static void test_ep0_same_isr_notify_order(void)
{
    vk_musb_fdrc_dcd_t usbd;
    uint8_t setup[8];
    uint8_t tx_buf[64];
    uint8_t rx_buf[64];

    setup_usbd(&usbd, false);
    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x00, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x80, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);

    mock_evt_clear();
    inject_ep0_setup(&usbd, 0x80);
    CHECK(g_hw.evt_count == 1 && g_hw.evts[0].evt == USB_ON_SETUP);
    vk_musb_fdrc_usbd_get_setup(&usbd, setup);
    CHECK(usbd.is_control_in == true);
    usbd.control_size = 100;
    g_hw.ep_regs[0].EP0.CSR0 &= ~(MUSBD_CSR0_RXPKTRDY | MUSBD_CSR0_SERVICEDRXPKGRDY);

    memset(tx_buf, 0xA5, sizeof(tx_buf));
    CHECK(vk_musb_fdrc_usbd_ep_transaction_write_buffer(&usbd, 0x80, tx_buf, 64) == VSF_ERR_NONE);
    CHECK(vk_musb_fdrc_usbd_ep_transaction_set_data_size(&usbd, 0x80, 64) == VSF_ERR_NONE);
    mock_evt_clear();
    g_hw.ep_regs[0].EP0.CSR0 &= ~MUSBD_CSR0_TXPKTRDY;
    trigger_ep0_irq(&usbd);
    CHECK(g_hw.evt_count == 1 && g_hw.evts[0].evt == USB_ON_IN && g_hw.evts[0].value == 0);

    CHECK(vk_musb_fdrc_usbd_ep_transaction_write_buffer(&usbd, 0x80, tx_buf, 36) == VSF_ERR_NONE);
    CHECK(vk_musb_fdrc_usbd_ep_transaction_set_data_size(&usbd, 0x80, 36) == VSF_ERR_NONE);
    CHECK(usbd.is_last_control_in == true);

    mock_evt_clear();
    g_hw.ep_regs[0].EP0.CSR0 &= ~(MUSBD_CSR0_TXPKTRDY | MUSBD_CSR0_DATAEND);
    g_hw.hw_fifo.FIFO[0] = 0x01;
    g_hw.ep_regs[0].EP0.Count0 = 8;
    g_hw.ep_regs[0].EP0.CSR0 |= MUSBD_CSR0_RXPKTRDY;
    trigger_ep0_irq(&usbd);
    CHECK(g_hw.evt_count == 3);
    CHECK(g_hw.evts[0].evt == USB_ON_IN && g_hw.evts[0].value == 0);
    CHECK(g_hw.evts[1].evt == USB_ON_STATUS && g_hw.evts[1].value == 0);
    CHECK(g_hw.evts[2].evt == USB_ON_SETUP && g_hw.evts[2].value == 0);
    CHECK(usbd.ep0_state == MUSB_FDRC_USBD_EP0_WAIT_SETUP);
    CHECK(usbd.is_status_notified == false);
    CHECK(usbd.is_to_notify_status_in_next_isr == false);

    vk_musb_fdrc_usbd_get_setup(&usbd, setup);
    CHECK(setup[0] == 0x01);
    CHECK(usbd.is_control_in == false);
    usbd.control_size = 16;
    g_hw.ep_regs[0].EP0.CSR0 &= ~(MUSBD_CSR0_RXPKTRDY | MUSBD_CSR0_SERVICEDRXPKGRDY);

    mock_evt_clear();
    CHECK(vk_musb_fdrc_usbd_ep_transaction_enable_out(&usbd, 0x00) == VSF_ERR_NONE);
    g_hw.hw_fifo.FIFO[0] = 0x5A;
    g_hw.ep_regs[0].EP0.Count0 = 16;
    g_hw.ep_regs[0].EP0.CSR0 |= MUSBD_CSR0_RXPKTRDY;
    trigger_ep0_irq(&usbd);
    CHECK(g_hw.evt_count == 1 && g_hw.evts[0].evt == USB_ON_OUT && g_hw.evts[0].value == 0);
    CHECK(vk_musb_fdrc_usbd_ep_transaction_read_buffer(&usbd, 0x00, rx_buf, 16) == VSF_ERR_NONE);
    CHECK(usbd.ep0_state == MUSB_FDRC_USBD_EP0_STATUS);
    CHECK(usbd.is_to_notify_status_in_next_isr == true);
    g_hw.ep_regs[0].EP0.CSR0 &= ~(MUSBD_CSR0_RXPKTRDY | MUSBD_CSR0_SERVICEDRXPKGRDY | MUSBD_CSR0_DATAEND);

    mock_evt_clear();
    g_hw.hw_fifo.FIFO[0] = 0x80;
    g_hw.ep_regs[0].EP0.Count0 = 8;
    g_hw.ep_regs[0].EP0.CSR0 |= MUSBD_CSR0_RXPKTRDY;
    trigger_ep0_irq(&usbd);
    CHECK(g_hw.evt_count == 2);
    CHECK(g_hw.evts[0].evt == USB_ON_STATUS && g_hw.evts[0].value == 0);
    CHECK(g_hw.evts[1].evt == USB_ON_SETUP && g_hw.evts[1].value == 0);
    CHECK(usbd.ep0_state == MUSB_FDRC_USBD_EP0_WAIT_SETUP);
    CHECK(usbd.is_status_notified == false);
    CHECK(usbd.is_to_notify_status_in_next_isr == false);

    vk_musb_fdrc_usbd_get_setup(&usbd, setup);
    CHECK(usbd.is_control_in == true);
    usbd.control_size = 32;
    g_hw.ep_regs[0].EP0.CSR0 &= ~(MUSBD_CSR0_RXPKTRDY | MUSBD_CSR0_SERVICEDRXPKGRDY);
    CHECK(vk_musb_fdrc_usbd_ep_transaction_write_buffer(&usbd, 0x80, tx_buf, 32) == VSF_ERR_NONE);
    CHECK(vk_musb_fdrc_usbd_ep_transaction_set_data_size(&usbd, 0x80, 32) == VSF_ERR_NONE);
    mock_evt_clear();
    g_hw.ep_regs[0].EP0.CSR0 &= ~(MUSBD_CSR0_TXPKTRDY | MUSBD_CSR0_DATAEND);
    trigger_ep0_irq(&usbd);
    CHECK(g_hw.evt_count == 1 && g_hw.evts[0].evt == USB_ON_IN && g_hw.evts[0].value == 0);
    CHECK(usbd.is_to_notify_status_in_next_isr == true);

    mock_evt_clear();
    g_hw.hw_fifo.FIFO[0] = 0x80;
    g_hw.ep_regs[0].EP0.Count0 = 8;
    g_hw.ep_regs[0].EP0.CSR0 |= MUSBD_CSR0_RXPKTRDY;
    trigger_ep0_irq(&usbd);
    CHECK(g_hw.evt_count == 2);
    CHECK(g_hw.evts[0].evt == USB_ON_STATUS && g_hw.evts[0].value == 0);
    CHECK(g_hw.evts[1].evt == USB_ON_SETUP && g_hw.evts[1].value == 0);
    CHECK(usbd.ep0_state == MUSB_FDRC_USBD_EP0_WAIT_SETUP);
    CHECK(usbd.is_status_notified == false);
    CHECK(usbd.is_to_notify_status_in_next_isr == false);

    printf("EP0 same-ISR notify order: PASS\n");
}

static void test_epn_and_reset(void)
{
    vk_musb_fdrc_dcd_t usbd;
    setup_usbd(&usbd, false);
    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x00, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x80, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x81, USB_EP_TYPE_BULK, 64) == VSF_ERR_NONE);
    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x01, USB_EP_TYPE_BULK, 64) == VSF_ERR_NONE);

    uint8_t buf[32];
    memset(buf, 0x77, sizeof(buf));
    CHECK(vk_musb_fdrc_usbd_ep_transaction_write_buffer(&usbd, 0x81, buf, 32) == VSF_ERR_NONE);
    CHECK((uint8_t)g_hw.hw_fifo.FIFO[1] == 0x77);
    CHECK(vk_musb_fdrc_usbd_ep_transaction_set_data_size(&usbd, 0x81, 32) == VSF_ERR_NONE);
    CHECK((g_hw.ep_regs[1].EPN.TxCSR1 & MUSBD_TXCSR1_TXPKTRDY) != 0);
    CHECK((usbd.in_mask & (1 << 1)) != 0);

    mock_evt_clear();
    g_hw.ep_regs[1].EPN.TxCSR1 &= ~MUSBD_TXCSR1_TXPKTRDY;
    g_hw.common.IntrTx1 |= (1 << 1);
    vk_musb_fdrc_usbd_irq(&usbd);
    g_hw.common.IntrTx1 &= ~(1 << 1);
    CHECK(g_hw.evt_count == 1 && g_hw.evts[0].evt == USB_ON_IN && g_hw.evts[0].value == 1);
    CHECK((usbd.in_mask & (1 << 1)) == 0);

    mock_evt_clear();
    CHECK(vk_musb_fdrc_usbd_ep_transaction_enable_out(&usbd, 0x01) == VSF_ERR_NONE);
    g_hw.hw_fifo.FIFO[1] = 0x99;
    g_hw.ep_regs[1].EPN.RxCount1 = 20;
    g_hw.ep_regs[1].EPN.RxCount2 = 0;
    g_hw.ep_regs[1].EPN.RxCSR1 |= MUSBD_RXCSR1_RXPKTRDY;
    g_hw.common.IntrRx1 |= (1 << 1);
    vk_musb_fdrc_usbd_irq(&usbd);
    g_hw.common.IntrRx1 &= ~(1 << 1);
    CHECK(g_hw.evt_count == 1 && g_hw.evts[0].evt == USB_ON_OUT && g_hw.evts[0].value == 1);

    uint8_t rbuf[32] = {0};
    CHECK(vk_musb_fdrc_usbd_ep_get_data_size(&usbd, 0x01) == 20);
    CHECK(vk_musb_fdrc_usbd_ep_transaction_read_buffer(&usbd, 0x01, rbuf, 20) == VSF_ERR_NONE);
    CHECK(rbuf[0] == 0x99 && rbuf[19] == 0x99);
    CHECK((g_hw.ep_regs[1].EPN.RxCSR1 & MUSBD_RXCSR1_RXPKTRDY) == 0);

    mock_evt_clear();
    g_hw.common.IntrUSB = MUSB_INTRUSB_RESET;
    vk_musb_fdrc_usbd_irq(&usbd);
    g_hw.common.IntrUSB = 0;
    CHECK(g_hw.evt_count == 1 && g_hw.evts[0].evt == USB_ON_RESET);
    CHECK(usbd.is_resetting == true);

    usb_dc_cfg_t cfg = {
        .speed      = USB_DC_SPEED_FULL,
        .priority   = vsf_arch_prio_0,
        .evthandler = mock_evthandler,
        .param      = &usbd,
    };
    vk_musb_fdrc_usbd_reset(&usbd, &cfg);
    CHECK(usbd.ep_buf_ptr == 0);
    CHECK(usbd.out_mask == 0 && usbd.in_mask == 0);
    CHECK(usbd.is_resetting == false);
    CHECK(usbd.ep0_state == MUSB_FDRC_USBD_EP0_WAIT_SETUP);
}

static uint32_t rng_state = 0xC0FFEE42u;
static uint32_t rng_next(void)
{
    uint32_t x = rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rng_state = x;
    return x;
}

typedef struct ref_model_t {
    uint16_t ep_buf_ptr;
    uint8_t addr;
    bool ep0_added;
    bool ep_in_added[4];
    bool ep_out_added[4];
    uint16_t ep_in_size[4];
    uint16_t ep_out_size[4];
    bool ep_in_busy[4];
    bool ep_out_rdy[4];
    bool ep_out_mask[4];
    bool ep_out_notified[4];
    bool ep_in_stalled[4];
    bool ep_out_stalled[4];
    int ep0_phase;
    uint16_t ep0_rem;
    bool ep0_is_in;
    bool ep0_tx_rdy;
    bool ep0_rx_rdy;
    bool ep0_out_mask;
    bool ep0_out_notified;
    bool ep0_status_next;
} ref_model_t;

static void ref_reset(ref_model_t *m)
{
    memset(m, 0, sizeof(*m));
    m->ep0_phase = 0;
}

static void test_random_differential(int steps)
{
    vk_musb_fdrc_dcd_t usbd;
    ref_model_t ref;
    setup_usbd(&usbd, false);
    ref_reset(&ref);

    usb_dc_cfg_t cfg = {
        .speed      = USB_DC_SPEED_FULL,
        .priority   = vsf_arch_prio_0,
        .evthandler = mock_evthandler,
        .param      = &usbd,
    };

    uint8_t tmp[64];
    uint64_t ops_reset = 0, ops_ep_add = 0, ops_ep0 = 0, ops_epn_in = 0, ops_epn_out = 0, ops_stall = 0;

    for (int step = 0; step < steps; step++) {
        uint32_t r = rng_next() % 100;
        mock_evt_clear();

        if (r < 3) {
            g_hw.common.IntrUSB = MUSB_INTRUSB_RESET;
            vk_musb_fdrc_usbd_irq(&usbd);
            g_hw.common.IntrUSB = 0;
            CHECK(g_hw.evt_count == 1 && g_hw.evts[0].evt == USB_ON_RESET);
            vk_musb_fdrc_usbd_reset(&usbd, &cfg);
            memset(g_hw.ep_regs, 0, sizeof(g_hw.ep_regs));
            g_hw.common.FAddr = 0;
            ref_reset(&ref);
            ops_reset++;
        } else if (!ref.ep0_added) {
            CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x00, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
            CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x80, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
            ref.ep0_added = true;
            ref.ep_buf_ptr = 8;
            ops_ep_add++;
        } else if (r < 12) {
            uint8_t ep = (uint8_t)(1 + (rng_next() % 3));
            bool is_in = (rng_next() & 1) != 0;
            uint16_t sz = (rng_next() & 1) ? 64 : 32;
            uint16_t blocks = (uint16_t)(sz >> 3);
            if (is_in && !ref.ep_in_added[ep]) {
                CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, (uint8_t)(0x80 | ep), USB_EP_TYPE_BULK, sz) == VSF_ERR_NONE);
                ref.ep_in_added[ep] = true;
                ref.ep_in_size[ep] = sz;
                ref.ep_buf_ptr += blocks;
                ops_ep_add++;
            } else if (!is_in && !ref.ep_out_added[ep]) {
                CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, ep, USB_EP_TYPE_BULK, sz) == VSF_ERR_NONE);
                ref.ep_out_added[ep] = true;
                ref.ep_out_size[ep] = sz;
                ref.ep_buf_ptr += blocks;
                ops_ep_add++;
            }
        } else if (r < 18) {
            uint8_t addr = (uint8_t)(rng_next() & 0x7F);
            vk_musb_fdrc_usbd_set_address(&usbd, addr);
            ref.addr = addr;
        } else if (r < 48) {
            if (ref.ep0_phase == 0) {
                bool is_in = (rng_next() & 1) != 0;
                uint16_t len = (uint16_t)(16 + (rng_next() % 112));
                inject_ep0_setup(&usbd, is_in ? 0x80 : 0x01);
                CHECK(g_hw.evt_count == 1 && g_hw.evts[0].evt == USB_ON_SETUP);
                vk_musb_fdrc_usbd_get_setup(&usbd, tmp);
                usbd.control_size = len;
                g_hw.ep_regs[0].EP0.CSR0 &= ~(MUSBD_CSR0_RXPKTRDY | MUSBD_CSR0_SERVICEDRXPKGRDY);
                ref.ep0_is_in = is_in;
                ref.ep0_rem = len;
                ref.ep0_phase = is_in ? 1 : 2;
                ops_ep0++;
            } else if (ref.ep0_phase == 1) {
                if (!ref.ep0_tx_rdy && !ref.ep0_status_next) {
                    uint16_t chunk = ref.ep0_rem > 64 ? 64 : ref.ep0_rem;
                    memset(tmp, (uint8_t)(step & 0xFF), chunk);
                    CHECK(vk_musb_fdrc_usbd_ep_transaction_write_buffer(&usbd, 0x80, tmp, chunk) == VSF_ERR_NONE);
                    CHECK(vk_musb_fdrc_usbd_ep_transaction_set_data_size(&usbd, 0x80, chunk) == VSF_ERR_NONE);
                    ref.ep0_rem -= chunk;
                    ref.ep0_tx_rdy = true;
                    ops_ep0++;
                } else if (ref.ep0_tx_rdy) {
                    g_hw.ep_regs[0].EP0.CSR0 &= ~(MUSBD_CSR0_TXPKTRDY | MUSBD_CSR0_DATAEND);
                    trigger_ep0_irq(&usbd);
                    CHECK(g_hw.evt_count == 1 && g_hw.evts[0].evt == USB_ON_IN && g_hw.evts[0].value == 0);
                    ref.ep0_tx_rdy = false;
                    if (ref.ep0_rem == 0) {
                        ref.ep0_status_next = true;
                        ref.ep0_phase = 3;
                    }
                    ops_ep0++;
                }
            } else if (ref.ep0_phase == 2) {
                if (!ref.ep0_out_notified && !ref.ep0_rx_rdy && (rng_next() & 1)) {
                    if (!ref.ep0_out_mask) {
                        CHECK(vk_musb_fdrc_usbd_ep_transaction_enable_out(&usbd, 0x00) == VSF_ERR_NONE);
                        ref.ep0_out_mask = true;
                    }
                } else if (!ref.ep0_rx_rdy) {
                    uint16_t chunk = ref.ep0_rem > 64 ? 64 : ref.ep0_rem;
                    g_hw.hw_fifo.FIFO[0] = (uint8_t)(step & 0xFF);
                    g_hw.ep_regs[0].EP0.Count0 = (uint8_t)chunk;
                    g_hw.ep_regs[0].EP0.CSR0 |= MUSBD_CSR0_RXPKTRDY;
                    trigger_ep0_irq(&usbd);
                    ref.ep0_rx_rdy = true;
                    if (ref.ep0_out_mask) {
                        CHECK(g_hw.evt_count == 1 && g_hw.evts[0].evt == USB_ON_OUT && g_hw.evts[0].value == 0);
                        ref.ep0_out_mask = false;
                        ref.ep0_out_notified = true;
                    } else {
                        CHECK(g_hw.evt_count == 0);
                        ref.ep0_out_mask = true;
                    }
                } else if (!ref.ep0_out_notified && ref.ep0_out_mask) {
                    CHECK(vk_musb_fdrc_usbd_ep_transaction_enable_out(&usbd, 0x00) == VSF_ERR_NONE);
                    CHECK(g_hw.evt_count == 1 && g_hw.evts[0].evt == USB_ON_OUT && g_hw.evts[0].value == 0);
                    ref.ep0_out_mask = false;
                    ref.ep0_out_notified = true;
                } else if (ref.ep0_out_notified) {
                    uint16_t got = (uint16_t)vk_musb_fdrc_usbd_ep_get_data_size(&usbd, 0x00);
                    CHECK(vk_musb_fdrc_usbd_ep_transaction_read_buffer(&usbd, 0x00, tmp, got) == VSF_ERR_NONE);
                    g_hw.ep_regs[0].EP0.CSR0 &= ~(MUSBD_CSR0_RXPKTRDY | MUSBD_CSR0_SERVICEDRXPKGRDY | MUSBD_CSR0_DATAEND);
                    ref.ep0_rem -= got;
                    ref.ep0_rx_rdy = false;
                    ref.ep0_out_notified = false;
                    if (ref.ep0_rem == 0) {
                        ref.ep0_status_next = true;
                        ref.ep0_phase = 3;
                    }
                }
                ops_ep0++;
            } else if (ref.ep0_phase == 3) {
                trigger_ep0_irq(&usbd);
                CHECK(g_hw.evt_count == 1 && g_hw.evts[0].evt == USB_ON_STATUS);
                ref.ep0_status_next = false;
                ref.ep0_phase = 0;
                ops_ep0++;
            }
        } else if (r < 72) {
            uint8_t ep = (uint8_t)(1 + (rng_next() % 3));
            if (ref.ep_in_added[ep] && !ref.ep_in_stalled[ep]) {
                if (!ref.ep_in_busy[ep]) {
                    uint16_t sz = (uint16_t)(1 + (rng_next() % ref.ep_in_size[ep]));
                    memset(tmp, (uint8_t)ep, sz);
                    CHECK(vk_musb_fdrc_usbd_ep_transaction_write_buffer(&usbd, (uint8_t)(0x80 | ep), tmp, sz) == VSF_ERR_NONE);
                    CHECK(vk_musb_fdrc_usbd_ep_transaction_set_data_size(&usbd, (uint8_t)(0x80 | ep), sz) == VSF_ERR_NONE);
                    ref.ep_in_busy[ep] = true;
                } else {
                    g_hw.ep_regs[ep].EPN.TxCSR1 &= ~MUSBD_TXCSR1_TXPKTRDY;
                    g_hw.common.IntrTx1 |= (uint8_t)(1 << ep);
                    vk_musb_fdrc_usbd_irq(&usbd);
                    g_hw.common.IntrTx1 &= (uint8_t)~(1 << ep);
                    CHECK(g_hw.evt_count == 1 && g_hw.evts[0].evt == USB_ON_IN && g_hw.evts[0].value == ep);
                    ref.ep_in_busy[ep] = false;
                }
                ops_epn_in++;
            }
        } else if (r < 94) {
            uint8_t ep = (uint8_t)(1 + (rng_next() % 3));
            if (ref.ep_out_added[ep] && !ref.ep_out_stalled[ep]) {
                if (!ref.ep_out_rdy[ep] && !ref.ep_out_mask[ep] && (rng_next() & 1)) {
                    CHECK(vk_musb_fdrc_usbd_ep_transaction_enable_out(&usbd, ep) == VSF_ERR_NONE);
                    ref.ep_out_mask[ep] = true;
                } else if (!ref.ep_out_rdy[ep]) {
                    uint16_t sz = (uint16_t)(1 + (rng_next() % ref.ep_out_size[ep]));
                    g_hw.hw_fifo.FIFO[ep] = (uint8_t)(ep + 0x10);
                    g_hw.ep_regs[ep].EPN.RxCount1 = (uint8_t)(sz & 0xFF);
                    g_hw.ep_regs[ep].EPN.RxCount2 = (uint8_t)((sz >> 8) & 0x07);
                    g_hw.ep_regs[ep].EPN.RxCSR1 |= MUSBD_RXCSR1_RXPKTRDY;
                    g_hw.common.IntrRx1 |= (uint8_t)(1 << ep);
                    vk_musb_fdrc_usbd_irq(&usbd);
                    g_hw.common.IntrRx1 &= (uint8_t)~(1 << ep);
                    ref.ep_out_rdy[ep] = true;
                    if (ref.ep_out_mask[ep]) {
                        CHECK(g_hw.evt_count == 1 && g_hw.evts[0].evt == USB_ON_OUT && g_hw.evts[0].value == ep);
                        ref.ep_out_mask[ep] = false;
                        ref.ep_out_notified[ep] = true;
                    } else {
                        CHECK(g_hw.evt_count == 0);
                        ref.ep_out_mask[ep] = true;
                    }
                } else if (!ref.ep_out_notified[ep] && ref.ep_out_mask[ep]) {
                    CHECK(vk_musb_fdrc_usbd_ep_transaction_enable_out(&usbd, ep) == VSF_ERR_NONE);
                    CHECK(g_hw.evt_count == 1 && g_hw.evts[0].evt == USB_ON_OUT && g_hw.evts[0].value == ep);
                    ref.ep_out_mask[ep] = false;
                    ref.ep_out_notified[ep] = true;
                } else if (ref.ep_out_notified[ep]) {
                    uint16_t got = (uint16_t)vk_musb_fdrc_usbd_ep_get_data_size(&usbd, ep);
                    CHECK(vk_musb_fdrc_usbd_ep_transaction_read_buffer(&usbd, ep, tmp, got) == VSF_ERR_NONE);
                    ref.ep_out_rdy[ep] = false;
                    ref.ep_out_notified[ep] = false;
                }
                ops_epn_out++;
            }
        } else {
            uint8_t ep = (uint8_t)(1 + (rng_next() % 3));
            if (ref.ep_in_added[ep] && !ref.ep_in_busy[ep]) {
                if (!ref.ep_in_stalled[ep]) {
                    CHECK(vk_musb_fdrc_usbd_ep_set_stall(&usbd, (uint8_t)(0x80 | ep)) == VSF_ERR_NONE);
                    ref.ep_in_stalled[ep] = true;
                } else {
                    CHECK(vk_musb_fdrc_usbd_ep_clear_stall(&usbd, (uint8_t)(0x80 | ep)) == VSF_ERR_NONE);
                    ref.ep_in_stalled[ep] = false;
                }
                ops_stall++;
            }
        }

        CHECK(usbd.ep_buf_ptr == ref.ep_buf_ptr);
        CHECK(vk_musb_fdrc_usbd_get_address(&usbd) == ref.addr);
        for (uint8_t ep = 1; ep <= 3; ep++) {
            if (ref.ep_in_added[ep]) {
                CHECK(vk_musb_fdrc_usbd_ep_get_size(&usbd, (uint8_t)(0x80 | ep)) == ref.ep_in_size[ep]);
                CHECK(vk_musb_fdrc_usbd_ep_is_stalled(&usbd, (uint8_t)(0x80 | ep)) == ref.ep_in_stalled[ep]);
                CHECK(((usbd.in_mask >> ep) & 1) == (ref.ep_in_busy[ep] ? 1 : 0));
            }
            if (ref.ep_out_added[ep]) {
                CHECK(vk_musb_fdrc_usbd_ep_get_size(&usbd, ep) == ref.ep_out_size[ep]);
                CHECK(((usbd.out_mask >> ep) & 1) == (ref.ep_out_mask[ep] ? 1 : 0));
            }
        }
    }

    printf("Random diff: steps=%d reset=%llu ep_add=%llu ep0=%llu epn_in=%llu epn_out=%llu stall=%llu -> PASS\n",
        steps, (unsigned long long)ops_reset, (unsigned long long)ops_ep_add,
        (unsigned long long)ops_ep0, (unsigned long long)ops_epn_in,
        (unsigned long long)ops_epn_out, (unsigned long long)ops_stall);
}

static int g_reentrant_calls = 0;
static uint8_t g_reentrant_buf[64];

static void reentrant_ep0_in_hook(vk_musb_fdrc_dcd_t *usbd, usb_evt_t evt, uint_fast8_t value)
{
    if (evt == USB_ON_IN && value == 0 && g_reentrant_calls == 0) {
        g_reentrant_calls++;
        vk_musb_fdrc_usbd_ep_transaction_write_buffer(usbd, 0x80, g_reentrant_buf, 64);
        vk_musb_fdrc_usbd_ep_transaction_set_data_size(usbd, 0x80, 64);
    }
}

static void repro_confirmed_c_defects(void)
{
    vk_musb_fdrc_dcd_t usbd;

    setup_usbd(&usbd, false);
    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x00, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x80, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x81, USB_EP_TYPE_BULK, 64) == VSF_ERR_NONE);
    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x01, USB_EP_TYPE_BULK, 64) == VSF_ERR_NONE);

    vk_musb_fdrc_usbd_ep_set_stall(&usbd, 0x81);
    vk_musb_fdrc_usbd_ep_set_stall(&usbd, 0x01);
    CHECK(vk_musb_fdrc_usbd_ep_is_stalled(&usbd, 0x81) == true);
    CHECK(vk_musb_fdrc_usbd_ep_is_stalled(&usbd, 0x01) == true);
    g_hw.ep_regs[1].EPN.TxCSR1 |= MUSBD_TXCSR1_SENTSTALL;
    g_hw.ep_regs[1].EPN.RxCSR1 |= MUSBD_RXCSR1_SENTSTALL;
    g_hw.common.IntrTx1 |= (1 << 1);
    g_hw.common.IntrRx1 |= (1 << 1);
    vk_musb_fdrc_usbd_irq(&usbd);
    g_hw.common.IntrTx1 = 0;
    g_hw.common.IntrRx1 = 0;
    CHECK(vk_musb_fdrc_usbd_ep_is_stalled(&usbd, 0x81) == false);
    CHECK((g_hw.ep_regs[1].EPN.TxCSR1 & MUSBD_TXCSR1_SENTSTALL) != 0);
    CHECK(vk_musb_fdrc_usbd_ep_is_stalled(&usbd, 0x01) == false);
    CHECK((g_hw.ep_regs[1].EPN.RxCSR1 & MUSBD_RXCSR1_SENTSTALL) != 0);
    printf("CONFIRMED D1: EPN SENTSTALL ISR cleared SENDSTALL instead of SENTSTALL (TxCSR1=0x%02X RxCSR1=0x%02X)\n",
        (unsigned)g_hw.ep_regs[1].EPN.TxCSR1, (unsigned)g_hw.ep_regs[1].EPN.RxCSR1);

    setup_usbd(&usbd, false);
    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x00, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x80, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x01, USB_EP_TYPE_BULK, 64) == VSF_ERR_NONE);
    CHECK(vk_musb_fdrc_usbd_ep_transaction_enable_out(&usbd, 0x01) == VSF_ERR_NONE);
    mock_evt_clear();
    g_hw.ep_regs[1].EPN.RxCSR1 = MUSBD_RXCSR1_OVERRUN;
    g_hw.common.IntrRx1 = (1 << 1);
    vk_musb_fdrc_usbd_irq(&usbd);
    g_hw.common.IntrRx1 = 0;
    CHECK(g_hw.evt_count == 1 && g_hw.evts[0].evt == USB_ON_OUT && g_hw.evts[0].value == 1);
    g_expect_assert = true;
    int caught_d2 = setjmp(g_assert_jmp);
    if (!caught_d2) {
        (void)vk_musb_fdrc_usbd_ep_get_data_size(&usbd, 0x01);
    }
    CHECK(caught_d2 == 1);
    printf("CONFIRMED D2: EPN RX ISR emitted spurious USB_ON_OUT with RXPKTRDY=0, tripping assert %s:%d (%s)\n",
        g_last_assert_file, g_last_assert_line, g_last_assert_expr);

    setup_usbd(&usbd, false);
    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x00, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x80, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
    inject_ep0_setup(&usbd, 0x80);
    uint8_t setup[8];
    vk_musb_fdrc_usbd_get_setup(&usbd, setup);
    usbd.control_size = 192;
    g_hw.ep_regs[0].EP0.CSR0 &= ~(MUSBD_CSR0_RXPKTRDY | MUSBD_CSR0_SERVICEDRXPKGRDY);
    vk_musb_fdrc_usbd_ep_transaction_write_buffer(&usbd, 0x80, g_reentrant_buf, 64);
    vk_musb_fdrc_usbd_ep_transaction_set_data_size(&usbd, 0x80, 64);
    g_reentrant_calls = 0;
    g_hw.on_evt_hook = reentrant_ep0_in_hook;
    g_hw.ep_regs[0].EP0.CSR0 &= ~MUSBD_CSR0_TXPKTRDY;
    trigger_ep0_irq(&usbd);
    g_hw.on_evt_hook = NULL;
    CHECK(g_reentrant_calls == 1);
    CHECK(usbd.ep0_state == MUSB_FDRC_USBD_EP0_IDLE);
    CHECK((g_hw.ep_regs[0].EP0.CSR0 & MUSBD_CSR0_TXPKTRDY) != 0);
    mock_evt_clear();
    g_hw.ep_regs[0].EP0.CSR0 &= ~MUSBD_CSR0_TXPKTRDY;
    trigger_ep0_irq(&usbd);
    CHECK(g_hw.evt_count == 0);
    printf("CONFIRMED D3: Reentrant EP0 USB_ON_IN clobbered ep0_state to IDLE, dropping packet 2 USB_ON_IN\n");

    setup_usbd(&usbd, true);
    CHECK(vk_musb_fdrc_usbd_ep_get_feature(&usbd, 0x81, 0) == USB_DC_FEATURE_TRANSFER);
    g_expect_assert = true;
    int caught_d6a = setjmp(g_assert_jmp);
    if (!caught_d6a) {
        vk_musb_fdrc_usbd_ep_transfer_send(&usbd, 0x81, g_reentrant_buf, 16, false);
    }
    CHECK(caught_d6a == 1);
    g_expect_assert = true;
    int caught_d6b = setjmp(g_assert_jmp);
    if (!caught_d6b) {
        vk_musb_fdrc_usbd_ep_transfer_recv(&usbd, 0x01, g_reentrant_buf, 16);
    }
    CHECK(caught_d6b == 1);
    printf("CONFIRMED D6: is_dma=true advertises USB_DC_FEATURE_TRANSFER but ep_transfer_send/recv assert(false)\n");

    setup_usbd(&usbd, false);
    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x00, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x80, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x81, USB_EP_TYPE_BULK, 64) == VSF_ERR_NONE);
    vk_musb_fdrc_usbd_ep_transaction_write_buffer(&usbd, 0x81, g_reentrant_buf, 16);
    vk_musb_fdrc_usbd_ep_transaction_set_data_size(&usbd, 0x81, 16);
    CHECK((usbd.in_mask & (1 << 1)) != 0);
    vk_musb_fdrc_usbd_ep_set_stall(&usbd, 0x81);
    vk_musb_fdrc_usbd_ep_clear_stall(&usbd, 0x81);
    CHECK((usbd.in_mask & (1 << 1)) != 0);
    printf("CONFIRMED D7: ep_clear_stall(0x81) set FLUSHFIFO but left stale in_mask=0x%04X\n",
        (unsigned)usbd.in_mask);

    setup_usbd(&usbd, false);
    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x00, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
    CHECK(vk_musb_fdrc_usbd_ep_add(&usbd, 0x80, USB_EP_TYPE_CONTROL, 64) == VSF_ERR_NONE);
    mock_evt_clear();
    inject_ep0_setup(&usbd, 0x00);
    CHECK(g_hw.evt_count == 1 && g_hw.evts[0].evt == USB_ON_SETUP);
    vk_musb_fdrc_usbd_get_setup(&usbd, setup);
    vk_musb_fdrc_usbd_status_stage(&usbd, true);
    CHECK((g_hw.ep_regs[0].EP0.CSR0 & MUSBD_CSR0_DATAEND) == 0);
    CHECK(usbd.is_status_notified == false);
    g_hw.ep_regs[0].EP0.CSR0 &= ~(MUSBD_CSR0_RXPKTRDY | MUSBD_CSR0_SERVICEDRXPKGRDY);
    mock_evt_clear();
    inject_ep0_setup(&usbd, 0x80);
    CHECK(g_hw.evt_count == 0 && (usbd.out_mask & 1) != 0);
    printf("CONFIRMED D8: 0-len SETUP + status_stage() left DATAEND=0, is_status_notified=0; next SETUP misrouted to on_data_out (out_mask=0x%04X)\n",
        (unsigned)usbd.out_mask);

    setup_usbd(&usbd, false);
    mock_evt_clear();
    g_hw.common.IntrUSB = MUSB_INTRUSB_RESET;
    vk_musb_fdrc_usbd_irq(&usbd);
    CHECK(g_hw.evt_count == 1 && g_hw.evts[0].evt == USB_ON_RESET);
    CHECK(usbd.is_resetting == true);
    mock_evt_clear();
    g_hw.common.IntrUSB = MUSB_INTRUSB_SOF | MUSB_INTRUSB_RESUME;
    vk_musb_fdrc_usbd_irq(&usbd);
    CHECK(usbd.is_resetting == true);
    g_hw.common.IntrUSB = MUSB_INTRUSB_RESET;
    vk_musb_fdrc_usbd_irq(&usbd);
    CHECK(g_hw.evt_count == 0);
    printf("CONFIRMED D9: IntrUSBE=MUSB_INTRUSBE_RESET makes else-if(status) unreachable; is_resetting stayed true and suppressed subsequent RESET\n");
}

#endif

int main(void)
{
#if defined(MUSB_TEST_INDEX)
    test_index_and_dynfifo_mode();
#else
    test_init_addr_frame_and_ep_add();
    test_ep0_control_in_and_out();
    test_ep0_same_isr_notify_order();
    test_epn_and_reset();
    test_random_differential(50000);
    repro_confirmed_c_defects();
    printf("ALL MUSB DCD DIFF TESTS PASSED\n");
#endif
    return 0;
}
