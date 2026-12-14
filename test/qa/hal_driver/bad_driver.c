/* Deliberately defective HAL driver used to verify the VSF Clang QA gate.
 * Every function below must be caught by either clang-tidy or clang-query,
 * including violations hidden behind multi-layer macros.
 */
#include "selftest_stubs.h"

/* 0. Extern prototype written directly in .c (bypasses header) */
extern void bad_private_extern_proto(int x);

/* 0b. Mutable file-scope static variable (breaks multi-instance safety) */
static volatile uint32_t g_irq_done = 0;

/* Violations hidden behind macros — regex/tree-sitter misses these, Clang AST catches them! */
#define HW_WAIT_BUSY(r)     while (((r)->sr & 1u) != 0u) {}
#define OS_SLEEP_MS(ms)     vTaskDelay(ms)
#define SPAWN_BG(fn)        xTaskCreate((fn), "bg", 512, NULL, 1, NULL)

static void bg_worker(void *arg)
{
    (void)arg;
}

/* 1. Unbounded waits (even inside fifo!) */
void bad_fifo_unbounded_reg_poll(dummy_hw_reg_t *reg)
{
    while (reg->sr & 1u) {
    }
}

void bad_fifo_macro_reg_poll(dummy_hw_reg_t *reg)
{
    HW_WAIT_BUSY(reg);
}

void bad_fifo_global_flag_poll(void)
{
    while (!g_irq_done) {
    }
}

void bad_fifo_unbounded_for_loop(dummy_hw_reg_t *reg)
{
    for (;;) {
        if (reg->sr & 2u) {
            break;
        }
    }
}

void bad_fifo_unbounded_do_while(dummy_hw_reg_t *reg)
{
    do {
    } while (reg->sr & 1u);
}

void bad_fifo_for_with_unchecked_counter(dummy_hw_reg_t *reg)
{
    for (uint32_t i = 0; reg->sr & 1u; i++) {
        (void)i;
    }
}

void bad_fifo_while_with_unchecked_body_counter(dummy_hw_reg_t *reg)
{
    uint32_t spins = 0;
    while (reg->sr & 1u) {
        spins++;
    }
    (void)spins;
}

/* 2. Bounded hardware wait in NON-fifo HAL API (forbidden even with timeout!) */
int vsf_hw_spi_request_transfer_bad(dummy_hw_reg_t *reg, uint32_t timeout)
{
    for (uint32_t i = 0; i < timeout; i++) {
        if ((reg->sr & 1u) == 0u) {
            return 0;
        }
    }
    return -1;
}

int vsf_hw_spi_init_bad_poll(dummy_hw_reg_t *reg, uint32_t limit)
{
    while ((limit-- > 0u) && ((reg->sr & 1u) != 0u)) {
    }
    return 0;
}

/* 3. VLA in HAL driver */
uint8_t bad_vla_stack_buf(uint32_t len)
{
    uint8_t tmp[len];
    tmp[0] = 1;
    return tmp[0];
}

/* 4. Non-FromISR RTOS blocking API called inside ISR */
void bad_spi_irqhandler(void *sem)
{
    xSemaphoreGive(sem);
}

/* 5. Silent stub returning VSF_ERR_NONE without assert */
vsf_err_t vsf_hw_spi_silent_stub(void)
{
    return VSF_ERR_NONE;
}

/* 6. Side effect inside VSF_HAL_ASSERT (both direct mutation and function call) */
static int helper_mutate(int *p)
{
    (*p)++;
    return *p;
}

void bad_assert_side_effect(int *p)
{
    VSF_HAL_ASSERT(helper_mutate(p) > 0);
}

/* 7. Function-local mutable static & empty conditional */
void bad_local_static_and_empty_if(int x)
{
    static int s_call_cnt = 0;
    s_call_cnt++;
    if (x > 0);
    bad_private_extern_proto(s_call_cnt);
}

/* 8. Macro-hidden forbidden calls & C semantic defects */
void bad_macro_delay(void)
{
    OS_SLEEP_MS(10);
}

void bad_macro_thread_create(void)
{
    SPAWN_BG(bg_worker);
}

void *bad_heap_alloc(void)
{
    return malloc(64);
}

void bad_stdio_printf(void)
{
    printf("debug\n");
}

uint32_t bad_null_deref(dummy_hw_reg_t *reg)
{
    if (reg == NULL) {
        return reg->sr;
    }
    return 0;
}

/* 9. Returning directly from inside vsf_protect_region skips leave()! */
int bad_protect_region_escape(dummy_hw_reg_t *reg)
{
    vsf_protect_region(&vsf_protect_region_int) {
        if (reg == NULL) {
            return -1;
        }
        reg->dr = 1u;
    }
    return 0;
}

/* 10. *_irq_clear echoing raw irq_mask instead of sampling hardware status */
uint32_t bad_hw_spi_irq_clear(dummy_hw_reg_t *reg, uint32_t irq_mask)
{
    (void)reg;
    return irq_mask;
}
