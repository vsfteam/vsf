#ifndef __MOCK_USB_ARCH_H__
#define __MOCK_USB_ARCH_H__

#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef __BYTE_ORDER
#   define __BYTE_ORDER                 __LITTLE_ENDIAN
#endif

#ifndef VSF_ARCH_PRI_NUM
#   define VSF_ARCH_PRI_NUM             1
#endif
#ifndef VSF_ARCH_SWI_NUM
#   define VSF_ARCH_SWI_NUM             0
#endif
#ifndef VSF_SYSTIMER_CFG_IMPL_MODE
#   define VSF_SYSTIMER_CFG_IMPL_MODE   VSF_SYSTIMER_IMPL_NONE
#endif

#define vsf_arch_wakeup()

typedef uint64_t vsf_systimer_tick_t;
typedef uint_fast8_t vsf_gint_state_t;

typedef enum vsf_arch_prio_t {
    VSF_ARCH_PRIO_INVALID = -1,
    vsf_arch_prio_invalid = -1,
    VSF_ARCH_PRIO_0       = 0,
    vsf_arch_prio_0       = 0,
    vsf_arch_prio_highest = 0,
} vsf_arch_prio_t;

typedef void (*vsf_arch_irq_entry_t)(void *);

typedef struct vsf_arch_irq_request_t {
    void *event;
    bool is_inited;
} vsf_arch_irq_request_t;

typedef struct vsf_arch_irq_thread_t {
    const char *name;
    vsf_arch_irq_entry_t entry;
    void *thread;
    vsf_arch_irq_request_t * volatile pending_req;
    volatile bool stop_requested;
    volatile bool exited;
    jmp_buf *exit_jmp;
} vsf_arch_irq_thread_t;

extern void __vsf_arch_irq_sleep(uint32_t ms);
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

extern void usb_unit_arch_stop_thread(vsf_arch_irq_thread_t *irq_thread, vsf_arch_irq_request_t *req);
extern void usb_unit_arch_join_thread(vsf_arch_irq_thread_t *irq_thread);
extern void usb_unit_arch_stop_all(void);
extern void usb_unit_arch_check_abort(void);

#ifdef __cplusplus
}
#endif

#endif
