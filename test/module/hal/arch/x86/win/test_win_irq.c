#include "hal/arch/vsf_arch_abstraction.h"
#include "hal/arch/__vsf_arch_interface.h"

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct win_irq_test_t {
    unsigned calls;
#if VSF_ARCH_CFG_FIBER_CPU == ENABLED
    DWORD cpu_id;
    vsf_arch_irq_thread_t worker;
    vsf_arch_irq_request_t request;
    HANDLE waiting;
    HANDLE carrier;
#endif
} win_irq_test_t;

void win_arch_test_failure(const char *condition, const char *file, int line)
{
    fprintf(stderr, "%s:%d: %s\n", file, line, condition);
    exit(1);
}

#if VSF_ARCH_CFG_FIBER_CPU == ENABLED
static DWORD WINAPI trigger_from_thread(void *arg)
{
    win_irq_test_t *test = arg;
    VSF_ASSERT(WaitForSingleObject(test->waiting, 5000) == WAIT_OBJECT_0);
    vsf_swi_trigger(1);
    return 0;
}

static void worker_entry(void *arg)
{
    vsf_arch_irq_thread_t *irq = arg;
    win_irq_test_t *test = vsf_container_of(irq, win_irq_test_t, worker);
    DWORD background_id = GetCurrentThreadId();
    VSF_ASSERT(background_id != test->cpu_id);
    VSF_ASSERT(__vsf_arch_irq_get_cur() == irq);
    VSF_ASSERT(DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(),
                               &test->carrier, SYNCHRONIZE, FALSE, 0));
    __vsf_arch_irq_start(irq);
    VSF_ASSERT(GetCurrentThreadId() == test->cpu_id && __vsf_arch_irq_get_cur() == irq);
    SetEvent(test->waiting);
    __vsf_arch_irq_request_pend(&test->request);
    VSF_ASSERT(__vsf_arch_irq_get_cur() == irq);
    __vsf_arch_irq_end(irq, false);
    VSF_ASSERT(GetCurrentThreadId() == background_id);
    __vsf_arch_irq_fini(irq);
}
#endif

static void high(void *arg)
{
    win_irq_test_t *test = arg;
#if VSF_ARCH_CFG_FIBER_CPU == ENABLED
    VSF_ASSERT(GetCurrentThreadId() == test->cpu_id);
#endif
    VSF_ASSERT(vsf_get_interrupt());
    test->calls++;
}

#if VSF_ARCH_CFG_FIBER_CPU == ENABLED
static void wake_worker(void *arg)
{
    win_irq_test_t *test = arg;
    high(test);
    __vsf_arch_irq_request_send(&test->request);
}
#endif

int main(void)
{
    win_irq_test_t test = { 0 };
    VSF_ASSERT(vsf_arch_low_level_init());
#if VSF_ARCH_CFG_FIBER_CPU == ENABLED
    test.cpu_id = GetCurrentThreadId();
#endif
    VSF_ASSERT(vsf_swi_init(1, vsf_arch_prio_2, high, &test) == VSF_ERR_NONE);
    vsf_swi_trigger(1);
    VSF_ASSERT(test.calls == 1);
#if VSF_ARCH_CFG_FIBER_CPU == ENABLED
    vsf_disable_interrupt();
    vsf_swi_trigger(1);
    vsf_swi_trigger(1);
    VSF_ASSERT(test.calls == 1);
    vsf_enable_interrupt();
    VSF_ASSERT(test.calls == 2);

    vsf_arch_prio_t saved = vsf_set_base_priority(vsf_arch_prio_2);
    vsf_swi_trigger(1);
    VSF_ASSERT(test.calls == 2);
    vsf_set_base_priority(saved);
    VSF_ASSERT(test.calls == 3);

    test.waiting = CreateEvent(NULL, FALSE, FALSE, NULL);
    VSF_ASSERT(test.waiting != NULL);
    __vsf_arch_irq_request_init(&test.request);
    VSF_ASSERT(vsf_swi_init(1, vsf_arch_prio_2, wake_worker, &test) == VSF_ERR_NONE);
    DWORD before, after;
    VSF_ASSERT(GetProcessHandleCount(GetCurrentProcess(), &before));
    for (unsigned i = 0; i < 64; ++i) {
        HANDLE sender = CreateThread(NULL, 0, trigger_from_thread, &test, 0, NULL);
        VSF_ASSERT(sender != NULL);
        __vsf_arch_irq_init(&test.worker, "worker", worker_entry, vsf_arch_prio_1);
        vsf_arch_sleep(0);
        VSF_ASSERT(WaitForSingleObject(test.carrier, 5000) == WAIT_OBJECT_0);
        VSF_ASSERT(WaitForSingleObject(sender, 5000) == WAIT_OBJECT_0);
        CloseHandle(test.carrier);
        CloseHandle(sender);
        VSF_ASSERT(test.calls == i + 4);
    }
    VSF_ASSERT(GetProcessHandleCount(GetCurrentProcess(), &after) && after == before);
    __vsf_arch_irq_request_fini(&test.request);
    CloseHandle(test.waiting);
#endif
    return 0;
}
