#include "hal/driver/driver.h"
#include "hal/driver/common/i2c/mrequest_i2c.h"
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <pthread.h>
#endif

#define ITERS 20000

typedef struct mock_hw_i2c_t {
    vsf_i2c_t use_as__vsf_i2c_t;
    vsf_i2c_cfg_t cfg;
    atomic_bool req_active;
    atomic_uint irq_en;
} mock_hw_i2c_t;

static vsf_err_t hw_init(vsf_i2c_t *p, vsf_i2c_cfg_t *cfg)
{
    mock_hw_i2c_t *m = (mock_hw_i2c_t *)p;
    m->cfg = *cfg;
    atomic_store(&m->req_active, false);
    atomic_store(&m->irq_en, 0u);
    return VSF_ERR_NONE;
}

static void hw_fini(vsf_i2c_t *p)
{
    mock_hw_i2c_t *m = (mock_hw_i2c_t *)p;
    atomic_store(&m->req_active, false);
}

static fsm_rt_t hw_enable(vsf_i2c_t *p) { (void)p; return fsm_rt_cpl; }
static fsm_rt_t hw_disable(vsf_i2c_t *p) { (void)p; return fsm_rt_cpl; }

static void hw_irq_enable(vsf_i2c_t *p, vsf_i2c_irq_mask_t mask)
{
    atomic_fetch_or(&((mock_hw_i2c_t *)p)->irq_en, (unsigned)mask);
}

static void hw_irq_disable(vsf_i2c_t *p, vsf_i2c_irq_mask_t mask)
{
    atomic_fetch_and(&((mock_hw_i2c_t *)p)->irq_en, ~(unsigned)mask);
}

static vsf_i2c_status_t hw_status(vsf_i2c_t *p)
{
    vsf_i2c_status_t s = { 0 };
    s.use_as__vsf_peripheral_status_t.is_busy = atomic_load(&((mock_hw_i2c_t *)p)->req_active);
    return s;
}

static vsf_i2c_capability_t hw_capability(vsf_i2c_t *p)
{
    (void)p;
    vsf_i2c_capability_t c = { 0 };
    c.irq_mask = VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE | VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT;
    c.max_transfer_size = 255;
    return c;
}

static vsf_err_t hw_master_request(vsf_i2c_t *p, uint16_t addr, vsf_i2c_cmd_t cmd,
                                   uint_fast16_t count, uint8_t *buf)
{
    (void)addr; (void)cmd; (void)count; (void)buf;
    mock_hw_i2c_t *m = (mock_hw_i2c_t *)p;
    bool expected = false;
    if (!atomic_compare_exchange_strong(&m->req_active, &expected, true)) {
        return VSF_ERR_BUSY;
    }
    return VSF_ERR_NONE;
}

static const vsf_i2c_op_t s_hw_op = {
    .init = hw_init,
    .fini = hw_fini,
    .enable = hw_enable,
    .disable = hw_disable,
    .irq_enable = hw_irq_enable,
    .irq_disable = hw_irq_disable,
    .status = hw_status,
    .capability = hw_capability,
    .master_request = hw_master_request,
};

static mock_hw_i2c_t s_hw;
static vsf_mrequest_i2c_t s_mreq;
static atomic_int s_user_cpl = 0;
static atomic_bool s_stop = false;

static void user_isr(void *target, vsf_i2c_t *i2c_ptr, vsf_i2c_irq_mask_t mask)
{
    (void)target; (void)i2c_ptr;
    if (mask & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE) {
        atomic_fetch_add(&s_user_cpl, 1);
    }
}

#if defined(_WIN32)
static DWORD WINAPI isr_thread(LPVOID arg)
#else
static void *isr_thread(void *arg)
#endif
{
    (void)arg;
    while (!atomic_load(&s_stop)) {
        bool expected = true;
        if (atomic_compare_exchange_strong(&s_hw.req_active, &expected, false)) {
            unsigned en = atomic_load(&s_hw.irq_en);
            vsf_i2c_irq_mask_t m = (vsf_i2c_irq_mask_t)(en & VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);
            if (m != 0 && s_hw.cfg.isr.handler_fn != NULL) {
                s_hw.cfg.isr.handler_fn(s_hw.cfg.isr.target_ptr, &s_hw.use_as__vsf_i2c_t, m);
            }
        }
    }
    return 0;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    memset(&s_hw, 0, sizeof(s_hw));
    memset(&s_mreq, 0, sizeof(s_mreq));

    s_hw.use_as__vsf_i2c_t.op = &s_hw_op;
    s_mreq.use_as__vsf_i2c_t.op = &vsf_mrequest_i2c_op;
    s_mreq.i2c_ptr = &s_hw.use_as__vsf_i2c_t;

    vsf_i2c_cfg_t cfg = {
        .mode = VSF_I2C_MODE_MASTER,
        .clock_hz = 100000,
        .isr = { .handler_fn = user_isr, .target_ptr = NULL },
    };
    vsf_i2c_init(&s_mreq.use_as__vsf_i2c_t, &cfg);
    vsf_i2c_enable(&s_mreq.use_as__vsf_i2c_t);
    vsf_i2c_irq_enable(&s_mreq.use_as__vsf_i2c_t,
                       VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE | VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT);

#if defined(_WIN32)
    HANDLE th = CreateThread(NULL, 0, isr_thread, NULL, 0, NULL);
#else
    pthread_t th;
    pthread_create(&th, NULL, isr_thread, NULL);
#endif

    uint8_t buf[2] = { 0xA5, 0x5A };
    int ok_cnt = 0;
    for (int i = 0; i < ITERS; i++) {
        vsf_err_t e = vsf_i2c_master_request(&s_mreq.use_as__vsf_i2c_t, 0x50,
                                             VSF_I2C_CMD_START | VSF_I2C_CMD_WRITE | VSF_I2C_CMD_STOP,
                                             2, buf);
        if (e == VSF_ERR_NONE) {
            ok_cnt++;
        }
        if ((i & 7) == 0) {
            vsf_i2c_irq_disable(&s_mreq.use_as__vsf_i2c_t, VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT);
            vsf_i2c_irq_enable(&s_mreq.use_as__vsf_i2c_t, VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT);
        }
    }

    atomic_store(&s_stop, true);
#if defined(_WIN32)
    WaitForSingleObject(th, INFINITE);
    CloseHandle(th);
#else
    pthread_join(th, NULL);
#endif

    printf("PASS mrequest_i2c_tsan: iters=%d ok=%d cpl=%d\n", ITERS, ok_cnt, atomic_load(&s_user_cpl));
    return 0;
}
