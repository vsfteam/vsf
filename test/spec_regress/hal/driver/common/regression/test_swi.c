#include "hal/driver/driver.h"
#include <stdio.h>
#include <string.h>

extern bool g_vsf_test_irq_disabled;

typedef int IRQn_Type;

#undef VSF_DEV_SWI_NUM
#define VSF_DEV_SWI_NUM                 2
#undef VSF_DEV_SWI_LIST
#define VSF_DEV_SWI_LIST                0, 1
#undef __VSF_HAL_SWI_NUM

static bool s_irq_enabled[2];
static bool s_irq_pending[2];
static int s_irq_prio[2];
static int s_disable_cnt[2];
static bool s_gint_masked_at_set_prio;
static bool s_nvic_masked_at_set_prio;
static bool s_gint_masked_at_disable;

static void NVIC_DisableIRQ(IRQn_Type irq)
{
    s_gint_masked_at_disable = g_vsf_test_irq_disabled;
    s_irq_enabled[irq] = false;
    s_disable_cnt[irq]++;
}

static void NVIC_SetPriority(IRQn_Type irq, uint32_t priority)
{
    s_gint_masked_at_set_prio = g_vsf_test_irq_disabled;
    s_nvic_masked_at_set_prio = !s_irq_enabled[irq];
    s_irq_prio[irq] = (int)priority;
}

static void NVIC_EnableIRQ(IRQn_Type irq)
{
    s_irq_enabled[irq] = true;
}

static void NVIC_SetPendingIRQ(IRQn_Type irq)
{
    s_irq_pending[irq] = true;
}

#include "hal/driver/common/swi/arm/vsf_swi_template.inc"

static int s_h1_calls = 0;
static int s_h2_calls = 0;
static void *s_last_param = NULL;
static int s_token1 = 1;
static int s_token2 = 2;

static void swi_handler_1(void *p)
{
    s_h1_calls++;
    s_last_param = p;
}

static void swi_handler_2(void *p)
{
    s_h2_calls++;
    s_last_param = p;
}

static int test_reload_protected(void)
{
    memset(s_irq_enabled, 0, sizeof(s_irq_enabled));
    memset(s_irq_pending, 0, sizeof(s_irq_pending));
    memset(s_disable_cnt, 0, sizeof(s_disable_cnt));
    s_h1_calls = 0;
    s_h2_calls = 0;
    s_last_param = NULL;

    if (vsf_drv_usr_swi_init(0, (vsf_arch_prio_t)1, swi_handler_1, &s_token1) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL swi_reload_protected: initial init failed\n");
        return 1;
    }

    s_disable_cnt[0] = 0;
    s_gint_masked_at_set_prio = false;
    s_nvic_masked_at_set_prio = false;

    if (vsf_drv_usr_swi_init(0, (vsf_arch_prio_t)2, swi_handler_2, &s_token2) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL swi_reload_protected: reload init failed\n");
        return 1;
    }

    if (!s_gint_masked_at_set_prio || !s_nvic_masked_at_set_prio || s_disable_cnt[0] < 1) {
        fprintf(stderr, "FAIL swi_reload_protected: gint_masked=%d nvic_masked=%d disable_cnt=%d\n",
                (int)s_gint_masked_at_set_prio, (int)s_nvic_masked_at_set_prio, s_disable_cnt[0]);
        return 1;
    }
    if (g_vsf_test_irq_disabled || !s_irq_enabled[0]) {
        fprintf(stderr, "FAIL swi_reload_protected: post-state gint_disabled=%d irq_en=%d\n",
                (int)g_vsf_test_irq_disabled, (int)s_irq_enabled[0]);
        return 1;
    }

    vsf_drv_usr_swi_trigger(0);
    SWI0_IRQHandler();
    if (s_h2_calls != 1 || s_last_param != &s_token2) {
        fprintf(stderr, "FAIL swi_reload_protected[dispatch]: h2_calls=%d param_match=%d\n",
                s_h2_calls, (int)(s_last_param == &s_token2));
        return 1;
    }

    printf("PASS swi_reload_protected\n");
    return 0;
}

static int test_disable_clears_slot(void)
{
    memset(s_irq_enabled, 0, sizeof(s_irq_enabled));
    s_h1_calls = 0;
    s_last_param = NULL;

    vsf_drv_usr_swi_init(0, (vsf_arch_prio_t)1, swi_handler_1, &s_token1);
    s_gint_masked_at_disable = false;
    vsf_drv_usr_swi_init(0, (vsf_arch_prio_t)0, NULL, NULL);

    SWI0_IRQHandler();
    if (s_irq_enabled[0] || !s_gint_masked_at_disable || s_h1_calls != 0 || g_vsf_test_irq_disabled) {
        fprintf(stderr, "FAIL swi_disable_clears_slot: irq_en=%d gint_masked=%d h1_calls=%d gint_left=%d\n",
                (int)s_irq_enabled[0], (int)s_gint_masked_at_disable, s_h1_calls, (int)g_vsf_test_irq_disabled);
        return 1;
    }

    printf("PASS swi_disable_clears_slot\n");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        return test_reload_protected() | test_disable_clears_slot();
    }
    if (strcmp(argv[1], "reload_protected") == 0) {
        return test_reload_protected();
    }
    if (strcmp(argv[1], "disable_clears_slot") == 0) {
        return test_disable_clears_slot();
    }
    fprintf(stderr, "Unknown test: %s\n", argv[1]);
    return 2;
}
