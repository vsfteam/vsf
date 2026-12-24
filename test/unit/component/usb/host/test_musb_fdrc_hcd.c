/*****************************************************************************
 *   Copyright(C)2009-2026 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
 *  You may obtain a copy of the License at                                  *
 *                                                                           *
 *     http://www.apache.org/licenses/LICENSE-2.0                            *
 *                                                                           *
 *  Unless required by applicable law or agreed to in writing, software      *
 *  distributed under the License is distributed on an "AS IS" BASIS,        *
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. *
 *  See the License for the specific language governing permissions and      *
 *  limitations under the License.                                           *
 *                                                                           *
 ****************************************************************************/

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT_HCD__
#define __VSF_USBH_CLASS_IMPLEMENT_HUB__

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "component/usb/host/vsf_usbh.h"
#include "component/usb/driver/otg/musb/fdrc/vsf_musb_fdrc_hcd.h"
#include "component/usb/driver/otg/musb/fdrc/__vsf_musb_fdrc_common.h"
#include "component/test/vsf_test/vsf_test.h"

enum {
    UNIT_MUSB_EVT_CONN  = VSF_EVT_USER + 0x000,
    UNIT_MUSB_EVT_RESET = VSF_EVT_USER + 0x200,
};

typedef struct unit_musb_env_t {
    vk_musb_fdrc_common_reg_t       common_reg;
    vk_musb_fdrc_ep_reg_t           ep_regs[4];
    vk_musb_fdrc_fifo_reg_t         fifo_reg;
    vk_musb_fdrc_epn_dynfifo_reg_t  dynfifo_reg;

    vsf_teda_t                     *hcd_teda;
    usb_ip_irqhandler_t             irqhandler;
    void                           *irqparam;

    vk_usbh_dev_t                   fake_dev;
    vk_usbh_dev_t                  *attached_dev;
    vk_usbh_dev_t                  *last_disconnected_dev;

    uint32_t                        timer_set_cnt;
    vsf_systimer_tick_t             last_timer_tick;
    uint32_t                        timer_cancel_cnt;
    uint32_t                        new_dev_cnt;
    enum usb_device_speed_t         last_new_speed;
    uint32_t                        disconn_cnt;
    uint32_t                        post_evt_cnt;
    vsf_evt_t                       last_posted_evt;

    bool                            allow_assert;
    uint32_t                        assert_fail_cnt;
} unit_musb_env_t;

static unit_musb_env_t g_env;

void vsf_musb_hcd_unit_assert_fail(const char *expr, const char *file, int line)
{
    if (g_env.allow_assert) {
        g_env.assert_fail_cnt++;
        return;
    }
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    fflush(stderr);
    _Exit(1);
}

void *vsf_musb_hcd_unit_malloc(uint_fast32_t size)
{
    return calloc(1u, (size_t)size);
}

void *vsf_musb_hcd_unit_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    return calloc(1u, (size_t)size);
}

void vsf_musb_hcd_unit_free(void *buffer)
{
    free(buffer);
}

vsf_gint_state_t vsf_disable_interrupt(void) { return 0u; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state) { return state; }
vsf_sched_lock_status_t vsf_forced_sched_lock(void) { return 0u; }
void vsf_forced_sched_unlock(vsf_sched_lock_status_t state) { (void)state; }

int_fast8_t __vsf_arch_ffs(uintalu_t a)
{
    for (int_fast8_t i = 0; i < (int_fast8_t)(sizeof(uintalu_t) * 8u); i++) {
        if ((a & ((uintalu_t)1u << i)) != 0u) {
            return i;
        }
    }
    return -1;
}

int_fast8_t __vsf_arch_ffz(uintalu_t a) { return __vsf_arch_ffs(~a); }

int_fast8_t vsf_ffz32(uint_fast32_t value)
{
    for (int_fast8_t i = 0; i < 32; i++) {
        if ((value & ((uint_fast32_t)1u << i)) == 0u) {
            return i;
        }
    }
    return -1;
}

