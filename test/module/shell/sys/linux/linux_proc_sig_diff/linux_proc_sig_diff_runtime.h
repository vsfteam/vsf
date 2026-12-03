#ifndef __LINUX_PROC_SIG_DIFF_RUNTIME_H__
#define __LINUX_PROC_SIG_DIFF_RUNTIME_H__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>

void *host_malloc(size_t sz);
void *host_calloc(size_t n, size_t sz);
void *host_realloc(void *p, size_t sz);
void host_free(void *p);
int host_printf(const char *fmt, ...);
int host_vsnprintf(char *buf, size_t size, const char *fmt, va_list ap);
unsigned long long host_strtoull(const char *nptr, char **endptr, int base);
long long host_strtoll(const char *nptr, char **endptr, int base);
_Noreturn void host_abort(const char *file, int line);

void rt_reset(void);
void rt_set_assert_trap(bool enable);
int rt_get_assert_hits(void);
void rt_set_cur_eda(vsf_eda_t *eda);
int rt_get_wfe_count(void);
void rt_reset_wfe_count(void);
int rt_get_signal_count(void);
int rt_get_last_signal(void);
void rt_reset_signal_log(void);
int rt_get_irq_lock_depth(void);
void rt_reset_irq_lock_depth(void);
void rt_set_systimer_tick(uint64_t tick);
int rt_get_fd_close_count(void);
void rt_reset_fd_close_count(void);
void rt_set_trig_pend_reason(vsf_sync_reason_t reason);

#endif
