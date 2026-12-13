/* Shared declarations for EDA QA self-tests. */
#ifndef VSF_QA_EDA_SELFTEST_STUBS_H
#define VSF_QA_EDA_SELFTEST_STUBS_H

#include <stdint.h>

extern void vsf_teda_set_timer_ms(uint32_t ms);
extern void vTaskDelay(uint32_t ticks);
extern void vsf_thread_delay_ms(uint32_t ms);
extern int vsf_eda_sync_decrease(void *sync, int32_t timeout);

#endif