int_fast8_t vsf_ffs32(uint_fast32_t value)
{
    for (int_fast8_t i = 0; i < 32; i++) {
        if ((value & ((uint_fast32_t)1u << i)) != 0u) {
            return i;
        }
    }
    return -1;
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (vsf_systimer_tick_t)time_ms;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *pthis, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)priority;
    (void)feature;
    g_env.hcd_teda = vsf_container_of(pthis, vsf_teda_t, use_as__vsf_eda_t);
    return VSF_ERR_NONE;
}

vsf_err_t vsf_teda_set_timer(vsf_systimer_tick_t tick)
{
    g_env.timer_set_cnt++;
    g_env.last_timer_tick = tick;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_teda_cancel_timer(vsf_teda_t *this_ptr)
{
    (void)this_ptr;
    g_env.timer_cancel_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_teda_cancel_timer(void)
{
    g_env.timer_cancel_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt)
{
    (void)this_ptr;
    g_env.post_evt_cnt++;
    g_env.last_posted_evt = evt;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_msg(vsf_eda_t *this_ptr, void *msg)
{
    (void)this_ptr;
    (void)msg;
    return VSF_ERR_NONE;
}

void *vsf_eda_get_cur_msg(void) { return NULL; }
void vk_usbh_hcd_urb_free_buffer(vk_usbh_hcd_urb_t *urb) { (void)urb; }
void vk_usbh_hcd_urb_complete(vk_usbh_hcd_urb_t *urb) { (void)urb; }

vk_usbh_dev_t *vk_usbh_new_device(vk_usbh_t *usbh, enum usb_device_speed_t speed,
                                  vk_usbh_dev_t *dev_hub, uint_fast8_t idx)
{
    (void)usbh;
    (void)dev_hub;
    (void)idx;
    g_env.new_dev_cnt++;
    g_env.last_new_speed = speed;
    g_env.attached_dev = &g_env.fake_dev;
    return &g_env.fake_dev;
}

void vk_usbh_disconnect_device(vk_usbh_t *usbh, vk_usbh_dev_t *dev)
{
    (void)usbh;
    g_env.disconn_cnt++;
    g_env.last_disconnected_dev = dev;
    g_env.attached_dev = NULL;
}

static vsf_err_t __mock_ip_init(usb_hc_ip_cfg_t *cfg)
{
    g_env.irqhandler = cfg->irqhandler;
    g_env.irqparam = cfg->param;
    return VSF_ERR_NONE;
}

static void __mock_ip_irq_noop(void) {}

static void __mock_ip_get_info(usb_hc_ip_info_t *info)
{
    vk_musb_fdrc_hc_ip_info_t *minfo = (vk_musb_fdrc_hc_ip_info_t *)info;
    memset(minfo, 0, sizeof(*minfo));
    minfo->ep_num = 4u;
    minfo->Common = &g_env.common_reg;
    minfo->EP = g_env.ep_regs;
    minfo->FIFO = &g_env.fifo_reg;
    minfo->DynFIFO = &g_env.dynfifo_reg;
}

static const i_usb_hc_ip_t __mock_hc_ip = {
    .Init       = __mock_ip_init,
    .GetInfo    = __mock_ip_get_info,
    .IrqEnable  = __mock_ip_irq_noop,
    .IrqDisable = __mock_ip_irq_noop,
    .Irq        = __mock_ip_irq_noop,
};

static void __setup_hcd(vk_usbh_hcd_t *hcd, vk_musb_fdrc_hcd_param_t *param)
{
    memset(&g_env, 0, sizeof(g_env));
    memset(hcd, 0, sizeof(*hcd));
    memset(param, 0, sizeof(*param));
    param->op = &__mock_hc_ip;
    hcd->drv = &vk_musb_fdrc_hcd_drv;
    hcd->param = param;
}

static void __init_to_wait_connect(vk_usbh_hcd_t *hcd, vk_musb_fdrc_hcd_param_t *param, vsf_eda_t *eda)
{
    __setup_hcd(hcd, param);
    vsf_err_t err = vk_musb_fdrc_hcd_drv.init_evthandler(eda, VSF_EVT_INIT, hcd);
    if (err == VSF_ERR_NOT_READY) {
        g_env.common_reg.DevCtl |= MUSB_DEVCTL_HOSTMODE;
        err = vk_musb_fdrc_hcd_drv.init_evthandler(eda, VSF_EVT_TIMER, hcd);
    }
    (void)err;
}

static void __case_init_timer_null_guard(vsf_test_ctx_t *runner)
{
    vk_usbh_hcd_t hcd;
    vk_musb_fdrc_hcd_param_t param;
    vsf_eda_t eda = { 0 };

    __setup_hcd(&hcd, &param);
    g_env.allow_assert = true;
    vsf_err_t err = vk_musb_fdrc_hcd_drv.init_evthandler(&eda, VSF_EVT_TIMER, &hcd);
    g_env.allow_assert = false;

    VSF_TEST_ASSERT_EQ_CTX(runner, err, VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_env.assert_fail_cnt, 1u);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_env.timer_set_cnt, 0u);
    VSF_TEST_ASSERT_CTX(runner, hcd.priv == NULL);
}

static void __case_reset_timeout_disconnects_and_rearms(vsf_test_ctx_t *runner)
{
    vk_usbh_hcd_t hcd;
    vk_musb_fdrc_hcd_param_t param;
    vsf_eda_t eda = { 0 };

    __init_to_wait_connect(&hcd, &param, &eda);
    VSF_TEST_ASSERT_CTX(runner, hcd.priv != NULL && g_env.hcd_teda != NULL);
    vsf_eda_t *teda_eda = &g_env.hcd_teda->use_as__vsf_eda_t;

    /* First attach a full-speed device so musb->dev becomes non-NULL */
    g_env.common_reg.IntrUSB = MUSB_INTRUSB_CONN;
    g_env.irqhandler(g_env.irqparam);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_env.last_posted_evt, UNIT_MUSB_EVT_CONN);

    teda_eda->fn.evthandler(teda_eda, UNIT_MUSB_EVT_CONN);
    VSF_TEST_ASSERT_CTX(runner, (g_env.common_reg.Power & MUSB_POWER_RESET) != 0u);

    g_env.common_reg.DevCtl = MUSB_DEVCTL_HOSTMODE | MUSB_DEVCTL_FSDEV;
    teda_eda->fn.evthandler(teda_eda, VSF_EVT_TIMER);
    teda_eda->fn.evthandler(teda_eda, VSF_EVT_TIMER);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_env.new_dev_cnt, 1u);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_env.common_reg.IntrUSBE, MUSB_INTRUSBE_DISCON);

    /* Now reset when device stops responding (neither LSDEV nor FSDEV) */
    g_env.common_reg.FAddr = 5u;
    g_env.common_reg.DevCtl = MUSB_DEVCTL_HOSTMODE;
    VSF_TEST_ASSERT_ERR_NONE_CTX(runner, vk_musb_fdrc_hcd_drv.reset_dev(&hcd, NULL));
    teda_eda->fn.evthandler(teda_eda, UNIT_MUSB_EVT_RESET);
    teda_eda->fn.evthandler(teda_eda, VSF_EVT_TIMER);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_env.common_reg.Power & MUSB_POWER_RESET, 0u);

    uint32_t timers_before = g_env.timer_set_cnt;
    for (uint32_t i = 0u; i < 10u; i++) {
        teda_eda->fn.evthandler(teda_eda, VSF_EVT_TIMER);
        VSF_TEST_ASSERT_EQ_CTX(runner, g_env.timer_set_cnt, timers_before + i + 1u);
        VSF_TEST_ASSERT_EQ_CTX(runner, g_env.disconn_cnt, 0u);
    }

    /* Retry budget exhausted: clean disconnect + wait_connect + CONN IRQ re-arm */
    uint32_t timers_at_limit = g_env.timer_set_cnt;
    teda_eda->fn.evthandler(teda_eda, VSF_EVT_TIMER);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_env.timer_set_cnt, timers_at_limit);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_env.disconn_cnt, 1u);
    VSF_TEST_ASSERT_CTX(runner, g_env.last_disconnected_dev == &g_env.fake_dev);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_env.common_reg.FAddr, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_env.common_reg.IntrUSBE, MUSB_INTRUSBE_CONN);
    VSF_TEST_ASSERT_CTX(runner, vk_musb_fdrc_hcd_drv.is_dev_reset(&hcd, NULL));

    /* Subsequent connect re-enumerates cleanly */
    teda_eda->fn.evthandler(teda_eda, UNIT_MUSB_EVT_CONN);
    g_env.common_reg.DevCtl = MUSB_DEVCTL_HOSTMODE | MUSB_DEVCTL_LSDEV;
    teda_eda->fn.evthandler(teda_eda, VSF_EVT_TIMER);
    teda_eda->fn.evthandler(teda_eda, VSF_EVT_TIMER);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_env.new_dev_cnt, 2u);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_env.last_new_speed, USB_SPEED_LOW);
    VSF_TEST_ASSERT_CTX(runner, !vk_musb_fdrc_hcd_drv.is_dev_reset(&hcd, NULL));
    vsf_musb_hcd_unit_free(hcd.priv);
}

