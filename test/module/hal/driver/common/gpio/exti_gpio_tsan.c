#include "hal/driver/driver.h"
#include "hal/driver/common/gpio/exti_gpio.h"
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <pthread.h>
#endif

#define PIN_COUNT 4
#define ITERS     50000

typedef struct mock_hw_gpio_t {
    vsf_gpio_t use_as__vsf_gpio_t;
    vsf_gpio_exti_irq_cfg_t exti_cfg;
} mock_hw_gpio_t;

static vsf_err_t hw_exti_irq_config(vsf_gpio_t *p, vsf_gpio_exti_irq_cfg_t *cfg)
{
    ((mock_hw_gpio_t *)p)->exti_cfg = *cfg;
    return VSF_ERR_NONE;
}

static vsf_gpio_capability_t hw_capability(vsf_gpio_t *p)
{
    (void)p;
    vsf_gpio_capability_t c = { 0 };
    c.pin_count = PIN_COUNT;
    c.pin_mask = (1u << PIN_COUNT) - 1u;
    return c;
}

static const vsf_gpio_op_t s_hw_op = {
    .exti_irq_config = hw_exti_irq_config,
    .capability = hw_capability,
};

typedef struct slot_t {
    int gen;
} slot_t;

static slot_t s_slots[2] = { { 0 }, { 1 } };
static atomic_int s_torn = 0;
static atomic_int s_hits = 0;
static atomic_bool s_stop = false;

static void handler_gen0(void *target, vsf_gpio_t *gpio, vsf_gpio_pin_mask_t mask)
{
    (void)gpio; (void)mask;
    if (((slot_t *)target)->gen != 0) {
        atomic_fetch_add(&s_torn, 1);
    }
    atomic_fetch_add(&s_hits, 1);
}

static void handler_gen1(void *target, vsf_gpio_t *gpio, vsf_gpio_pin_mask_t mask)
{
    (void)gpio; (void)mask;
    if (((slot_t *)target)->gen != 1) {
        atomic_fetch_add(&s_torn, 1);
    }
    atomic_fetch_add(&s_hits, 1);
}

static mock_hw_gpio_t s_hw;
static vsf_gpio_irq_distributor_irq_t s_irqs[PIN_COUNT];
static vsf_exti_gpio_t s_exti;

static atomic_bool s_started = false;

#if defined(_WIN32)
static DWORD WINAPI isr_thread(LPVOID arg)
#else
static void *isr_thread(void *arg)
#endif
{
    (void)arg;
    atomic_store(&s_started, true);
    while (!atomic_load(&s_stop)) {
        if (s_hw.exti_cfg.handler_fn != NULL) {
            s_hw.exti_cfg.handler_fn(s_hw.exti_cfg.target_ptr, &s_hw.use_as__vsf_gpio_t, 0x0Fu);
        }
    }
    return 0;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    memset(&s_hw, 0, sizeof(s_hw));
    memset(s_irqs, 0, sizeof(s_irqs));
    memset(&s_exti, 0, sizeof(s_exti));

    s_hw.use_as__vsf_gpio_t.op = &s_hw_op;
    s_exti.use_as__vsf_gpio_t.op = &vsf_exti_gpio_op;
    s_exti.distributor.gpio = &s_hw.use_as__vsf_gpio_t;
    s_exti.distributor.prio = vsf_arch_prio_invalid;
    s_exti.distributor.exti_irq = s_irqs;

    /* Initial registration before spawning ISR thread */
    vsf_gpio_exti_irq_cfg_t init_cfg = {
        .handler_fn = handler_gen0,
        .target_ptr = &s_slots[0],
        .prio = vsf_arch_prio_0,
    };
    if (vsf_gpio_irq_distributor_pin_config(&s_exti.distributor, 0x0Fu, &init_cfg) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL initial exti config\n");
        return 1;
    }

#if defined(_WIN32)
    HANDLE th = CreateThread(NULL, 0, isr_thread, NULL, 0, NULL);
#else
    pthread_t th;
    pthread_create(&th, NULL, isr_thread, NULL);
#endif

    while (!atomic_load(&s_started)) { }

    for (int i = 0; i < ITERS; i++) {
        int g = i & 1;
        vsf_gpio_exti_irq_cfg_t cfg = {
            .handler_fn = g ? handler_gen1 : handler_gen0,
            .target_ptr = &s_slots[g],
            .prio = vsf_arch_prio_0,
        };
        vsf_gpio_irq_distributor_pin_config(&s_exti.distributor, (vsf_gpio_pin_mask_t)(1u << (i & 3)), &cfg);
    }

    atomic_store(&s_stop, true);
#if defined(_WIN32)
    WaitForSingleObject(th, INFINITE);
    CloseHandle(th);
#else
    pthread_join(th, NULL);
#endif

    int torn = atomic_load(&s_torn);
    int hits = atomic_load(&s_hits);
    if (torn != 0) {
        fprintf(stderr, "FAIL exti_gpio_tsan: torn=%d hits=%d\n", torn, hits);
        return 1;
    }
    printf("PASS exti_gpio_tsan: iters=%d isr_hits=%d torn=0\n", ITERS, hits);
    return 0;
}
