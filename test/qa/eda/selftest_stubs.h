/* Shared declarations for EDA QA self-tests. */
#ifndef VSF_QA_EDA_SELFTEST_STUBS_H
#define VSF_QA_EDA_SELFTEST_STUBS_H

#include <stdint.h>
#include "shell/sys/linux/unistd.h"

typedef struct vsf_eda_t {
    uint32_t state;
} vsf_eda_t;

typedef struct vsf_thread_cb_t {
    uint32_t state;
} vsf_thread_cb_t;

typedef int vsf_evt_t;
typedef uint32_t vsf_systimer_tick_t;

extern void vsf_teda_set_timer_ms(uint32_t ms);
extern vsf_systimer_tick_t vsf_systimer_get_tick(void);
extern uint64_t vsf_systimer_get_ms(void);
extern int vsf_eda_post_msg(vsf_eda_t *eda, void *msg);
extern int vsf_spi_request_transfer(void *spi, void *out_buf, void *in_buf, uint32_t cnt);
extern void vTaskDelay(uint32_t ticks);
extern int xSemaphoreTake(void *sem, uint32_t ticks);
extern void vsf_thread_delay_ms(uint32_t ms);
extern int __vsf_thread_wait_for_sync(void *sync, int32_t timeout);
extern int vsf_eda_sync_decrease(void *sync, int32_t timeout);
extern int vsf_linux_init(void *cfg);
extern void *vsf_linux_fd_get(int fd);

#endif
