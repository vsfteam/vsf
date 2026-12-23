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
#define __VSF_USBH_CLASS_IMPLEMENT
#define __VSF_USBH_CLASS_IMPLEMENT_HUB__

#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "component/usb/host/vsf_usbh.h"

/*============================ TYPES =========================================*/

typedef struct {
    vsf_eda_t *cur_eda;
    vsf_eda_t *last_teda;
    void *cur_msg;

    bool fail_next_teda_init;
    bool auto_dispatch_init;

    uint32_t teda_init_cnt;
    uint32_t eda_fini_cnt;
    uint32_t cancel_timer_cnt;
    uint32_t post_evt_cnt;
    vsf_evt_t last_posted_evt;

    uint32_t int_lock_depth;

    uint32_t alloc_cnt;
    uint32_t free_cnt;

    /* Mock HCD state */
    bool hcd_init_pending;
    bool fail_hcd_fini;
    uint32_t hcd_init_cb_cnt;
    uint32_t hcd_fini_cnt;
    uint32_t hcd_alloc_dev_cnt;
    uint32_t hcd_free_dev_cnt;
    uint32_t hcd_alloc_urb_cnt;
    uint32_t hcd_free_urb_cnt;
    uint32_t hcd_submit_urb_cnt;
} usbh_core_env_t;

/*============================ LOCAL VARIABLES ===============================*/

static usbh_core_env_t __g_env;
static bool __g_catch_assert = false;
static bool __g_assert_hit = false;
static jmp_buf __g_assert_jmp;

/*============================ IMPLEMENTATION ================================*/

void vsf_usbh_unit_assert_fail(const char *expr, const char *file, int line)
{
    if (__g_catch_assert) {
        __g_assert_hit = true;
        longjmp(__g_assert_jmp, 1);
    }
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    fflush(stderr);
    _Exit(1);
}

static void __check_true(bool cond, const char *msg, int line)
{
    if (!cond) {
        fprintf(stderr, "FAIL at line %d: %s\n", line, msg);
        fflush(stderr);
        _Exit(1);
    }
}

#define CHECK(cond) __check_true((cond), #cond, __LINE__)

static bool __expect_assert_fired(void (*fn)(void *), void *ctx)
{
    __g_catch_assert = true;
    __g_assert_hit = false;
    if (setjmp(__g_assert_jmp) == 0) {
        fn(ctx);
    }
    __g_catch_assert = false;
    return __g_assert_hit;
}

static void __env_reset(void)
{
    memset(&__g_env, 0, sizeof(__g_env));
}

void *vsf_usbh_unit_malloc(uint_fast32_t size)
{
    __g_env.alloc_cnt++;
    return calloc(1, (size_t)size);
}

void *vsf_usbh_unit_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    __g_env.alloc_cnt++;
    return calloc(1, (size_t)size);
}

void vsf_usbh_unit_free(void *buffer)
{
    if (buffer != NULL) {
        __g_env.free_cnt++;
        free(buffer);
    }
}

int_fast8_t __vsf_arch_ffs(uintalu_t a)
{
    if (0 == a) {
        return -1;
    }
    int_fast8_t idx = 0;
    while ((a & 1u) == 0u) {
        a >>= 1;
        idx++;
    }
    return idx;
}

int_fast8_t __vsf_arch_ffz(uintalu_t a)
{
    return __vsf_arch_ffs(~a);
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return (vsf_gint_state_t)__g_env.int_lock_depth++;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    CHECK(__g_env.int_lock_depth == ((uint32_t)level + 1u));
    __g_env.int_lock_depth = (uint32_t)level;
    return level;
}

vsf_eda_t *vsf_eda_get_cur(void)
{
    return __g_env.cur_eda;
}