static void __case_reset_delayed_attach_before_limit(vsf_test_ctx_t *runner)
{
    vk_usbh_hcd_t hcd;
    vk_musb_fdrc_hcd_param_t param;
    vsf_eda_t eda = { 0 };

    __init_to_wait_connect(&hcd, &param, &eda);
    vsf_eda_t *teda_eda = &g_env.hcd_teda->use_as__vsf_eda_t;

    teda_eda->fn.evthandler(teda_eda, UNIT_MUSB_EVT_CONN);
    teda_eda->fn.evthandler(teda_eda, VSF_EVT_TIMER);
    for (uint32_t i = 0u; i < 3u; i++) {
        teda_eda->fn.evthandler(teda_eda, VSF_EVT_TIMER);
    }
    VSF_TEST_ASSERT_EQ_CTX(runner, g_env.new_dev_cnt, 0u);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_env.disconn_cnt, 0u);

    g_env.common_reg.DevCtl = MUSB_DEVCTL_HOSTMODE | MUSB_DEVCTL_FSDEV;
    teda_eda->fn.evthandler(teda_eda, VSF_EVT_TIMER);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_env.new_dev_cnt, 1u);
    VSF_TEST_ASSERT_EQ_CTX(runner, g_env.last_new_speed, USB_SPEED_FULL);
    VSF_TEST_ASSERT_CTX(runner, !vk_musb_fdrc_hcd_drv.is_dev_reset(&hcd, NULL));
    vsf_musb_hcd_unit_free(hcd.priv);
}

static void __vsf_test_musb_fdrc_hcd_run(vsf_test_ctx_t *runner, uint16_t case_idx,
                                         const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        __case_init_timer_null_guard(runner);
    } else if (case_idx == 1u) {
        __case_reset_timeout_disconnects_and_rearms(runner);
    } else if (case_idx == 2u) {
        __case_reset_delayed_attach_before_limit(runner);
    } else {
        VSF_TEST_SKIP_CTX(runner, "invalid_case");
    }
}

const vsf_test_suite_t vsf_test_musb_fdrc_hcd_unit = {
    .name       = "musb_fdrc_hcd_unit",
    .tags       = "unit,usb,usbh,musb",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 3u,
    .run_fn     = __vsf_test_musb_fdrc_hcd_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_musb_fdrc_hcd_unit);
