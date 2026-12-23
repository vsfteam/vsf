#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hal/driver/x86/win/uart/uart.c"

void vsf_test_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "VSF_ASSERT failed: %s at %s:%d\n", expr, file, line);
    abort();
}

#define CHECK(cond)                                                             \
    do {                                                                        \
        if (!(cond)) {                                                          \
            fprintf(stderr, "CHECK failed at line %d: %s\n", __LINE__, #cond);  \
            return 1;                                                           \
        }                                                                       \
    } while (0)

static int test_str_contains_ci(void)
{
    CHECK(__vsf_hostos_usart_str_contains_ci("USB\\VID_0403&PID_6014\\FT1234AB", NULL));
    CHECK(__vsf_hostos_usart_str_contains_ci("USB\\VID_0403&PID_6014\\FT1234AB", ""));
    CHECK(!__vsf_hostos_usart_str_contains_ci(NULL, "VID_0403"));
    CHECK(__vsf_hostos_usart_str_contains_ci("USB\\VID_0403&PID_6014\\ft1234ab", "vid_0403"));
    CHECK(__vsf_hostos_usart_str_contains_ci("USB\\VID_0403&PID_6014\\ft1234ab", "FT1234AB"));
    CHECK(!__vsf_hostos_usart_str_contains_ci("USB\\VID_0403&PID_6014\\ft1234ab", "PID_6001"));

    char long_haystack[320];
    char long_needle[270];
    memset(long_haystack, 'a', sizeof(long_haystack) - 1);
    long_haystack[300] = 'Z';
    long_haystack[sizeof(long_haystack) - 1] = '\0';

    memset(long_needle, 'A', sizeof(long_needle) - 1);
    long_needle[260] = 'z';
    long_needle[sizeof(long_needle) - 1] = '\0';

    CHECK(__vsf_hostos_usart_str_contains_ci(long_haystack + 40, long_needle));
    return 0;
}

static int test_high_port_slot_binding(void)
{
    vsf_hostos_usart_t * const (*ports)[VSF_HOSTOS_USART_COUNT] = __vsf_hostos_usart_port.ports;
    for (uint_fast8_t i = 1; i < VSF_HOSTOS_USART_COUNT; i++) {
        (*ports)[i]->port_idx = 0;
    }

    vsf_usart_t *u200 = __vsf_hostos_usart_bind_port(200);
    CHECK(u200 != NULL);
    CHECK(__vsf_hostos_usart_bind_port(200) == u200);

    vsf_usart_t *u255 = __vsf_hostos_usart_bind_port(255);
    CHECK(u255 != NULL && u255 != u200);

    vsf_usart_t *u45 = __vsf_hostos_usart_bind_port(45);
    CHECK(u45 != NULL && u45 != u200 && u45 != u255);

    CHECK(__vsf_hostos_usart_bind_port(99) == NULL);

    for (uint_fast8_t i = 1; i < VSF_HOSTOS_USART_COUNT; i++) {
        (*ports)[i]->port_idx = 0;
    }
    return 0;
}

static int test_live_locate_nonexistent(void)
{
    vsf_hostos_usart_device_t dev;
    memset(&dev, 0xA5, sizeof(dev));

    vsf_hostos_usart_usb_id_t nonexist = {
        .vid = 0xFFFF,
        .pid = 0xFFFF,
        .serial = "__VSF_NONEXISTENT_USB_SERIAL__",
        .desc = "__VSF_NONEXISTENT_DESC__",
    };
    vsf_usart_t *found = vsf_hostos_usart_locate_device(&nonexist, &dev);
    CHECK(found == NULL);

    vsf_hostos_usart_device_t scanned[4] = { 0 };
    (void)vsf_hostos_usart_scan_devices(scanned, 4);
    return 0;
}

static int test_dcb_2mbps_no_parity_no_hwcontrol(void)
{
    DCB dcb;
    memset(&dcb, 0xFF, sizeof(dcb));
    dcb.DCBlength = sizeof(dcb);

    vsf_usart_cfg_t cfg = {
        .mode = VSF_USART_8_BIT_LENGTH | VSF_USART_NO_PARITY | VSF_USART_1_STOPBIT
                | VSF_USART_NO_HWCONTROL | VSF_USART_TX_ENABLE | VSF_USART_RX_ENABLE,
        .baudrate = 2000000,
    };
    CHECK(__vsf_hostos_usart_fill_dcb(&dcb, &cfg));
    CHECK(dcb.BaudRate == 2000000);
    CHECK(dcb.ByteSize == 8);
    CHECK(dcb.Parity == NOPARITY);
    CHECK(dcb.fParity == FALSE);
    CHECK(dcb.StopBits == ONESTOPBIT);
    CHECK(dcb.fBinary == TRUE);
    CHECK(dcb.fAbortOnError == FALSE);
    CHECK(dcb.fOutxCtsFlow == FALSE);
    CHECK(dcb.fOutxDsrFlow == FALSE);
    CHECK(dcb.fDsrSensitivity == FALSE);
    CHECK(dcb.fOutX == FALSE);
    CHECK(dcb.fInX == FALSE);
    CHECK(dcb.fErrorChar == FALSE);
    CHECK(dcb.fNull == FALSE);
    CHECK(dcb.fDtrControl == DTR_CONTROL_DISABLE);
    CHECK(dcb.fRtsControl == RTS_CONTROL_DISABLE);

    cfg.mode = VSF_USART_8_BIT_LENGTH | VSF_USART_EVEN_PARITY | VSF_USART_2_STOPBIT
               | VSF_USART_RTS_CTS_HWCONTROL;
    CHECK(__vsf_hostos_usart_fill_dcb(&dcb, &cfg));
    CHECK(dcb.Parity == EVENPARITY);
    CHECK(dcb.fParity == TRUE);
    CHECK(dcb.StopBits == TWOSTOPBITS);
    CHECK(dcb.fOutxCtsFlow == TRUE);
    CHECK(dcb.fRtsControl == RTS_CONTROL_HANDSHAKE);
    return 0;
}

static int test_irq_disable_and_reopen_lifecycle(void)
{
    vsf_hostos_usart_t *u = (*__vsf_hostos_usart_port.ports)[1];
    u->port_idx = 201;
    u->handle = INVALID_HANDLE_VALUE;
    u->prio = vsf_arch_prio_0;
    u->irq_mask = 0;
    u->irq.isrhandler = NULL;
    u->irq.param = NULL;
    u->irq_started = false;
    u->is_to_exit = false;
    u->tx.is_pending = true;
    u->tx.need_tx_irq = false;

    vsf_hostos_usart_irq_disable(u, VSF_USART_IRQ_MASK_TX);
    CHECK(!u->tx.is_pending);
    u->tx.is_pending = true;
    vsf_hostos_usart_irq_enable(u, VSF_USART_IRQ_MASK_TX);
    CHECK(!u->tx.need_tx_irq);

    for (int round = 0; round < 3; round++) {
        CHECK(fsm_rt_cpl == vsf_hostos_usart_enable(u));
        CHECK(vsf_stream_is_tx_connected(&u->rx.stream.use_as__vsf_stream_t));
        CHECK(vsf_stream_is_rx_connected(&u->tx.stream.use_as__vsf_stream_t));
        CHECK(!u->tx.is_pending);
        CHECK(!u->tx.need_tx_irq);

        uint8_t fill[VSF_HOSTOS_USART_CFG_FIFO_SIZE];
        memset(fill, 0x5A, sizeof(fill));
        uint_fast32_t w = vsf_stream_write(&u->rx.stream.use_as__vsf_stream_t, fill, sizeof(fill));
        CHECK(w == sizeof(fill));
        uint8_t drain[16];
        CHECK(16 == vsf_hostos_usart_rxfifo_read(u, drain, sizeof(drain)));
        CHECK(VSF_HOSTOS_USART_CFG_FIFO_SIZE - 16 == vsf_hostos_usart_rxfifo_get_data_count(u));

        int polls = 0;
        fsm_rt_t rt;
        do {
            rt = vsf_hostos_usart_disable(u);
            if (fsm_rt_on_going == rt) {
                Sleep(1);
            }
            polls++;
        } while ((fsm_rt_on_going == rt) && (polls < 500));
        CHECK(fsm_rt_cpl == rt);
        CHECK(!u->irq_started);
        CHECK(u->tx.exited);
        CHECK(u->rx.exited);
        CHECK(!vsf_stream_is_tx_connected(&u->rx.stream.use_as__vsf_stream_t));
        CHECK(!vsf_stream_is_rx_connected(&u->tx.stream.use_as__vsf_stream_t));

        __vsf_hostos_usart_evthandler(&u->tx.stream.use_as__vsf_stream_t, u, VSF_STREAM_ON_IN);
        __vsf_hostos_usart_evthandler(&u->rx.stream.use_as__vsf_stream_t, u, VSF_STREAM_ON_OUT);
    }

    vsf_hostos_usart_fini(u);
    u->port_idx = 0;
    return 0;
}

int main(void)
{
    vsf_arch_init();
    if (test_str_contains_ci() != 0) {
        return EXIT_FAILURE;
    }
    if (test_high_port_slot_binding() != 0) {
        return EXIT_FAILURE;
    }
    if (test_live_locate_nonexistent() != 0) {
        return EXIT_FAILURE;
    }
    if (test_dcb_2mbps_no_parity_no_hwcontrol() != 0) {
        return EXIT_FAILURE;
    }
    if (test_irq_disable_and_reopen_lifecycle() != 0) {
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
