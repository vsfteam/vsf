/* Defective VSF EDA event handler self-test (every violation must be caught). */
#include "selftest_stubs.h"

static volatile uint32_t g_ready = 0;

void bad_app_evthandler(void *eda, int evt, uint32_t len)
{
    (void)eda;
    (void)evt;
    uint8_t tmp[len];
    tmp[0] = 0;
    (void)tmp[0];
    vTaskDelay(10);
    vsf_thread_delay_ms(5);
    vsf_teda_set_timer_ms(0);
    if (vsf_eda_sync_decrease(eda, -1) >= 0) {
        while (!g_ready) {
        }
    }
}
