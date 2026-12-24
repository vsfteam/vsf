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

/*============================ INCLUDES ======================================*/

#define __VSF_USBH_CLASS_IMPLEMENT_HCD__
#define __VSF_USBH_CLASS_IMPLEMENT_HUB__
#define __VSF_EDA_CLASS_INHERIT__

#include "component/usb/driver/hcd/libusb_hcd/vsf_libusb_hcd.h"
#include "component/test/vsf_test/vsf_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*============================ TYPES =========================================*/

typedef struct mock_irq_slot_t {
    vsf_arch_irq_thread_t *thread;
    vsf_arch_irq_entry_t entry;
    uint32_t fini_cnt;
} mock_irq_slot_t;

typedef struct mock_req_slot_t {
    vsf_arch_irq_request_t *req;
    uint32_t send_cnt;
    uint32_t fini_cnt;
} mock_req_slot_t;

typedef struct mock_env_t {
    vsf_teda_t *hcd_teda;
    vsf_sem_t *hcd_sem;
    int32_t sem_cnt;
    uint32_t sem_post_cnt;
    void *msg_queue[16];
    uint32_t msg_head;
    uint32_t msg_tail;
    void *cur_msg;
    uint32_t live_allocs;
    uint32_t urb_free_buf_cnt;
    uint32_t urb_complete_cnt;
    vk_usbh_hcd_urb_t *last_completed_urb;
    int16_t last_completed_status;
    mock_irq_slot_t irqs[16];
    uint32_t irq_count;
    mock_req_slot_t reqs[16];
    uint32_t req_count;
} mock_env_t;

/* Mirror of private vk_libusb_hcd_urb_t layout for whitebox verification of irq/state */
typedef struct test_libusb_urb_mirror_t {
    vsf_dlist_node_t urb_node;
    vsf_dlist_node_t urb_pending_node;
    enum {
        TEST_URB_STATE_IDLE = 0,
        TEST_URB_STATE_QUEUED,
        TEST_URB_STATE_SUBMITTING,
        TEST_URB_STATE_WAIT_TO_FREE,
        TEST_URB_STATE_TO_FREE,
    } state;
    bool is_irq_enabled;
    bool is_msg_processed;
    vsf_arch_irq_thread_t irq_thread;
    vsf_arch_irq_request_t irq_request;
} test_libusb_urb_mirror_t;

/*============================ LOCAL VARIABLES ===============================*/

static mock_env_t __g_env;

/*============================ IMPLEMENTATION ================================*/

void vsf_libusb_hcd_unit_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    fflush(stderr);
    _Exit(1);
}

static void __mock_env_reset(void)
{
    memset(&__g_env, 0, sizeof(__g_env));
}

static mock_irq_slot_t * __find_irq_slot(vsf_arch_irq_thread_t *thread)
{
    for (uint32_t i = 0; i < __g_env.irq_count; i++) {
        if (__g_env.irqs[i].thread == thread) {
            return &__g_env.irqs[i];
        }
    }
    return NULL;
}

static mock_req_slot_t * __find_req_slot(vsf_arch_irq_request_t *req)
{
    for (uint32_t i = 0; i < __g_env.req_count; i++) {
        if (__g_env.reqs[i].req == req) {
            return &__g_env.reqs[i];
        }
    }
    return NULL;
}

/* Kernel & Arch stubs */
vsf_gint_state_t vsf_disable_interrupt(void) { return 0; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level) { return level; }

void * vsf_heap_malloc_imp(uint_fast32_t size)
{
    void *p = calloc(1, (size_t)size);
    if (p != NULL) {
        __g_env.live_allocs++;
    }
    return p;
}

void vsf_heap_free_imp(void *buffer)
{
    if (buffer != NULL) {
        VSF_TEST_ASSERT(__g_env.live_allocs > 0u);
        __g_env.live_allocs--;
        free(buffer);
    }
}

void vk_usbh_hcd_urb_free_buffer(vk_usbh_hcd_urb_t *urb)
{
    (void)urb;
    __g_env.urb_free_buf_cnt++;
}

void vk_usbh_hcd_urb_complete(vk_usbh_hcd_urb_t *urb)
{
    __g_env.urb_complete_cnt++;
    __g_env.last_completed_urb = urb;
    __g_env.last_completed_status = urb->status;
}

vk_usbh_dev_t * vk_usbh_new_device(vk_usbh_t *usbh, enum usb_device_speed_t speed,
        vk_usbh_dev_t *dev_parent, uint_fast8_t idx)
{
    (void)usbh;
    (void)speed;
    (void)dev_parent;
    (void)idx;
    return NULL;
}

