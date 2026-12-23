#include "hal/vsf_hal.h"
#include "service/vsf_service.h"
#include "hal/utilities/stream/usart/vsf_usart_stream.h"
#include <stdio.h>
#include <string.h>

typedef struct mock_stream_usart_t {
    vsf_usart_t use_as__vsf_usart_t;
    vsf_usart_cfg_t cfg;
    vsf_usart_irq_mask_t irq_en;
    vsf_err_t init_ret;
    int enable_ongoing_cnt;
    bool enable_fail;
    int init_calls;
    int fini_calls;
    int enable_calls;
    int irq_enable_calls;
    int irq_disable_calls;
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
    mock_stream_usart_t *m = (mock_stream_usart_t *)p;
    m->fini_calls++;
}

static fsm_rt_t mock_usart_enable(vsf_usart_t *p)
{
    mock_stream_usart_t *m = (mock_stream_usart_t *)p;
    m->enable_calls++;
    if (m->enable_ongoing_cnt > 0) {
        m->enable_ongoing_cnt--;
        return fsm_rt_on_going;
    }
    if (m->enable_fail) {
        return fsm_rt_err;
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
    m->irq_disable_calls++;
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

static void caller_sentinel_isr(void *target, vsf_usart_t *usart, vsf_usart_irq_mask_t mask)
{
    (void)target;
    (void)usart;
    (void)mask;
}

static int test_cfg_preserved_and_enable_polled(void)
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

    int sentinel_target = 0x42;
    vsf_usart_cfg_t cfg = {
        .mode = VSF_USART_8_BIT_LENGTH | VSF_USART_NO_PARITY | VSF_USART_1_STOPBIT,
        .baudrate = 115200,
        .isr = {
            .handler_fn = caller_sentinel_isr,
            .target_ptr = &sentinel_target,
            .prio = vsf_arch_prio_0,
        },
    };

    vsf_err_t err = vsf_usart_stream_init(&us, &cfg);
    if (err != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL usart_stream_poll_cfg[init]: err=%d\n", (int)err);
        return 1;
    }

    if (cfg.isr.handler_fn != caller_sentinel_isr || cfg.isr.target_ptr != &sentinel_target) {
        fprintf(stderr, "FAIL usart_stream_poll_cfg[cfg_mutated]: fn=%p target=%p\n",
                (void *)cfg.isr.handler_fn, cfg.isr.target_ptr);
        return 1;
    }
    if (hw.cfg.isr.handler_fn == NULL || hw.cfg.isr.handler_fn == caller_sentinel_isr ||
        hw.cfg.isr.target_ptr != &us) {
        fprintf(stderr, "FAIL usart_stream_poll_cfg[hw_isr]\n");
        return 1;
    }
    if (hw.enable_calls != 3) {
        fprintf(stderr, "FAIL usart_stream_poll_cfg[poll]: enable_calls=%d (expected 3)\n",
                hw.enable_calls);
        return 1;
    }
    if (!vsf_stream_is_tx_connected(&stream_rx.use_as__vsf_stream_t) ||
        !vsf_stream_is_rx_connected(&stream_tx.use_as__vsf_stream_t)) {
        fprintf(stderr, "FAIL usart_stream_poll_cfg[streams_not_connected]\n");
        return 1;
    }

    /* Verify RX and TX paths operate through the installed ISR handler */
    memcpy(hw.rx_fifo, "abc", 3);
    hw.rx_fifo_len = 3;
    hw.cfg.isr.handler_fn(hw.cfg.isr.target_ptr, &hw.use_as__vsf_usart_t, VSF_USART_IRQ_MASK_RX);
    uint8_t got[4] = { 0 };
    if (vsf_stream_read(&stream_rx.use_as__vsf_stream_t, got, 3) != 3 ||
        memcmp(got, "abc", 3) != 0) {
        fprintf(stderr, "FAIL usart_stream_poll_cfg[rx_data]\n");
        return 1;
    }

    uint8_t msg[4] = { 'T', 'E', 'S', 'T' };
    if (vsf_stream_write(&stream_tx.use_as__vsf_stream_t, msg, 4) != 4 ||
        hw.tx_req_calls != 1 || hw.last_tx_len != 4 || memcmp(hw.last_tx, msg, 4) != 0) {
        fprintf(stderr, "FAIL usart_stream_poll_cfg[tx_data]: calls=%d len=%u\n",
                hw.tx_req_calls, (unsigned)hw.last_tx_len);
        return 1;
    }

    printf("PASS usart_stream_poll_cfg\n");
    return 0;
}

static int test_init_and_enable_fail_rollback(void)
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

    /* Case 1: vsf_usart_init fails */
    mock_stream_usart_t hw1;
    memset(&hw1, 0, sizeof(hw1));
    hw1.use_as__vsf_usart_t.op = &s_mock_usart_op;
    hw1.init_ret = VSF_ERR_INVALID_PARAMETER;

    vsf_usart_stream_t us1 = {
        .usart = &hw1.use_as__vsf_usart_t,
        .stream_rx = &stream_rx.use_as__vsf_stream_t,
        .stream_tx = &stream_tx.use_as__vsf_stream_t,
    };
    vsf_usart_cfg_t cfg = {
        .baudrate = 9600,
        .isr = { .handler_fn = caller_sentinel_isr, .target_ptr = &hw1 },
    };

    vsf_err_t err = vsf_usart_stream_init(&us1, &cfg);
    if (err != VSF_ERR_INVALID_PARAMETER || hw1.irq_enable_calls != 0 ||
        hw1.enable_calls != 0 ||
        vsf_stream_is_tx_connected(&stream_rx.use_as__vsf_stream_t) ||
        vsf_stream_is_rx_connected(&stream_tx.use_as__vsf_stream_t)) {
        fprintf(stderr, "FAIL usart_stream_rollback[init_fail]: err=%d irq_en=%d en=%d\n",
                (int)err, hw1.irq_enable_calls, hw1.enable_calls);
        return 1;
    }

    /* Case 2: vsf_usart_enable fails after on_going -> must disable IRQs & fini */
    mock_stream_usart_t hw2;
    memset(&hw2, 0, sizeof(hw2));
    hw2.use_as__vsf_usart_t.op = &s_mock_usart_op;
    hw2.enable_ongoing_cnt = 1;
    hw2.enable_fail = true;

    vsf_usart_stream_t us2 = {
        .usart = &hw2.use_as__vsf_usart_t,
        .stream_rx = &stream_rx.use_as__vsf_stream_t,
        .stream_tx = &stream_tx.use_as__vsf_stream_t,
    };

    err = vsf_usart_stream_init(&us2, &cfg);
    if (err != VSF_ERR_FAIL || hw2.enable_calls != 2 || hw2.irq_disable_calls != 1 ||
        hw2.irq_en != 0 || hw2.fini_calls != 1 ||
        vsf_stream_is_tx_connected(&stream_rx.use_as__vsf_stream_t) ||
        vsf_stream_is_rx_connected(&stream_tx.use_as__vsf_stream_t)) {
        fprintf(stderr, "FAIL usart_stream_rollback[enable_fail]: err=%d en=%d irq_dis=%d irq=0x%x fini=%d\n",
                (int)err, hw2.enable_calls, hw2.irq_disable_calls,
                (unsigned)hw2.irq_en, hw2.fini_calls);
        return 1;
    }

    printf("PASS usart_stream_rollback\n");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        return test_cfg_preserved_and_enable_polled() | test_init_and_enable_fail_rollback();
    }
    if (strcmp(argv[1], "poll_cfg") == 0) {
        return test_cfg_preserved_and_enable_polled();
    }
    if (strcmp(argv[1], "rollback") == 0) {
        return test_init_and_enable_fail_rollback();
    }
    return 2;
}
