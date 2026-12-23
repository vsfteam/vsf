#include "hal/arch/vsf_arch.h"
#include "usb_unit_os.h"

#include <stdlib.h>

bool vsf_arch_low_level_init(void)
{
    return true;
}

typedef struct arch_thread_slot_t {
    vsf_arch_irq_thread_t *irq_thread;
    usb_unit_thread_t *os_thread;
} arch_thread_slot_t;

static usb_unit_mutex_t *__g_int_mtx = NULL;
static usb_unit_mutex_t *__g_irq_mtx = NULL;
static usb_unit_mutex_t *__g_reg_mtx = NULL;
static arch_thread_slot_t __g_threads[32];
static int __g_thread_cnt = 0;

#ifdef _MSC_VER
#   define __USB_UNIT_TLS __declspec(thread)
#else
#   define __USB_UNIT_TLS _Thread_local
#endif

static __USB_UNIT_TLS vsf_arch_irq_thread_t *__tls_irq_thread = NULL;
static __USB_UNIT_TLS int __tls_int_depth = 0;

static usb_unit_mutex_t *__get_reg_mtx(void)
{
    if (NULL == __g_reg_mtx) {
        __g_reg_mtx = usb_unit_mutex_create();
    }
    return __g_reg_mtx;
}

static usb_unit_mutex_t *__get_int_mtx(void)
{
    if (NULL == __g_int_mtx) {
        __g_int_mtx = usb_unit_mutex_create();
    }
    return __g_int_mtx;
}

static usb_unit_mutex_t *__get_irq_mtx(void)
{
    if (NULL == __g_irq_mtx) {
        __g_irq_mtx = usb_unit_mutex_create();
    }
    return __g_irq_mtx;
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    vsf_gint_state_t prev = (__tls_int_depth == 0) ? 1u : 0u;
    if (__tls_int_depth == 0) {
        usb_unit_mutex_lock(__get_int_mtx());
    }
    __tls_int_depth++;
    return prev;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    vsf_gint_state_t prev = (__tls_int_depth == 0) ? 1u : 0u;
    if ((level != 0u) && (__tls_int_depth > 0)) {
        __tls_int_depth = 0;
        usb_unit_mutex_unlock(__get_int_mtx());
    }
    return prev;
}

void usb_unit_arch_check_abort(void)
{
    vsf_arch_irq_thread_t *th = __tls_irq_thread;
    if ((th != NULL) && th->stop_requested && (th->exit_jmp != NULL)) {
        longjmp(*th->exit_jmp, 1);
    }
}

void __vsf_arch_irq_sleep(uint32_t ms)
{
    usb_unit_arch_check_abort();
    usb_unit_sleep_ms(ms);
    usb_unit_arch_check_abort();
}

void __vsf_arch_irq_request_init(vsf_arch_irq_request_t *request)
{
    request->event = usb_unit_event_create(false, false);
    request->is_inited = true;
}

void __vsf_arch_irq_request_fini(vsf_arch_irq_request_t *request)
{
    if (request->is_inited && (request->event != NULL)) {
        usb_unit_event_destroy((usb_unit_event_t *)request->event);
        request->event = NULL;
    }
    request->is_inited = false;
}

void __vsf_arch_irq_request_pend(vsf_arch_irq_request_t *request)
{
    vsf_arch_irq_thread_t *th = __tls_irq_thread;
    usb_unit_arch_check_abort();
    if (th != NULL) {
        th->pending_req = request;
    }
    if ((th == NULL) || !th->stop_requested) {
        usb_unit_event_wait((usb_unit_event_t *)request->event, 0xFFFFFFFFu);
    }
    if (th != NULL) {
        th->pending_req = NULL;
    }
    usb_unit_arch_check_abort();
}

void __vsf_arch_irq_request_send(vsf_arch_irq_request_t *request)
{
    if (request->is_inited && (request->event != NULL)) {
        usb_unit_event_set((usb_unit_event_t *)request->event);
    }
}

