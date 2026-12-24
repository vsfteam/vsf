#ifndef __WIN_UART_ACSL_ARCH_STUB_H__
#define __WIN_UART_ACSL_ARCH_STUB_H__

#include "hal/arch/template/template_generic.h"

typedef void (*vsf_arch_irq_entry_t)(void *);

typedef struct vsf_arch_irq_request_t {
    int  id;
    bool is_inited;
} vsf_arch_irq_request_t;

typedef struct vsf_arch_irq_thread_t {
    int              id;
    vsf_arch_prio_t  priority;
} vsf_arch_irq_thread_t;

extern int __vsf_arch_trace(int level, const char *format, ...);
extern void __vsf_arch_irq_request_init(vsf_arch_irq_request_t *request);
extern void __vsf_arch_irq_request_fini(vsf_arch_irq_request_t *request);
extern void __vsf_arch_irq_request_pend(vsf_arch_irq_request_t *request);
extern void __vsf_arch_irq_request_send(vsf_arch_irq_request_t *request);
extern void __vsf_arch_irq_init(vsf_arch_irq_thread_t *irq_thread, char *name,
                                vsf_arch_irq_entry_t entry, vsf_arch_prio_t priority);
extern void __vsf_arch_irq_fini(vsf_arch_irq_thread_t *irq_thread);
extern void __vsf_arch_irq_set_background(vsf_arch_irq_thread_t *irq_thread);
extern void __vsf_arch_irq_start(vsf_arch_irq_thread_t *irq_thread);
extern void __vsf_arch_irq_end(vsf_arch_irq_thread_t *irq_thread, bool is_terminate);

#endif
