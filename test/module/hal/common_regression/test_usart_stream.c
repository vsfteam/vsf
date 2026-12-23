#include "hal/vsf_hal.h"
#include "service/vsf_service.h"
#include "hal/utilities/stream/usart/vsf_usart_stream.h"
#include <stdio.h>
#include <string.h>

#define test_check(cond, label)                                                \
    do {                                                                       \
        if (!(cond)) {                                                         \
            fprintf(stderr, "FAIL %s\n", (label));                             \
            return 1;                                                          \
        }                                                                      \
    } while (0)

typedef struct mock_stream_usart_t {
    vsf_usart_t use_as__vsf_usart_t;
    vsf_usart_cfg_t cfg;
    vsf_usart_irq_mask_t irq_en;
    vsf_err_t init_ret;
    int enable_ongoing_cnt;
    int init_calls;
    int enable_calls;
    int irq_enable_calls;
    int tx_req_calls;
    uint8_t rx_fifo[32];
    uint32_t rx_fifo_len;
    uint8_t last_tx[32];
    uint32_t last_tx_len;
} mock_stream_usart_t;

static vsf_err_t mock_usart_init(vsf_usart_t *p, vsf_usart_cfg_t *cfg)
{
    mock_stream_usart_t *m = (mock_stream_usart_t *)p;
    m->init_calls++;
    if (m->init_ret != VSF_ERR_NONE) {
        return m->init_ret;
    }
    m->cfg = *cfg;
    return VSF_ERR_NONE;
}

static void mock_usart_fini(vsf_usart_t *p)
{
    (void)p;
}

static fsm_rt_t mock_usart_enable(vsf_usart_t *p)
{
    mock_stream_usart_t *m = (mock_stream_usart_t *)p;
    m->enable_calls++;
    if (m->enable_ongoing_cnt > 0) {
        m->enable_ongoing_cnt--;
        return fsm_rt_on_going;
    }
    return fsm_rt_cpl;
}

static fsm_rt_t mock_usart_disable(vsf_usart_t *p)
{
    (void)p;
    return fsm_rt_cpl;
}

static void mock_usart_irq_enable(vsf_usart_t *p, vsf_usart_irq_mask_t irq_mask)
{
    mock_stream_usart_t *m = (mock_stream_usart_t *)p;
    m->irq_enable_calls++;
    m->irq_en |= irq_mask;
}

static void mock_usart_irq_disable(vsf_usart_t *p, vsf_usart_irq_mask_t irq_mask)
{
    mock_stream_usart_t *m = (mock_stream_usart_t *)p;
    m->irq_en &= ~irq_mask;
}

static uint_fast32_t mock_usart_rxfifo_cnt(vsf_usart_t *p)
{
    return ((mock_stream_usart_t *)p)->rx_fifo_len;
}

static uint_fast32_t mock_usart_rxfifo_read(vsf_usart_t *p, void *buf, uint_fast32_t count)
{
    mock_stream_usart_t *m = (mock_stream_usart_t *)p;
    uint_fast32_t n = count < m->rx_fifo_len ? count : m->rx_fifo_len;
    if (n > 0) {
        memcpy(buf, m->rx_fifo, n);
        memmove(m->rx_fifo, m->rx_fifo + n, m->rx_fifo_len - n);
        m->rx_fifo_len -= n;
    }
    return n;
}

static vsf_err_t mock_usart_request_tx(vsf_usart_t *p, void *buf, uint_fast32_t count)
{
    mock_stream_usart_t *m = (mock_stream_usart_t *)p;
    m->tx_req_calls++;
    uint_fast32_t n = count < sizeof(m->last_tx) ? count : sizeof(m->last_tx);
    memcpy(m->last_tx, buf, n);
    m->last_tx_len = (uint32_t)count;
    return VSF_ERR_NONE;
}

static const vsf_usart_op_t s_mock_usart_op = {
    .init = mock_usart_init,
    .fini = mock_usart_fini,
    .enable = mock_usart_enable,
    .disable = mock_usart_disable,
    .irq_enable = mock_usart_irq_enable,
    .irq_disable = mock_usart_irq_disable,
    .rxfifo_get_data_count = mock_usart_rxfifo_cnt,
    .rxfifo_read = mock_usart_rxfifo_read,
    .request_tx = mock_usart_request_tx,
};

