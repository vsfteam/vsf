/* Defective VSF EDA & native vsf_thread self-test (every violation must be caught). */
#include "selftest_stubs.h"

static volatile uint32_t g_ready = 0;

void bad_app_evthandler(vsf_eda_t *eda, vsf_evt_t evt, uint32_t len)
{
    (void)eda;
    (void)evt;
    uint8_t tmp[len];
    tmp[0] = 0;
    (void)tmp[0];
    vTaskDelay(10);
    vsf_thread_delay_ms(5);
    (void)__vsf_thread_wait_for_sync(eda, -1);
    (void)xSemaphoreTake(eda, 100U);
    (void)read(0, tmp, 1U);
    vsf_teda_set_timer_ms(0);
    if (vsf_systimer_get_tick() < 1000U) {
        g_ready = 1U;
    }
    uint32_t deadline32 = 1000U;
    if (vsf_systimer_get_ms() < deadline32) {
        g_ready = 2U;
    }
    uint32_t local_msg = 1U;
    uint8_t local_dma[8] = { 0 };
    vsf_eda_t stack_eda = { 0 };
    (void)stack_eda.state;
    (void)vsf_eda_post_msg(eda, &local_msg);
    (void)vsf_spi_request_transfer(eda, local_dma, local_dma, sizeof(local_dma));
    if (vsf_eda_sync_decrease(eda, -1) >= 0) {
        while (!g_ready) {
        }
    }
}

void vsf_thread_bad_entry(vsf_thread_cb_t *thread)
{
    uint8_t buf[4];
    (void)thread;
    (void)read(0, buf, sizeof(buf));
    (void)vsf_linux_fd_get(0);
}

/* Custom-named peda / pt / task / fsm entry (identified by 2nd param vsf_evt_t). */
void custom_peda_worker(void *vsf_plocal, vsf_evt_t evt)
{
    uint8_t buf[4];
    (void)vsf_plocal;
    (void)evt;
    (void)read(0, buf, sizeof(buf));
    vsf_thread_delay_ms(1);
}
