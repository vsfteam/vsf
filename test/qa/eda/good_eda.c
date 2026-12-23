/* Compliant VSF EDA & native vsf_thread self-test (must produce 0 findings). */
#include <assert.h>
#include <stddef.h>
#include "selftest_stubs.h"

static uint32_t g_count = 0;
static uint8_t g_tx_buf[8] = { 0 };
static vsf_eda_t g_static_eda;

void good_app_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    assert(eda != NULL);
    (void)eda;
    if (evt == 1) {
        g_count++;
        vsf_teda_set_timer_ms(10);
        vsf_systimer_tick_t start = vsf_systimer_get_tick();
        if ((vsf_systimer_tick_t)(vsf_systimer_get_tick() - start) < 100U) {
            g_count++;
        }
        /* 64-bit systimer compared with 64-bit deadline: no wraparound, auto-allowed */
        uint64_t deadline64 = 10000ULL;
        if (vsf_systimer_get_ms() < deadline64) {
            g_count++;
        }
        /* Static buffer passed to async API: safe */
        (void)vsf_eda_post_msg(eda, &g_count);
        (void)vsf_spi_request_transfer(eda, g_tx_buf, g_tx_buf, sizeof(g_tx_buf));
    }
}

void vsf_thread_good_entry(vsf_thread_cb_t *thread)
{
    (void)thread;
    vsf_thread_delay_ms(10);
    (void)vsf_linux_init(0);
}
