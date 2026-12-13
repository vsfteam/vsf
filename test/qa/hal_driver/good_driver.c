/* Compliant HAL driver used to verify zero false positives in the VSF Clang QA gate. */
#include "selftest_stubs.h"

/* Allowed: const lookup table & peripheral instance object */
static const uint32_t k_baud_table[4] = { 100000u, 400000u, 1000000u, 4000000u };
static vsf_hw_spi_t __vsf_hw_spi0;

/* Allowed with explicit justification: shared hardware clock/DMA refcount */
static uint32_t __g_shared_clk_refcnt = 0; // vsf-qa: allow-hal-mutable-static (shared peripheral clock refcount)

/* Bounded hardware polling IS allowed inside *_fifo_* functions */
uint32_t vsf_hw_spi_fifo_read(dummy_hw_reg_t *reg, uint8_t *buf, uint32_t len)
{
    uint32_t n = 0;
    if ((reg == NULL) || (buf == NULL)) {
        return 0;
    }
    while ((n < len) && ((reg->sr & 2u) != 0u)) {
        buf[n] = (uint8_t)reg->dr;
        n++;
    }
    return n;
}

uint32_t vsf_hw_spi_fifo_write(dummy_hw_reg_t *reg, const uint8_t *buf, uint32_t len)
{
    uint32_t n = 0;
    if ((reg == NULL) || (buf == NULL)) {
        return 0;
    }
    for (uint32_t i = 0; (i < len) && ((reg->sr & 1u) != 0u); i++) {
        reg->dr = buf[i];
        n++;
    }
    return n;
}

/* Non-FIFO async request: configures hardware and returns immediately (no polling loop) */
vsf_err_t vsf_hw_spi_request_transfer(dummy_hw_reg_t *reg, uint32_t cmd)
{
    if (reg == NULL) {
        return VSF_ERR_FAIL;
    }
    __vsf_hw_spi0.state = k_baud_table[0] + __g_shared_clk_refcnt;
    reg->dr = cmd;
    return VSF_ERR_NONE;
}

/* ISR using FromISR RTOS API is allowed */
void vsf_hw_spi_irqhandler(dummy_hw_reg_t *reg, void *sem)
{
    int woken = 0;
    if (reg != NULL) {
        (void)reg->sr;
    }
    xSemaphoreGiveFromISR(sem, &woken);
}

/* Explicit justified hardware sync in non-FIFO init */
void vsf_hw_spi_init_sync(dummy_hw_reg_t *reg)
{
    if (reg == NULL) {
        return;
    }
    for (uint32_t i = 0; i < 4u; i++) { // vsf-qa: allow-non-fifo-hw-wait (2-cycle clock domain sync)
        if ((reg->sr & 4u) == 0u) {
            break;
        }
    }
}
