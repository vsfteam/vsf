/* @cbmc cfg=hal unwind=2 lower_plooc=true extra_args=-std=gnu11 sources=source/hal/driver/common/usart/usart_common.c,source/hal/utilities/remap/usart/vsf_remapped_usart.c */
/* Direct-link CBMC proof for real VSF HAL remapped USART forwarding:
 *   - hal/driver/common/usart/usart_common.c
 *   - hal/utilities/remap/usart/vsf_remapped_usart.c
 *
 * Verifies:
 *   1. vsf_remapped_usart_ctrl and virtual vsf_usart_ctrl(&remapped.use_as__vsf_usart_t, ...)
 *      forward ctrl and param to remapped.target with zero self-recursion.
 *   2. Core lifecycle/IRQ/count/status APIs forward to target USART instance.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VSF_USART_CFG_FUNCTION_RENAME          DISABLED
#define VSF_REMAPPED_USART_CFG_FUNCTION_RENAME DISABLED
#define __VSF_REMAPPED_USART_CLASS_IMPLEMENT
#include "hal/vsf_hal.h"
#include "hal/utilities/remap/usart/vsf_remapped_usart.h"

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static uint32_t __nondet_u32(void)
{
    uint32_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static uint32_t s_ctrl_calls = 0u;
static vsf_usart_t *s_ctrl_target = NULL;
static vsf_usart_ctrl_t s_last_ctrl = (vsf_usart_ctrl_t)0;
static void *s_last_param = NULL;
static vsf_err_t s_ctrl_ret = VSF_ERR_NONE;

static uint32_t s_init_calls = 0u;
static uint32_t s_enable_calls = 0u;
static uint32_t s_irq_enable_calls = 0u;
static vsf_usart_irq_mask_t s_last_irq_mask = (vsf_usart_irq_mask_t)0;
static uint32_t s_rx_count_calls = 0u;
static int_fast32_t s_rx_count_ret = 0;

static vsf_err_t __target_init(vsf_usart_t *usart_ptr, vsf_usart_cfg_t *cfg_ptr)
{
    (void)usart_ptr;
    (void)cfg_ptr;
    s_init_calls++;
    return VSF_ERR_NONE;
}

static fsm_rt_t __target_enable(vsf_usart_t *usart_ptr)
{
    (void)usart_ptr;
    s_enable_calls++;
    return fsm_rt_cpl;
}

static void __target_irq_enable(vsf_usart_t *usart_ptr, vsf_usart_irq_mask_t irq_mask)
{
    (void)usart_ptr;
    s_irq_enable_calls++;
    s_last_irq_mask = irq_mask;
}

static int_fast32_t __target_get_rx_count(vsf_usart_t *usart_ptr)
{
    (void)usart_ptr;
    s_rx_count_calls++;
    return s_rx_count_ret;
}

static vsf_err_t __target_ctrl(vsf_usart_t *usart_ptr, vsf_usart_ctrl_t ctrl, void *param)
{
    s_ctrl_calls++;
    s_ctrl_target = usart_ptr;
    s_last_ctrl = ctrl;
    s_last_param = param;
    return s_ctrl_ret;
}

static const vsf_usart_op_t __target_op = {
    .init         = __target_init,
    .enable       = __target_enable,
    .irq_enable   = __target_irq_enable,
    .get_rx_count = __target_get_rx_count,
    .ctrl         = __target_ctrl,
};

static void __verify_ctrl_forwarding(vsf_remapped_usart_t *remapped, vsf_usart_t *target)
{
    uint32_t param_a = __nondet_u32();
    uint32_t param_b = __nondet_u32();
    vsf_usart_ctrl_t ctrl_a = (vsf_usart_ctrl_t)__nondet_u8();
    vsf_usart_ctrl_t ctrl_b = (vsf_usart_ctrl_t)__nondet_u8();
    s_ctrl_ret = ((__nondet_u8() & 1u) != 0u) ? VSF_ERR_NONE : VSF_ERR_FAIL;

    vsf_err_t r1 = vsf_remapped_usart_ctrl(remapped, ctrl_a, &param_a);
    __CPROVER_assert(r1 == s_ctrl_ret, "direct remapped ctrl returns target status");
    __CPROVER_assert(s_ctrl_calls == 1u, "direct remapped ctrl invokes target once");
    __CPROVER_assert(s_ctrl_target == target, "direct remapped ctrl forwards target pointer");
    __CPROVER_assert(s_last_ctrl == ctrl_a && s_last_param == &param_a, "direct remapped ctrl forwards args");

    vsf_err_t r2 = vsf_usart_ctrl(&remapped->use_as__vsf_usart_t, ctrl_b, &param_b);
    __CPROVER_assert(r2 == s_ctrl_ret, "vtable ctrl returns target status");
    __CPROVER_assert(s_ctrl_calls == 2u, "vtable ctrl forwards without self-recursion");
    __CPROVER_assert(s_ctrl_target == target, "vtable ctrl forwards target pointer");
    __CPROVER_assert(s_last_ctrl == ctrl_b && s_last_param == &param_b, "vtable ctrl forwards args");
}

int main(void)
{
    vsf_usart_t target = {
        .op = &__target_op,
    };
    vsf_remapped_usart_t remapped = {
        .use_as__vsf_usart_t = { .op = &vsf_remapped_usart_op },
        .target = &target,
    };

    __verify_ctrl_forwarding(&remapped, &target);

    vsf_usart_cfg_t cfg = { 0 };
    __CPROVER_assert(vsf_usart_init(&remapped.use_as__vsf_usart_t, &cfg) == VSF_ERR_NONE, "init forwarded");
    __CPROVER_assert(s_init_calls == 1u, "init called once on target");
    __CPROVER_assert(vsf_usart_enable(&remapped.use_as__vsf_usart_t) == fsm_rt_cpl, "enable forwarded");
    __CPROVER_assert(s_enable_calls == 1u, "enable called once on target");

    vsf_usart_irq_mask_t mask = (vsf_usart_irq_mask_t)__nondet_u8();
    vsf_usart_irq_enable(&remapped.use_as__vsf_usart_t, mask);
    __CPROVER_assert(s_irq_enable_calls == 1u && s_last_irq_mask == mask, "irq_enable forwarded");

    s_rx_count_ret = (int_fast32_t)__nondet_u8();
    __CPROVER_assert(vsf_usart_get_rx_count(&remapped.use_as__vsf_usart_t) == s_rx_count_ret, "rx_count forwarded");
    __CPROVER_assert(s_rx_count_calls == 1u, "rx_count called once on target");

    return 0;
}