void *vsf_eda_get_cur_msg(void)
{
    return __g_env.cur_msg;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *pthis, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)priority;
    (void)feature;
    if (__g_env.fail_next_teda_init) {
        __g_env.fail_next_teda_init = false;
        return VSF_ERR_NOT_ENOUGH_RESOURCES;
    }
    __g_env.last_teda = pthis;
    __g_env.teda_init_cnt++;
    if (__g_env.auto_dispatch_init && (pthis != NULL) && (pthis->fn.evthandler != NULL)) {
        vsf_eda_t *prev = __g_env.cur_eda;
        __g_env.cur_eda = pthis;
        pthis->fn.evthandler(pthis, VSF_EVT_INIT);
        __g_env.cur_eda = prev;
    }
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_fini(vsf_eda_t *pthis)
{
    (void)pthis;
    __g_env.eda_fini_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *pthis, vsf_evt_t evt)
{
    (void)pthis;
    __g_env.post_evt_cnt++;
    __g_env.last_posted_evt = evt;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_msg(vsf_eda_t *pthis, void *msg)
{
    (void)pthis;
    (void)msg;
    return VSF_ERR_NONE;
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (vsf_systimer_tick_t)time_ms;
}

vsf_err_t vsf_teda_set_timer(vsf_systimer_tick_t tick)
{
    (void)tick;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_teda_set_timer_ex(vsf_teda_t *pthis, vsf_systimer_tick_t tick)
{
    (void)pthis;
    (void)tick;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_teda_cancel_timer(void)
{
    __g_env.cancel_timer_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_teda_cancel_timer(vsf_teda_t *pthis)
{
    (void)pthis;
    __g_env.cancel_timer_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_init(vsf_sync_t *pthis, uint_fast16_t cur_value, uint_fast16_t max_value)
{
    pthis->cur_union.cur_value = (uint16_t)(cur_value & 0x7FFFu);
    pthis->max_union.max_value = (uint16_t)(max_value & 0x7FFFu);
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *pthis, vsf_timeout_tick_t timeout)
{
    (void)timeout;
    if (pthis->cur_union.cur_value > 0u) {
        pthis->cur_union.cur_value--;
        return VSF_ERR_NONE;
    }
    return VSF_ERR_NOT_READY;
}

vsf_err_t vsf_eda_sync_increase(vsf_sync_t *pthis)
{
    if (pthis->cur_union.cur_value < pthis->max_union.max_value) {
        pthis->cur_union.cur_value++;
        return VSF_ERR_NONE;
    }
    return VSF_ERR_OVERRUN;
}

/*============================ MOCK HCD ======================================*/

static vsf_err_t __mock_hcd_init_evthandler(vsf_eda_t *eda, vsf_evt_t evt, vk_usbh_hcd_t *hcd)
{
    (void)eda;
    (void)evt;
    (void)hcd;
    __g_env.hcd_init_cb_cnt++;
    return __g_env.hcd_init_pending ? VSF_ERR_NOT_READY : VSF_ERR_NONE;
}

static vsf_err_t __mock_hcd_fini(vk_usbh_hcd_t *hcd)
{
    (void)hcd;
    __g_env.hcd_fini_cnt++;
    return __g_env.fail_hcd_fini ? VSF_ERR_FAIL : VSF_ERR_NONE;
}

static vsf_err_t __mock_hcd_alloc_device(vk_usbh_hcd_t *hcd, vk_usbh_hcd_dev_t *dev)
{
    (void)hcd;
    (void)dev;
    __g_env.hcd_alloc_dev_cnt++;
    return VSF_ERR_NONE;
}

static void __mock_hcd_free_device(vk_usbh_hcd_t *hcd, vk_usbh_hcd_dev_t *dev)
{
    (void)hcd;
    (void)dev;
    __g_env.hcd_free_dev_cnt++;
}

static vk_usbh_hcd_urb_t *__mock_hcd_alloc_urb(vk_usbh_hcd_t *hcd)
{
    (void)hcd;
    __g_env.hcd_alloc_urb_cnt++;
    return (vk_usbh_hcd_urb_t *)calloc(1, sizeof(vk_usbh_hcd_urb_t));
}

static void __mock_hcd_free_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb)
{
    (void)hcd;
    if (urb != NULL) {
        __g_env.hcd_free_urb_cnt++;
        vk_usbh_hcd_urb_free_buffer(urb);
        free(urb);
    }
}

static vsf_err_t __mock_hcd_submit_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb)
{
    (void)hcd;
    (void)urb;
    __g_env.hcd_submit_urb_cnt++;
    return VSF_ERR_NONE;
}

static int __mock_hcd_rh_control(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb)
{
    (void)hcd;
    (void)urb;
    return 0;
}

static const vk_usbh_hcd_drv_t __mock_hcd_drv = {
    .init_evthandler = __mock_hcd_init_evthandler,
    .fini            = __mock_hcd_fini,
    .alloc_device    = __mock_hcd_alloc_device,
    .free_device     = __mock_hcd_free_device,
    .alloc_urb       = __mock_hcd_alloc_urb,
    .free_urb        = __mock_hcd_free_urb,
    .submit_urb      = __mock_hcd_submit_urb,
    .rh_control      = __mock_hcd_rh_control,
};

static void __dispatch_usbh_teda(vk_usbh_t *usbh, vsf_evt_t evt)
{
    vsf_eda_t *prev = __g_env.cur_eda;
    __g_env.cur_eda = &usbh->teda.use_as__vsf_eda_t;
    usbh->teda.fn.evthandler(&usbh->teda.use_as__vsf_eda_t, evt);
    __g_env.cur_eda = prev;
}

/*============================ UNIT TESTS ====================================*/

static void __test_init_ready_and_fini_cleanup(void)
{
    __env_reset();

    vk_usbh_t usbh = {
        .drv = &__mock_hcd_drv,
        .rh_speed = USB_SPEED_HIGH,
    };

    CHECK(!vk_usbh_is_ready(&usbh));

    /* Pending init: init_evthandler returns VSF_ERR_NOT_READY first */
    __g_env.hcd_init_pending = true;
    CHECK(vk_usbh_init(&usbh) == VSF_ERR_NONE);
    CHECK(__g_env.teda_init_cnt == 1u);
    CHECK(usbh.is_inited);
    CHECK(usbh.is_teda_running);
    CHECK(!usbh.is_teda_exiting);
    CHECK(!vk_usbh_is_ready(&usbh));

    __dispatch_usbh_teda(&usbh, VSF_EVT_INIT);
    CHECK(__g_env.hcd_init_cb_cnt == 1u);
    CHECK(!vk_usbh_is_ready(&usbh));
    CHECK(usbh.dev_rh == NULL);

    /* Complete init: becomes ready and creates dev_rh */
    __g_env.hcd_init_pending = false;
    __dispatch_usbh_teda(&usbh, VSF_EVT_USER);
    CHECK(__g_env.hcd_init_cb_cnt == 2u);
    CHECK(vk_usbh_is_ready(&usbh));
    CHECK(usbh.dev_rh != NULL);
    CHECK(usbh.dev_new == usbh.dev_rh);

    /* Drive probe start so parser & ep0 URB are also allocated */
    __dispatch_usbh_teda(&usbh, VSF_EVT_INIT);
    CHECK(usbh.parser != NULL);
    CHECK(__g_env.alloc_cnt > __g_env.free_cnt);

    /* vk_usbh_fini must clean dev_rh, parser, drv->fini, cancel timer, and fini eda */
    CHECK(vk_usbh_fini(&usbh) == VSF_ERR_NONE);
    CHECK(!vk_usbh_is_ready(&usbh));
    CHECK(!usbh.is_inited);
    CHECK(usbh.is_teda_exiting);
    CHECK(usbh.dev_rh == NULL);
    CHECK(usbh.dev_new == NULL);
    CHECK(usbh.parser == NULL);
    CHECK(__g_env.hcd_fini_cnt == 1u);
    CHECK(__g_env.eda_fini_cnt == 1u);
    CHECK(__g_env.cancel_timer_cnt == 1u);
    CHECK(__g_env.alloc_cnt == __g_env.free_cnt);
    CHECK(__g_env.hcd_alloc_dev_cnt == __g_env.hcd_free_dev_cnt);
    CHECK(__g_env.hcd_alloc_urb_cnt == __g_env.hcd_free_urb_cnt);

    /* Calling vk_usbh_fini a second time while exiting must not call vsf_eda_fini again */
    __g_env.fail_hcd_fini = true;
    CHECK(vk_usbh_fini(&usbh) == VSF_ERR_FAIL);
    CHECK(__g_env.eda_fini_cnt == 1u);
    CHECK(__g_env.hcd_fini_cnt == 2u);

    /* Events arriving while !is_inited must be ignored safely by probe/init evthandlers */
    uint32_t init_cb_before = __g_env.hcd_init_cb_cnt;
    __dispatch_usbh_teda(&usbh, VSF_EVT_USER);
    CHECK(__g_env.hcd_init_cb_cnt == init_cb_before);
    CHECK(usbh.parser == NULL);

    /* Complete EDA termination */
    CHECK(usbh.teda.on_terminate != NULL);
    usbh.teda.on_terminate(&usbh.teda.use_as__vsf_eda_t);
    CHECK(!usbh.is_teda_running);
    CHECK(!usbh.is_teda_exiting);
    CHECK(__g_env.teda_init_cnt == 1u);

    printf("[PASS] usbh_init_ready_and_fini_cleanup\n");
}

static void __test_reinit_guard_and_disconnect_inactive(void)
{
    __env_reset();

    vk_usbh_t usbh = {
        .drv = &__mock_hcd_drv,
        .rh_speed = USB_SPEED_FULL,
    };

    /* TEDA init failure rolls back is_inited and is_teda_running */
    __g_env.fail_next_teda_init = true;
    CHECK(vk_usbh_init(&usbh) == VSF_ERR_NOT_ENOUGH_RESOURCES);
    CHECK(!usbh.is_inited);
    CHECK(!usbh.is_teda_running);

    /* Normal init */
    CHECK(vk_usbh_init(&usbh) == VSF_ERR_NONE);
    CHECK(__g_env.teda_init_cnt == 1u);
    __dispatch_usbh_teda(&usbh, VSF_EVT_INIT);
    CHECK(vk_usbh_is_ready(&usbh));

    /* Re-init while running must fini first and defer start_teda until on_terminate fires */
    CHECK(vk_usbh_init(&usbh) == VSF_ERR_NONE);
    CHECK(__g_env.hcd_fini_cnt == 1u);
    CHECK(__g_env.eda_fini_cnt == 1u);
    CHECK(__g_env.teda_init_cnt == 1u);
    CHECK(usbh.is_inited);
    CHECK(usbh.is_teda_running);
    CHECK(usbh.is_teda_exiting);
    CHECK(usbh.is_reinit_pending);
    CHECK(!vk_usbh_is_ready(&usbh));

    /* While is_teda_exiting, __vk_usbh_init_evthandler must bail out */
    uint32_t init_cb_before = __g_env.hcd_init_cb_cnt;
    usbh.teda.fn.evthandler(&usbh.teda.use_as__vsf_eda_t, VSF_EVT_INIT);
    CHECK(__g_env.hcd_init_cb_cnt == init_cb_before);

    /* on_terminate launches the deferred re-init */
    usbh.teda.on_terminate(&usbh.teda.use_as__vsf_eda_t);
    CHECK(!usbh.is_reinit_pending);
    CHECK(!usbh.is_teda_exiting);
    CHECK(usbh.is_teda_running);
    CHECK(__g_env.teda_init_cnt == 2u);

    __dispatch_usbh_teda(&usbh, VSF_EVT_INIT);
    CHECK(vk_usbh_is_ready(&usbh));

    /* Test disconnect of dev_new when !is_inited must NOT post VSF_EVT_USER to exited teda */
    vk_usbh_dev_t *child = vk_usbh_new_device(&usbh, USB_SPEED_HIGH, NULL, 0);
    CHECK(child != NULL);
    CHECK(usbh.dev_new == child);
    usbh.is_inited = false;
    uint32_t post_before = __g_env.post_evt_cnt;
    vk_usbh_disconnect_device(&usbh, child);
    CHECK(usbh.dev_new == NULL);
    CHECK(__g_env.post_evt_cnt == post_before);

    /* Clean up */
    CHECK(vk_usbh_fini(&usbh) == VSF_ERR_NONE);
    usbh.teda.on_terminate(&usbh.teda.use_as__vsf_eda_t);
    CHECK(__g_env.alloc_cnt == __g_env.free_cnt);
    CHECK(__g_env.hcd_alloc_dev_cnt == __g_env.hcd_free_dev_cnt);
    CHECK(__g_env.hcd_alloc_urb_cnt == __g_env.hcd_free_urb_cnt);

    printf("[PASS] usbh_reinit_guard_and_disconnect_inactive\n");
}

static void __dummy_urb_complete(void *param, vk_usbh_hcd_urb_t *urb_hcd)
{
    (void)param;
    (void)urb_hcd;
}

static void __call_clear_null_urb(void *ctx)
{
    const vsf_eda_t *eda = ctx;
    vk_usbh_urb_clear_eda_caller(NULL, eda);
}

static void __test_urb_clear_eda_caller(void)
{
    __env_reset();

    vsf_eda_t eda1 = { 0 };
    vsf_eda_t eda2 = { 0 };

    /* NULL urb must assert */
    CHECK(__expect_assert_fired(__call_clear_null_urb, &eda1));

    /* Unallocated URB (pipe.is_pipe == 1 or urb_hcd == NULL) must be safe no-op */
    vk_usbh_urb_t urb = { 0 };
    urb.pipe.is_pipe = 1;
    vk_usbh_urb_clear_eda_caller(&urb, &eda1);
    urb.pipe.is_pipe = 0;
    urb.urb_hcd = NULL;
    vk_usbh_urb_clear_eda_caller(&urb, &eda1);

    /* Allocated URB with matching eda_caller and NULL complete: must clear */
    vk_usbh_hcd_urb_t hcd_urb = { 0 };
    urb.urb_hcd = &hcd_urb;
    hcd_urb.complete = NULL;
    hcd_urb.eda_caller = &eda1;
    vk_usbh_urb_clear_eda_caller(&urb, &eda1);
    CHECK(hcd_urb.eda_caller == NULL);
    CHECK(__g_env.int_lock_depth == 0u);

    /* Mismatched eda_caller: must NOT clear */
    hcd_urb.eda_caller = &eda2;
    vk_usbh_urb_clear_eda_caller(&urb, &eda1);
    CHECK(hcd_urb.eda_caller == &eda2);

    /* Non-NULL complete: param shares union with eda_caller, must NOT clobber param */
    hcd_urb.complete = __dummy_urb_complete;
    hcd_urb.param = &eda1;
    vk_usbh_urb_clear_eda_caller(&urb, &eda1);
    CHECK(hcd_urb.param == &eda1);
    CHECK(__g_env.int_lock_depth == 0u);

    printf("[PASS] usbh_urb_clear_eda_caller\n");
}

int main(void)
{
    __test_init_ready_and_fini_cleanup();
    __test_reinit_guard_and_disconnect_inactive();
    __test_urb_clear_eda_caller();
    printf("ALL VSF USBH CORE UNIT TESTS PASSED\n");
    return 0;
}