static void __irq_thread_trampoline(void *arg)
{
    vsf_arch_irq_thread_t *th = (vsf_arch_irq_thread_t *)arg;
    vsf_arch_irq_entry_t entry = th->entry;
    _Alignas(16) jmp_buf local_jmp;
    th->exit_jmp = &local_jmp;
    __tls_irq_thread = th;
    if (setjmp(local_jmp) == 0) {
        entry(th);
    }
    /* entry(th) may have freed the struct containing th (e.g. backend_release). */
    __tls_irq_thread = NULL;
}

void __vsf_arch_irq_init(vsf_arch_irq_thread_t *irq_thread, char *name,
    vsf_arch_irq_entry_t entry, vsf_arch_prio_t priority)
{
    (void)priority;
    (void)__get_int_mtx();
    (void)__get_irq_mtx();
    usb_unit_mutex_lock(__get_reg_mtx());
    irq_thread->name = name;
    irq_thread->entry = entry;
    irq_thread->pending_req = NULL;
    irq_thread->stop_requested = false;
    irq_thread->exited = false;
    usb_unit_thread_t *os_th = usb_unit_thread_create(__irq_thread_trampoline, irq_thread);
    irq_thread->thread = os_th;
    if (__g_thread_cnt < 32) {
        __g_threads[__g_thread_cnt].irq_thread = irq_thread;
        __g_threads[__g_thread_cnt].os_thread = os_th;
        __g_thread_cnt++;
    }
    usb_unit_mutex_unlock(__get_reg_mtx());
}

void __vsf_arch_irq_fini(vsf_arch_irq_thread_t *irq_thread)
{
    usb_unit_mutex_lock(__get_reg_mtx());
    for (int i = 0; i < __g_thread_cnt; i++) {
        if (__g_threads[i].irq_thread == irq_thread) {
            __g_threads[i].irq_thread = NULL;
            break;
        }
    }
    usb_unit_mutex_unlock(__get_reg_mtx());
    irq_thread->exited = true;
}

void __vsf_arch_irq_set_background(vsf_arch_irq_thread_t *irq_thread)
{
    (void)irq_thread;
}

void __vsf_arch_irq_start(vsf_arch_irq_thread_t *irq_thread)
{
    (void)irq_thread;
    usb_unit_mutex_lock(__get_irq_mtx());
}

void __vsf_arch_irq_end(vsf_arch_irq_thread_t *irq_thread, bool is_terminate)
{
    (void)irq_thread;
    (void)is_terminate;
    usb_unit_mutex_unlock(__get_irq_mtx());
}

void usb_unit_arch_stop_thread(vsf_arch_irq_thread_t *irq_thread, vsf_arch_irq_request_t *req)
{
    if (irq_thread->thread != NULL) {
        irq_thread->stop_requested = true;
        if (req != NULL) {
            __vsf_arch_irq_request_send(req);
        }
        usb_unit_thread_join_and_destroy((usb_unit_thread_t *)irq_thread->thread);
        irq_thread->thread = NULL;
    }
}

void usb_unit_arch_join_thread(vsf_arch_irq_thread_t *irq_thread)
{
    if (irq_thread->thread != NULL) {
        usb_unit_thread_join_and_destroy((usb_unit_thread_t *)irq_thread->thread);
        irq_thread->thread = NULL;
    }
}

void usb_unit_arch_stop_all(void)
{
    usb_unit_mutex_lock(__get_reg_mtx());
    int cnt = __g_thread_cnt;
    for (int i = 0; i < cnt; i++) {
        vsf_arch_irq_thread_t *th = __g_threads[i].irq_thread;
        if (th != NULL) {
            th->stop_requested = true;
            if (th->pending_req != NULL) {
                __vsf_arch_irq_request_send(th->pending_req);
            }
        }
    }
    usb_unit_mutex_unlock(__get_reg_mtx());

    for (int i = 0; i < cnt; i++) {
        if (__g_threads[i].os_thread != NULL) {
            usb_unit_thread_join_and_destroy(__g_threads[i].os_thread);
            __g_threads[i].os_thread = NULL;
            __g_threads[i].irq_thread = NULL;
        }
    }
    usb_unit_mutex_lock(__get_reg_mtx());
    __g_thread_cnt = 0;
    usb_unit_mutex_unlock(__get_reg_mtx());
}
