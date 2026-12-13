/* Compliant VSF EDA event handler self-test (must produce 0 findings). */
#include "selftest_stubs.h"

static uint32_t g_count = 0;

void good_app_evthandler(void *eda, int evt)
{
    (void)eda;
    if (evt == 1) {
        g_count++;
        vsf_teda_set_timer_ms(10);
    }
}