void vk_usbh_disconnect_device(vk_usbh_t *usbh, vk_usbh_dev_t *dev)
{
    (void)usbh;
    (void)dev;
}

int_fast8_t vsf_ffz32(uint_fast32_t a)
{
    for (int_fast8_t i = 0; i < 32; i++) {
        if ((a & (1u << i)) == 0u) {
            return i;
        }
    }
    return -1;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)priority;
    (void)feature;
    __g_env.hcd_teda = (vsf_teda_t *)this_ptr;
    this_ptr->fn.evthandler(this_ptr, VSF_EVT_INIT);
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

vsf_err_t vsf_eda_sync_init(vsf_sync_t *this_ptr, uint_fast16_t cur, uint_fast16_t max)
{
    (void)max;
    __g_env.hcd_sem = this_ptr;
    __g_env.sem_cnt = (int32_t)cur;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *this_ptr, vsf_timeout_tick_t timeout)
{
    (void)this_ptr;
    (void)timeout;
    if (__g_env.sem_cnt > 0) {
        __g_env.sem_cnt--;
        return VSF_ERR_NONE;
    }
    return VSF_ERR_NOT_READY;
}

vsf_err_t vsf_eda_sync_increase(vsf_sync_t *this_ptr)
{
    (void)this_ptr;
    __g_env.sem_cnt++;
    __g_env.sem_post_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt)
{
    (void)this_ptr;
    (void)evt;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_msg(vsf_eda_t *this_ptr, void *msg)
{
    (void)this_ptr;
    VSF_TEST_ASSERT((__g_env.msg_tail - __g_env.msg_head) < 16u);
    __g_env.msg_queue[__g_env.msg_tail % 16u] = msg;
    __g_env.msg_tail++;
    return VSF_ERR_NONE;
}

void * vsf_eda_get_cur_msg(void)
{
    return __g_env.cur_msg;
}

void __vsf_arch_irq_request_init(vsf_arch_irq_request_t *request)
{
    for (uint32_t i = 0; i < __g_env.req_count; i++) {
        if (__g_env.reqs[i].req == request) {
            memset(&__g_env.reqs[i], 0, sizeof(__g_env.reqs[i]));
            __g_env.reqs[i].req = request;
            return;
        }
    }
    VSF_TEST_ASSERT(__g_env.req_count < 16u);
    __g_env.reqs[__g_env.req_count++] = (mock_req_slot_t){ .req = request };
}

void __vsf_arch_irq_request_fini(vsf_arch_irq_request_t *request)
{
    mock_req_slot_t *s = __find_req_slot(request);
    if (s != NULL) {
        s->fini_cnt++;
    }
}

void __vsf_arch_irq_request_pend(vsf_arch_irq_request_t *request)
{
    (void)request;
}

void __vsf_arch_irq_request_send(vsf_arch_irq_request_t *request)
{
    mock_req_slot_t *s = __find_req_slot(request);
    if (s != NULL) {
        s->send_cnt++;
    }
}

void __vsf_arch_irq_init(vsf_arch_irq_thread_t *irq_thread, char *name,
    vsf_arch_irq_entry_t entry, vsf_arch_prio_t priority)
{
    (void)name;
    (void)priority;
    for (uint32_t i = 0; i < __g_env.irq_count; i++) {
        if (__g_env.irqs[i].thread == irq_thread) {
            memset(&__g_env.irqs[i], 0, sizeof(__g_env.irqs[i]));
            __g_env.irqs[i].thread = irq_thread;
            __g_env.irqs[i].entry = entry;
            return;
        }
    }
    VSF_TEST_ASSERT(__g_env.irq_count < 16u);
    __g_env.irqs[__g_env.irq_count++] = (mock_irq_slot_t){
        .thread = irq_thread,
        .entry = entry,
    };
}

void __vsf_arch_irq_fini(vsf_arch_irq_thread_t *irq_thread)
{
    mock_irq_slot_t *s = __find_irq_slot(irq_thread);
    if (s != NULL) {
        s->fini_cnt++;
    }
}

void __vsf_arch_irq_set_background(vsf_arch_irq_thread_t *irq_thread) { (void)irq_thread; }
void __vsf_arch_irq_start(vsf_arch_irq_thread_t *irq_thread) { (void)irq_thread; }
void __vsf_arch_irq_end(vsf_arch_irq_thread_t *irq_thread, bool is_terminate)
{
    (void)irq_thread;
    (void)is_terminate;
}
#ifdef __WIN__
void __vsf_arch_irq_sleep(uint_fast32_t ms) { (void)ms; }
#else
void __vsf_arch_irq_sleep(uint32_t ms) { (void)ms; }
#endif

static void __init_hcd(vk_usbh_hcd_t *hcd, vk_libusb_hcd_param_t *param)
{
    __mock_env_reset();
    memset(param, 0, sizeof(*param));
    memset(hcd, 0, sizeof(*hcd));
    hcd->drv = &vk_libusb_hcd_drv;
    hcd->param = param;

    vsf_eda_t init_eda;
    memset(&init_eda, 0, sizeof(init_eda));
    VSF_TEST_ASSERT_ERR(vk_libusb_hcd_drv.init_evthandler(&init_eda, VSF_EVT_INIT, hcd),
                        VSF_ERR_NOT_READY);
    VSF_TEST_ASSERT(__g_env.hcd_teda != NULL);
}

static void __pump_hcd_sync_and_msgs(void)
{
    while (__g_env.sem_cnt > 0) {
        __g_env.sem_cnt--;
        __g_env.hcd_teda->fn.evthandler(&__g_env.hcd_teda->use_as__vsf_eda_t, VSF_EVT_SYNC);
    }
    while (__g_env.msg_head < __g_env.msg_tail) {
        __g_env.cur_msg = __g_env.msg_queue[__g_env.msg_head % 16u];
        __g_env.msg_head++;
        __g_env.hcd_teda->fn.evthandler(&__g_env.hcd_teda->use_as__vsf_eda_t, VSF_EVT_MESSAGE);
        __g_env.cur_msg = NULL;
    }
}

static void __test_free_urb_unqueued_after_irq_disabled(void)
{
    vk_libusb_hcd_param_t param;
    vk_usbh_hcd_t hcd;
    __init_hcd(&hcd, &param);

    /* Case A: unqueued URB with __URB_NEED_FREE and irq already disabled must be freed */
    vk_usbh_hcd_urb_t *urb1 = vk_libusb_hcd_drv.alloc_urb(&hcd);
    VSF_TEST_ASSERT(urb1 != NULL);
    VSF_TEST_ASSERT_EQ(__g_env.live_allocs, 1u);
    urb1->pipe.is_pipe = 1;
    urb1->transfer_flags = __URB_NEED_FREE;

    test_libusb_urb_mirror_t *m1 = (test_libusb_urb_mirror_t *)urb1->priv;
    m1->is_irq_enabled = false;
    m1->state = TEST_URB_STATE_IDLE;

    vk_libusb_hcd_drv.free_urb(&hcd, urb1);
    VSF_TEST_ASSERT_EQ(__g_env.urb_free_buf_cnt, 1u);
    VSF_TEST_ASSERT_EQ(__g_env.live_allocs, 0u);

    /* Case B: unqueued URB without __URB_NEED_FREE and irq disabled completes with URB_CANCELED */
    vk_usbh_hcd_urb_t *urb2 = vk_libusb_hcd_drv.alloc_urb(&hcd);
    VSF_TEST_ASSERT(urb2 != NULL);
    VSF_TEST_ASSERT_EQ(__g_env.live_allocs, 1u);
    urb2->pipe.is_pipe = 1;
    urb2->transfer_flags = 0u;

    test_libusb_urb_mirror_t *m2 = (test_libusb_urb_mirror_t *)urb2->priv;
    m2->is_irq_enabled = false;
    m2->state = TEST_URB_STATE_IDLE;

    vk_libusb_hcd_drv.free_urb(&hcd, urb2);
    VSF_TEST_ASSERT_EQ(__g_env.urb_complete_cnt, 1u);
    VSF_TEST_ASSERT_EQ(__g_env.last_completed_urb, urb2);
    VSF_TEST_ASSERT_EQ(__g_env.last_completed_status, URB_CANCELED);
    vsf_heap_free_imp(urb2);
    VSF_TEST_ASSERT_EQ(__g_env.live_allocs, 0u);
}

static void __test_submit_relink_rejected_during_free(void)
{
    vk_libusb_hcd_param_t param;
    vk_usbh_hcd_t hcd;
    __init_hcd(&hcd, &param);

    vk_usbh_hcd_urb_t *urb = vk_libusb_hcd_drv.alloc_urb(&hcd);
    VSF_TEST_ASSERT(urb != NULL);
    urb->pipe.is_pipe = 1;
    urb->transfer_flags = __URB_NEED_FREE;

    test_libusb_urb_mirror_t *m = (test_libusb_urb_mirror_t *)urb->priv;
    mock_irq_slot_t *irq_slot = __find_irq_slot(&m->irq_thread);
    mock_req_slot_t *req_slot = __find_req_slot(&m->irq_request);
    VSF_TEST_ASSERT(irq_slot != NULL);
    VSF_TEST_ASSERT(req_slot != NULL);

    /* Mark TO_FREE while irq thread is still enabled */
    vk_libusb_hcd_drv.free_urb(&hcd, urb);
    VSF_TEST_ASSERT_EQ(m->state, TEST_URB_STATE_TO_FREE);
    VSF_TEST_ASSERT_EQ(req_slot->send_cnt, 1u);

    /* submit_urb and relink_urb MUST fail and NOT touch state or sem */
    VSF_TEST_ASSERT_ERR(vk_libusb_hcd_drv.submit_urb(&hcd, urb), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_ERR(vk_libusb_hcd_drv.relink_urb(&hcd, urb), VSF_ERR_FAIL);
    VSF_TEST_ASSERT_EQ(m->state, TEST_URB_STATE_TO_FREE);
    VSF_TEST_ASSERT_EQ(__g_env.sem_post_cnt, 0u);

    /* Run real __vk_libusb_hcd_urb_thread once: exits cleanly and posts completion msg */
    irq_slot->entry(&m->irq_thread);
    VSF_TEST_ASSERT(!m->is_irq_enabled);
    VSF_TEST_ASSERT_EQ(irq_slot->fini_cnt, 1u);
    VSF_TEST_ASSERT_EQ(req_slot->fini_cnt, 1u);

    __pump_hcd_sync_and_msgs();
    VSF_TEST_ASSERT_EQ(__g_env.urb_free_buf_cnt, 1u);
    VSF_TEST_ASSERT_EQ(__g_env.live_allocs, 0u);
}

static void __test_submit_then_free_full_lifecycle(void)
{
    vk_libusb_hcd_param_t param;
    vk_usbh_hcd_t hcd;
    __init_hcd(&hcd, &param);

    vk_usbh_hcd_urb_t *urb = vk_libusb_hcd_drv.alloc_urb(&hcd);
    VSF_TEST_ASSERT(urb != NULL);
    urb->pipe.is_pipe = 1;
    urb->pipe.dir_in1out0 = 1;
    urb->transfer_flags = __URB_NEED_FREE;

    test_libusb_urb_mirror_t *m = (test_libusb_urb_mirror_t *)urb->priv;
    mock_irq_slot_t *irq_slot = __find_irq_slot(&m->irq_thread);
    VSF_TEST_ASSERT(irq_slot != NULL);

    VSF_TEST_ASSERT_ERR_NONE(vk_libusb_hcd_drv.submit_urb(&hcd, urb));
    VSF_TEST_ASSERT_EQ(m->state, TEST_URB_STATE_QUEUED);
    VSF_TEST_ASSERT_EQ(__g_env.sem_post_cnt, 1u);

    /* Free before VSF_EVT_SYNC runs */
    vk_libusb_hcd_drv.free_urb(&hcd, urb);
    VSF_TEST_ASSERT_EQ(m->state, TEST_URB_STATE_TO_FREE);

    /* VSF_EVT_SYNC dequeues TO_FREE URB and requests irq thread exit */
    __pump_hcd_sync_and_msgs();
    VSF_TEST_ASSERT_EQ(__g_env.live_allocs, 1u);

    /* irq thread runs once, exits, posts VSF_EVT_MESSAGE -> frees URB */
    irq_slot->entry(&m->irq_thread);
    __pump_hcd_sync_and_msgs();
    VSF_TEST_ASSERT_EQ(__g_env.urb_free_buf_cnt, 1u);
    VSF_TEST_ASSERT_EQ(__g_env.live_allocs, 0u);
}

static void __vsf_test_libusb_hcd_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        __test_free_urb_unqueued_after_irq_disabled();
    } else if (case_idx == 1u) {
        __test_submit_relink_rejected_during_free();
    } else if (case_idx == 2u) {
        __test_submit_then_free_full_lifecycle();
    }
}

const vsf_test_suite_t vsf_test_libusb_hcd_unit = {
    .name       = "libusb_hcd_unit",
    .tags       = "unit,usb,libusb_hcd",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 3u,
    .run_fn     = __vsf_test_libusb_hcd_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_libusb_hcd_unit);
