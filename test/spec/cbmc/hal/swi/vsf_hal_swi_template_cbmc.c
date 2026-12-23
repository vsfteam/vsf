/* Direct-link CBMC proof for real VSF hal/driver/common/swi/arm/vsf_swi_template.inc:
 * uses fake_nvic + preemption hook (__vsf_cbmc_swi_preempt_hook) injected
 * between handler and param writes in __vsf_drv_swi_init to prove:
 *   (a) cold-path vsf_protect_int() + NVIC_DisableIRQ prevents SWI0_IRQHandler
 *       from observing torn (handler_B, param_A) pairs;
 *   (b) handler == NULL clears both handler and param and disables IRQ. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void __vsf_cbmc_swi_preempt_hook(void);

#include "hal/driver/common/swi/arm/vsf_swi_template.inc"

typedef struct fake_nvic_t {
    bool irq_enabled;
    bool irq_pending;
    bool int_masked;
    uint8_t priority;
} fake_nvic_t;

static fake_nvic_t g_fake_nvic;
static uint32_t g_tag_a = 0x11111111u;
static uint32_t g_tag_b = 0x22222222u;
static uint32_t g_a_calls = 0u;
static uint32_t g_b_calls = 0u;

vsf_gint_state_t vsf_disable_interrupt(void)
{
    vsf_gint_state_t prev = g_fake_nvic.int_masked ? 1u : 0u;
    g_fake_nvic.int_masked = true;
    return prev;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state)
{
    vsf_gint_state_t prev = g_fake_nvic.int_masked ? 1u : 0u;
    g_fake_nvic.int_masked = (state != 0u);
    return prev;
}

void NVIC_DisableIRQ(IRQn_Type irq)
{
    (void)irq;
    g_fake_nvic.irq_enabled = false;
}

void NVIC_EnableIRQ(IRQn_Type irq)
{
    (void)irq;
    g_fake_nvic.irq_enabled = true;
}

void NVIC_SetPriority(IRQn_Type irq, uint32_t priority)
{
    (void)irq;
    g_fake_nvic.priority = (uint8_t)priority;
}

void NVIC_SetPendingIRQ(IRQn_Type irq)
{
    (void)irq;
    g_fake_nvic.irq_pending = true;
}

void __vsf_cbmc_swi_preempt_hook(void)
{
    if (!g_fake_nvic.int_masked && g_fake_nvic.irq_enabled && g_fake_nvic.irq_pending) {
        g_fake_nvic.irq_pending = false;
        SWI0_IRQHandler();
    }
}

static void handler_a(void *p)
{
    __CPROVER_assert(p == &g_tag_a, "handler_a must only observe param_a");
    g_a_calls++;
}

static void handler_b(void *p)
{
    __CPROVER_assert(p == &g_tag_b, "handler_b must never observe torn param_a");
    g_b_calls++;
}

static void verify_atomic_reload_no_torn_pair(void)
{
    __CPROVER_assert(vsf_drv_usr_swi_init(0u, vsf_arch_prio_0, handler_a, &g_tag_a) == VSF_ERR_NONE,
                     "initial swi init succeeds");
    __CPROVER_assert(g_fake_nvic.irq_enabled && !g_fake_nvic.int_masked, "irq enabled after init");

    vsf_drv_usr_swi_trigger(0u);
    __CPROVER_assert(g_fake_nvic.irq_pending, "trigger sets pending");

    /* During reload, __vsf_cbmc_swi_preempt_hook() runs right between
     * __mcu_common.swi[idx].handler = handler and .param = param.
     * With vsf_protect_int() + NVIC_DisableIRQ, preemption is masked;
     * without them, SWI0_IRQHandler fires and sees torn (handler_b, param_a). */
    __CPROVER_assert(vsf_drv_usr_swi_init(0u, vsf_arch_prio_1, handler_b, &g_tag_b) == VSF_ERR_NONE,
                     "reload swi init succeeds");
    __CPROVER_assert(__mcu_common.swi[0].handler == handler_b && __mcu_common.swi[0].param == &g_tag_b,
                     "slot 0 updated consistently to (handler_b, param_b)");
    __CPROVER_assert(g_fake_nvic.irq_enabled && !g_fake_nvic.int_masked
                     && g_fake_nvic.priority == (uint8_t)vsf_arch_prio_1,
                     "irq re-enabled at new priority and interrupt mask restored");

    /* Pending SWI fires cleanly once cold-path reload finishes. */
    __vsf_cbmc_swi_preempt_hook();
    __CPROVER_assert(g_b_calls == 1u && g_a_calls == 0u,
                     "pending SWI dispatches updated (handler_b, param_b) cleanly");
}

static void verify_null_handler_clears_slot(void)
{
    __CPROVER_assert(vsf_drv_usr_swi_init(0u, vsf_arch_prio_0, handler_a, &g_tag_a) == VSF_ERR_NONE,
                     "arm slot 0");
    __CPROVER_assert(vsf_drv_usr_swi_init(0u, vsf_arch_prio_0, NULL, NULL) == VSF_ERR_NONE,
                     "clear slot 0 with NULL handler");
    __CPROVER_assert(!g_fake_nvic.irq_enabled && !g_fake_nvic.int_masked,
                     "NULL handler disables IRQ and restores interrupt mask");
    __CPROVER_assert(__mcu_common.swi[0].handler == NULL && __mcu_common.swi[0].param == NULL,
                     "NULL handler clears both handler and param");
}

int main(void)
{
    uint8_t mode;
    __CPROVER_havoc_object(&mode);
    __CPROVER_assume(mode < 2u);

    if (mode == 0u) {
        verify_atomic_reload_no_torn_pair();
    } else {
        verify_null_handler_clears_slot();
    }
    return 0;
}
