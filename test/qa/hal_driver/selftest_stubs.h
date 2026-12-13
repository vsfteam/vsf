/* Shared declarations for HAL driver QA self-tests (in header, not extern-in-.c). */
#ifndef VSF_QA_HAL_SELFTEST_STUBS_H
#define VSF_QA_HAL_SELFTEST_STUBS_H

#include <stddef.h>
#include <stdint.h>

typedef enum {
    VSF_ERR_NONE = 0,
    VSF_ERR_NOT_SUPPORT = -1,
    VSF_ERR_FAIL = -2,
} vsf_err_t;

typedef struct {
    volatile uint32_t sr;
    volatile uint32_t dr;
} dummy_hw_reg_t;

typedef struct vsf_hw_spi_t {
    dummy_hw_reg_t *reg;
    uint32_t state;
} vsf_hw_spi_t;

extern void vTaskDelay(uint32_t ticks);
extern int xTaskCreate(void (*fn)(void *), const char *name, uint32_t stack, void *arg, int prio, void **handle);
extern void xSemaphoreGive(void *sem);
extern void xSemaphoreGiveFromISR(void *sem, int *woken);
extern void *malloc(size_t size);
extern int printf(const char *fmt, ...);
extern void __assert_trap(void);

typedef struct {
    int (*enter)(void);
    void (*leave)(int state);
} vsf_protect_region_t;

#define vsf_protect_region(__region)                                            \
    for (int __status = (__region)->enter(), __once = 1; __once; (__region)->leave(__status), __once = 0)

extern const vsf_protect_region_t vsf_protect_region_int;

#define VSF_HAL_ASSERT(cond)    do { if (!(cond)) { __assert_trap(); } } while (0)

#endif