static int test_enable_poll(void)
{
    mock_stream_usart_t hw;
    memset(&hw, 0, sizeof(hw));
    hw.use_as__vsf_usart_t.op = &s_mock_usart_op;
    hw.enable_ongoing_cnt = 2;

    uint8_t rx_buf[32], tx_buf[32];
    vsf_mem_stream_t stream_rx = {
        .op = &vsf_mem_stream_op,
        .buffer = rx_buf,
        .size = sizeof(rx_buf),
    };
    vsf_mem_stream_t stream_tx = {
        .op = &vsf_mem_stream_op,
        .buffer = tx_buf,
        .size = sizeof(tx_buf),
    };
    vsf_stream_init(&stream_rx.use_as__vsf_stream_t);
    vsf_stream_init(&stream_tx.use_as__vsf_stream_t);
    vsf_stream_connect_rx(&stream_rx.use_as__vsf_stream_t);
    vsf_stream_connect_tx(&stream_tx.use_as__vsf_stream_t);

    vsf_usart_stream_t us = {
        .usart = &hw.use_as__vsf_usart_t,
        .stream_rx = &stream_rx.use_as__vsf_stream_t,
        .stream_tx = &stream_tx.use_as__vsf_stream_t,
    };

    vsf_usart_cfg_t cfg = {
        .mode = VSF_USART_8_BIT_LENGTH | VSF_USART_NO_PARITY | VSF_USART_1_STOPBIT,
        .baudrate = 115200,
        .isr = { .prio = vsf_arch_prio_0 },
    };

    vsf_err_t err = vsf_usart_stream_init(&us, &cfg);
    test_check(err == VSF_ERR_NONE, "usart_stream_enable_poll[init]");
    test_check(hw.cfg.isr.handler_fn != NULL && hw.cfg.isr.target_ptr == &us,
               "usart_stream_enable_poll[hw_isr]");
    test_check(hw.irq_enable_calls == 1 &&
               hw.irq_en == (VSF_USART_IRQ_MASK_RX | VSF_USART_IRQ_MASK_TX_CPL | VSF_USART_IRQ_MASK_ERR),
               "usart_stream_enable_poll[irq_en]");
    test_check(hw.enable_calls == 3, "usart_stream_enable_poll[poll_calls]");
    test_check(vsf_stream_is_tx_connected(&stream_rx.use_as__vsf_stream_t) &&
               vsf_stream_is_rx_connected(&stream_tx.use_as__vsf_stream_t),
               "usart_stream_enable_poll[streams_connected]");

    /* Verify RX and TX paths operate through the installed ISR handler */
    memcpy(hw.rx_fifo, "abc", 3);
    hw.rx_fifo_len = 3;
    hw.cfg.isr.handler_fn(hw.cfg.isr.target_ptr, &hw.use_as__vsf_usart_t, VSF_USART_IRQ_MASK_RX);
    uint8_t got[4] = { 0 };
    test_check(vsf_stream_read(&stream_rx.use_as__vsf_stream_t, got, 3) == 3 &&
               memcmp(got, "abc", 3) == 0,
               "usart_stream_enable_poll[rx_data]");

    uint8_t msg[4] = { 'T', 'E', 'S', 'T' };
    test_check(vsf_stream_write(&stream_tx.use_as__vsf_stream_t, msg, 4) == 4 &&
               hw.tx_req_calls == 1 && hw.last_tx_len == 4 && memcmp(hw.last_tx, msg, 4) == 0,
               "usart_stream_enable_poll[tx_data]");

    printf("PASS usart_stream_enable_poll\n");
    return 0;
}

static int test_init_error(void)
{
    uint8_t rx_buf[16], tx_buf[16];
    vsf_mem_stream_t stream_rx = {
        .op = &vsf_mem_stream_op,
        .buffer = rx_buf,
        .size = sizeof(rx_buf),
    };
    vsf_mem_stream_t stream_tx = {
        .op = &vsf_mem_stream_op,
        .buffer = tx_buf,
        .size = sizeof(tx_buf),
    };
    vsf_stream_init(&stream_rx.use_as__vsf_stream_t);
    vsf_stream_init(&stream_tx.use_as__vsf_stream_t);
    vsf_stream_connect_rx(&stream_rx.use_as__vsf_stream_t);
    vsf_stream_connect_tx(&stream_tx.use_as__vsf_stream_t);

    mock_stream_usart_t hw;
    memset(&hw, 0, sizeof(hw));
    hw.use_as__vsf_usart_t.op = &s_mock_usart_op;
    hw.init_ret = VSF_ERR_INVALID_PARAMETER;

    vsf_usart_stream_t us = {
        .usart = &hw.use_as__vsf_usart_t,
        .stream_rx = &stream_rx.use_as__vsf_stream_t,
        .stream_tx = &stream_tx.use_as__vsf_stream_t,
    };
    vsf_usart_cfg_t cfg = {
        .baudrate = 9600,
    };

    vsf_err_t err = vsf_usart_stream_init(&us, &cfg);
    test_check(err == VSF_ERR_INVALID_PARAMETER, "usart_stream_init_error[err]");
    test_check(hw.init_calls == 1, "usart_stream_init_error[init_calls]");
    test_check(hw.irq_enable_calls == 0 && hw.enable_calls == 0,
               "usart_stream_init_error[no_irq_or_enable]");
    test_check(!vsf_stream_is_tx_connected(&stream_rx.use_as__vsf_stream_t) &&
               !vsf_stream_is_rx_connected(&stream_tx.use_as__vsf_stream_t),
               "usart_stream_init_error[streams_disconnected]");

    printf("PASS usart_stream_init_error\n");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        return test_enable_poll() | test_init_error();
    }
    if (strcmp(argv[1], "enable_poll") == 0) {
        return test_enable_poll();
    }
    if (strcmp(argv[1], "init_error") == 0) {
        return test_init_error();
    }
    return 2;
}
