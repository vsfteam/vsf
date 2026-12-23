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
#include "./usbd_unit_host.h"
#include "kernel/vsf_os.h"

#include <string.h>

#define __USBD_UNIT_PRIORITIES  2u
#define __USBD_UNIT_EVTQ_TASK   0u
#define __USBD_UNIT_EVTQ_KERN   1u
#define __USBD_UNIT_EVT_NODES   64u

extern vsf_err_t vsf_kernel_start(void);
extern void vsf_kernel_init(const vsf_kernel_cfg_t *cfg);
extern vsf_evtq_t *__vsf_set_cur_evtq(vsf_evtq_t *queue);
extern void vsf_systimer_on_tick(void);

static vsf_evtq_t __evtqs[__USBD_UNIT_PRIORITIES];
static vsf_evt_node_t __evt_nodes[__USBD_UNIT_EVT_NODES];
static vsf_evt_node_t *__free_evt_node = NULL;
static bool __runnable[__USBD_UNIT_PRIORITIES];
static uint32_t __irq_depth = 0u;
static uint32_t __sched_depth = 0u;
static uint64_t __clock_tick = 1u;

usbd_unit_dcd_state_t g_usbd_dcd;

void vsf_usbd_unit_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    fflush(stderr);
    _Exit(1);
}

void vsf_kernel_err_report(enum vsf_kernel_error_t err)
{
    fprintf(stderr, "UNEXPECTED vsf_kernel_err_report(%d)\n", (int)err);
    fflush(stderr);
    _Exit(1);
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return (vsf_gint_state_t)__irq_depth++;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    CHECK(__irq_depth == ((uint32_t)level + 1u));
    __irq_depth = (uint32_t)level;
    return (vsf_gint_state_t)__irq_depth;
}

vsf_sched_lock_status_t vsf_forced_sched_lock(void)
{
    return (vsf_sched_lock_status_t)__sched_depth++;
}

void vsf_forced_sched_unlock(vsf_sched_lock_status_t level)
{
    CHECK(__sched_depth == ((uint32_t)level + 1u));
    __sched_depth = (uint32_t)level;
}

int_fast8_t __vsf_arch_ffs(uintalu_t a)
{
    for (int_fast8_t i = 0; i < (int_fast8_t)(sizeof(uintalu_t) * 8); i++) {
        if ((a & ((uintalu_t)1 << i)) != 0) {
            return i;
        }
    }
    return -1;
}

int_fast8_t __vsf_arch_ffz(uintalu_t a)
{
    return __vsf_arch_ffs(~a);
}

int_fast8_t vsf_ffz32(uint_fast32_t value)
{
    for (int_fast8_t i = 0; i < 32; i++) {
        if ((value & ((uint_fast32_t)1 << i)) == 0) {
            return i;
        }
    }
    return -1;
}

uint_fast16_t get_unaligned_be16(const void *p)
{
    const uint8_t *b = (const uint8_t *)p;
    return ((uint_fast16_t)b[0] << 8) | (uint_fast16_t)b[1];
}

uint_fast32_t get_unaligned_be32(const void *p)
{
    const uint8_t *b = (const uint8_t *)p;
    return ((uint_fast32_t)b[0] << 24) | ((uint_fast32_t)b[1] << 16)
         | ((uint_fast32_t)b[2] << 8)  | (uint_fast32_t)b[3];
}

uint_fast64_t get_unaligned_be64(const void *p)
{
    const uint8_t *b = (const uint8_t *)p;
    return ((uint_fast64_t)get_unaligned_be32(b) << 32)
         | (uint_fast64_t)get_unaligned_be32(b + 4);
}

vsf_systimer_tick_t vsf_systimer_get(void)
{
    return (vsf_systimer_tick_t)__clock_tick;
}

bool vsf_systimer_is_due(vsf_systimer_tick_t due)
{
    return __clock_tick >= (uint64_t)due;
}

vsf_err_t vsf_systimer_init(void)
{
    return VSF_ERR_NONE;
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (vsf_systimer_tick_t)time_ms;
}

vsf_systimer_tick_t vsf_systimer_us_to_tick(uint_fast32_t time_us)
{
    return (vsf_systimer_tick_t)((time_us + 999u) / 1000u);
}

vsf_evtq_t *__vsf_os_evtq_get(vsf_prio_t priority)
{
    CHECK((uint32_t)priority < __USBD_UNIT_PRIORITIES);
    return &__evtqs[priority];
}

vsf_prio_t __vsf_os_evtq_get_priority(vsf_evtq_t *evtq)
{
    return (vsf_prio_t)(evtq - __evtqs);
}

vsf_err_t __vsf_os_evtq_set_priority(vsf_evtq_t *evtq, vsf_prio_t priority)
{
    (void)evtq;
    (void)priority;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_os_evtq_init(vsf_evtq_t *evtq)
{
    (void)evtq;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_os_evtq_activate(vsf_evtq_t *evtq)
{
    __runnable[evtq - __evtqs] = true;
    return VSF_ERR_NONE;
}

vsf_evt_node_t *__vsf_os_alloc_evt_node(void)
{
    vsf_evt_node_t *node = __free_evt_node;
    CHECK(node != NULL);
    __free_evt_node = node->use_as__vsf_slist_node_t.next;
    return node;
}

void __vsf_os_free_evt_node(vsf_evt_node_t *node)
{
    node->use_as__vsf_slist_node_t.next = __free_evt_node;
    __free_evt_node = node;
}

__vsf_eda_frame_t *vsf_eda_new_frame(size_t local_size)
{
    local_size = (local_size + sizeof(uintalu_t) - 1) & ~(sizeof(uintalu_t) - 1);
    __vsf_eda_frame_t *frame = (__vsf_eda_frame_t *)calloc(
        1, sizeof(__vsf_eda_frame_t) + local_size + sizeof(uintalu_t));
    CHECK(frame != NULL);
    *(uintalu_t *)((uintptr_t)frame + sizeof(__vsf_eda_frame_t) + local_size) = 0xDEADBEEF;
    frame->state.local_size = local_size;
    return frame;
}

void vsf_eda_free_frame(__vsf_eda_frame_t *frame)
{
    free(frame);
}

static void __pump_prio(uint32_t prio)
{
    uint32_t budget = 128u;
    while (__runnable[prio]) {
        CHECK(budget-- > 0u);
        __runnable[prio] = false;
        vsf_evtq_t *old = __vsf_set_cur_evtq(&__evtqs[prio]);
        vsf_evtq_poll(&__evtqs[prio]);
        __vsf_set_cur_evtq(old);
        CHECK((__irq_depth == 0u) && (__sched_depth == 0u));
    }
}

void usbd_unit_host_pump(void)
{
    for (uint32_t pass = 0u; pass < 16u; pass++) {
        if (!__runnable[__USBD_UNIT_EVTQ_KERN] && !__runnable[__USBD_UNIT_EVTQ_TASK]) {
            break;
        }
        __pump_prio(__USBD_UNIT_EVTQ_KERN);
        __pump_prio(__USBD_UNIT_EVTQ_TASK);
    }
}

void usbd_unit_host_advance_ms(uint32_t ms)
{
    for (uint32_t i = 0u; i < ms; i++) {
        __clock_tick++;
        vsf_systimer_on_tick();
        usbd_unit_host_pump();
    }
}

void usbd_unit_host_boot(void)
{
    __irq_depth = 0u;
    __sched_depth = 0u;
    __clock_tick = 1u;
    __free_evt_node = NULL;
    memset(__evt_nodes, 0, sizeof(__evt_nodes));
    for (uint32_t i = 0u; i < __USBD_UNIT_EVT_NODES; i++) {
        __vsf_os_free_evt_node(&__evt_nodes[i]);
    }
    for (uint32_t p = 0u; p < __USBD_UNIT_PRIORITIES; p++) {
        __runnable[p] = false;
        vsf_evtq_init(&__evtqs[p]);
    }
    const vsf_kernel_cfg_t cfg = { __USBD_UNIT_PRIORITIES, __USBD_UNIT_PRIORITIES };
    vsf_kernel_init(&cfg);
    CHECK(vsf_kernel_start() == VSF_ERR_NONE);
    usbd_unit_host_pump();
}

/*============================ MOCK USB DCD ==================================*/

static usbd_unit_ep_state_t *__ep_state(uint_fast8_t ep)
{
    uint8_t idx = (uint8_t)(ep & 0x0Fu);
    CHECK(idx < USBD_UNIT_EP_NUM);
    return (ep & USB_DIR_MASK) ? &g_usbd_dcd.in_ep[idx] : &g_usbd_dcd.out_ep[idx];
}

static vsf_err_t __mock_dcd_init(usb_dc_cfg_t *cfg)
{
    CHECK(cfg != NULL);
    g_usbd_dcd.evthandler = cfg->evthandler;
    g_usbd_dcd.param = cfg->param;
    g_usbd_dcd.speed = cfg->speed;
    g_usbd_dcd.init_cnt++;
    return VSF_ERR_NONE;
}

static void __mock_dcd_fini(void)
{
    g_usbd_dcd.fini_cnt++;
    g_usbd_dcd.connected = false;
}

static void __mock_dcd_reset(usb_dc_cfg_t *cfg)
{
    CHECK(cfg != NULL);
    g_usbd_dcd.evthandler = cfg->evthandler;
    g_usbd_dcd.param = cfg->param;
    g_usbd_dcd.speed = cfg->speed;
    g_usbd_dcd.reset_cnt++;
    memset(g_usbd_dcd.in_ep, 0, sizeof(g_usbd_dcd.in_ep));
    memset(g_usbd_dcd.out_ep, 0, sizeof(g_usbd_dcd.out_ep));
}

static void __mock_dcd_connect(void)
{
    g_usbd_dcd.connected = true;
    g_usbd_dcd.connect_cnt++;
}

static void __mock_dcd_disconnect(void)
{
    g_usbd_dcd.connected = false;
    g_usbd_dcd.disconnect_cnt++;
}

static void __mock_dcd_wakeup(bool set)
{
    g_usbd_dcd.wakeup_cnt++;
    g_usbd_dcd.last_wakeup_set = set;
}

static void __mock_dcd_set_address(uint_fast8_t addr)
{
    g_usbd_dcd.address = (uint8_t)addr;
    g_usbd_dcd.set_address_cnt++;
}

static uint_fast8_t __mock_dcd_get_address(void)
{
    return g_usbd_dcd.address;
}

static uint_fast16_t __mock_dcd_get_frame_number(void)
{
    return 0;
}

static uint_fast8_t __mock_dcd_get_mframe_number(void)
{
    return 0;
}

static void __mock_dcd_get_setup(uint8_t *buffer)
{
    memcpy(buffer, &g_usbd_dcd.setup_req, sizeof(g_usbd_dcd.setup_req));
}

static void __mock_dcd_status_stage(bool is_in)
{
    g_usbd_dcd.status_stage_cnt++;
    g_usbd_dcd.last_status_is_in = is_in;
}

static uint_fast8_t __mock_dcd_ep_get_feature(uint_fast8_t ep, uint_fast8_t feature)
{
    uint8_t idx = (uint8_t)(ep & 0x0Fu);
    (void)feature;
    if ((idx < USBD_UNIT_EP_NUM) && g_usbd_dcd.ep_tx_mode[idx]) {
        return 0;
    }
    return USB_DC_FEATURE_TRANSFER;
}

static vsf_err_t __mock_dcd_ep_add(uint_fast8_t ep, usb_ep_type_t type, uint_fast16_t size)
{
    if (g_usbd_dcd.ep_add_fail_ep == (uint8_t)ep) {
        return VSF_ERR_FAIL;
    }
    usbd_unit_ep_state_t *s = __ep_state(ep);
    s->added = true;
    s->type = type;
    s->max_size = (uint16_t)size;
    return VSF_ERR_NONE;
}

static uint_fast16_t __mock_dcd_ep_get_size(uint_fast8_t ep)
{
    return __ep_state(ep)->max_size;
}

static vsf_err_t __mock_dcd_ep_set_stall(uint_fast8_t ep)
{
    usbd_unit_ep_state_t *s = __ep_state(ep);
    s->stalled = true;
    s->stall_cnt++;
    return VSF_ERR_NONE;
}

static bool __mock_dcd_ep_is_stalled(uint_fast8_t ep)
{
    return __ep_state(ep)->stalled;
}

static vsf_err_t __mock_dcd_ep_clear_stall(uint_fast8_t ep)
{
    usbd_unit_ep_state_t *s = __ep_state(ep);
    s->stalled = false;
    s->clear_stall_cnt++;
    return VSF_ERR_NONE;
}

static uint_fast32_t __mock_dcd_ep_get_data_size(uint_fast8_t ep)
{
    return __ep_state(ep)->data_size;
}

static vsf_err_t __mock_dcd_ep_tx_read_buffer(uint_fast8_t ep, uint8_t *buffer, uint_fast16_t size)
{
    (void)ep;
    (void)buffer;
    (void)size;
    return VSF_ERR_NONE;
}

static vsf_err_t __mock_dcd_ep_tx_enable_out(uint_fast8_t ep)
{
    g_usbd_dcd.ep_tx_enable_out_cnt++;
    if (g_usbd_dcd.ep_tx_enable_out_ret != VSF_ERR_NONE) {
        return g_usbd_dcd.ep_tx_enable_out_ret;
    }
    usbd_unit_ep_state_t *s = __ep_state(ep & ~USB_DIR_MASK);
    s->armed = true;
    s->submit_cnt++;
    return VSF_ERR_NONE;
}

static vsf_err_t __mock_dcd_ep_tx_set_data_size(uint_fast8_t ep, uint_fast16_t size)
{
    g_usbd_dcd.ep_tx_set_data_size_cnt++;
    if (g_usbd_dcd.ep_tx_set_data_size_ret != VSF_ERR_NONE) {
        return g_usbd_dcd.ep_tx_set_data_size_ret;
    }
    usbd_unit_ep_state_t *s = __ep_state(ep | USB_DIR_MASK);
    s->armed = true;
    s->size = (uint32_t)size;
    s->submit_cnt++;
    return VSF_ERR_NONE;
}

static vsf_err_t __mock_dcd_ep_tx_write_buffer(uint_fast8_t ep, uint8_t *buffer, uint_fast16_t size)
{
    g_usbd_dcd.ep_tx_write_buffer_cnt++;
    if (g_usbd_dcd.ep_tx_write_buffer_ret != VSF_ERR_NONE) {
        return g_usbd_dcd.ep_tx_write_buffer_ret;
    }
    usbd_unit_ep_state_t *s = __ep_state(ep | USB_DIR_MASK);
    if ((buffer != NULL) && (size > 0u)) {
        uint32_t copy_len = size < USBD_UNIT_MAX_COPY ? (uint32_t)size : USBD_UNIT_MAX_COPY;
        memcpy(s->last_copy, buffer, copy_len);
    }
    return VSF_ERR_NONE;
}

static vsf_err_t __mock_dcd_ep_transfer_recv(uint_fast8_t ep, uint8_t *buffer, uint_fast32_t size)
{
    if (    (g_usbd_dcd.ep_transfer_recv_ret != VSF_ERR_NONE)
        &&  (   (g_usbd_dcd.ep_transfer_recv_fail_ep == 0xFFu)
            ||  (g_usbd_dcd.ep_transfer_recv_fail_ep == (uint8_t)ep))) {
        return g_usbd_dcd.ep_transfer_recv_ret;
    }
    usbd_unit_ep_state_t *s = __ep_state(ep & ~USB_DIR_MASK);
    s->armed = true;
    s->buf = buffer;
    s->size = (uint32_t)size;
    s->submit_cnt++;
    return VSF_ERR_NONE;
}

static vsf_err_t __mock_dcd_ep_transfer_send(uint_fast8_t ep, uint8_t *buffer, uint_fast32_t size, bool zlp)
{
    if (    (g_usbd_dcd.ep_transfer_send_ret != VSF_ERR_NONE)
        &&  (   (g_usbd_dcd.ep_transfer_send_fail_ep == 0xFFu)
            ||  (g_usbd_dcd.ep_transfer_send_fail_ep == (uint8_t)ep))) {
        return g_usbd_dcd.ep_transfer_send_ret;
    }
    usbd_unit_ep_state_t *s = __ep_state(ep | USB_DIR_MASK);
    s->armed = true;
    s->buf = buffer;
    s->size = (uint32_t)size;
    s->zlp = zlp;
    s->submit_cnt++;
    if ((buffer != NULL) && (size > 0u)) {
        uint32_t copy_len = size < USBD_UNIT_MAX_COPY ? (uint32_t)size : USBD_UNIT_MAX_COPY;
        memcpy(s->last_copy, buffer, copy_len);
    }
    return VSF_ERR_NONE;
}

static void __mock_dcd_irq(void)
{
}

static vsf_err_t __mock_dcd_reconfigure(void)
{
    g_usbd_dcd.reconfigure_cnt++;
    if (g_usbd_dcd.reconfigure_ret == VSF_ERR_NONE) {
        for (uint32_t i = 1u; i < USBD_UNIT_EP_NUM; i++) {
            memset(&g_usbd_dcd.in_ep[i], 0, sizeof(g_usbd_dcd.in_ep[i]));
            memset(&g_usbd_dcd.out_ep[i], 0, sizeof(g_usbd_dcd.out_ep[i]));
        }
    }
    return g_usbd_dcd.reconfigure_ret;
}

const i_usb_dc_t usbd_unit_mock_dcd = {
    .Init               = __mock_dcd_init,
    .Fini               = __mock_dcd_fini,
    .Reset              = __mock_dcd_reset,
    .Connect            = __mock_dcd_connect,
    .Disconnect         = __mock_dcd_disconnect,
    .Wakeup             = __mock_dcd_wakeup,
    .SetAddress         = __mock_dcd_set_address,
    .GetAddress         = __mock_dcd_get_address,
    .GetFrameNo         = __mock_dcd_get_frame_number,
    .GetMicroFrameNo    = __mock_dcd_get_mframe_number,
    .GetSetup           = __mock_dcd_get_setup,
    .StatusStage        = __mock_dcd_status_stage,
    .Ep = {
        .GetFeature     = __mock_dcd_ep_get_feature,
        .Add            = __mock_dcd_ep_add,
        .GetSize        = __mock_dcd_ep_get_size,
        .SetStall       = __mock_dcd_ep_set_stall,
        .IsStalled      = __mock_dcd_ep_is_stalled,
        .ClearStall     = __mock_dcd_ep_clear_stall,
        .GetDataSize    = __mock_dcd_ep_get_data_size,
        .Transaction = {
            .ReadBuffer     = __mock_dcd_ep_tx_read_buffer,
            .EnableOut      = __mock_dcd_ep_tx_enable_out,
            .SetDataSize    = __mock_dcd_ep_tx_set_data_size,
            .WriteBuffer    = __mock_dcd_ep_tx_write_buffer,
        },
        .Transfer = {
            .Recv           = __mock_dcd_ep_transfer_recv,
            .Send           = __mock_dcd_ep_transfer_send,
        },
    },
    .Irq                = __mock_dcd_irq,
};

vsf_err_t vsf_usbd_notify_user(vk_usbd_dev_t *dev, usb_evt_t evt, void *param)
{
    switch ((int)evt) {
    case USB_ON_INIT:                   g_usbd_dcd.evt_init_cnt++; break;
    case USB_ON_FINI:                   g_usbd_dcd.evt_fini_cnt++; break;
    case USB_ON_RESET:                  g_usbd_dcd.evt_reset_cnt++; break;
    case USB_ON_DETACH:                 g_usbd_dcd.evt_detach_cnt++; break;
    case USB_ON_SUSPEND:                g_usbd_dcd.evt_suspend_cnt++; break;
    case USB_ON_RESUME:                 g_usbd_dcd.evt_resume_cnt++; break;
    case USB_ON_STATUS_QUERY:           g_usbd_dcd.evt_status_query_cnt++; break;
    default: break;
    }
    if (g_usbd_dcd.user_cb != NULL) {
        return g_usbd_dcd.user_cb(dev, evt, param, g_usbd_dcd.user_ctx);
    }
    return VSF_ERR_NONE;
}

void usbd_unit_mock_reset(void)
{
    memset(&g_usbd_dcd, 0, sizeof(g_usbd_dcd));
    g_usbd_dcd.reconfigure_ret = VSF_ERR_NONE;
    g_usbd_dcd.ep_add_fail_ep = 0xFFu;
    g_usbd_dcd.ep_tx_write_buffer_ret = VSF_ERR_NONE;
    g_usbd_dcd.ep_tx_set_data_size_ret = VSF_ERR_NONE;
    g_usbd_dcd.ep_tx_enable_out_ret = VSF_ERR_NONE;
    g_usbd_dcd.ep_transfer_send_ret = VSF_ERR_NONE;
    g_usbd_dcd.ep_transfer_send_fail_ep = 0xFFu;
    g_usbd_dcd.ep_transfer_recv_ret = VSF_ERR_NONE;
    g_usbd_dcd.ep_transfer_recv_fail_ep = 0xFFu;
    usbd_unit_host_boot();
}

void usbd_unit_mock_set_user_cb(usbd_unit_user_cb_t cb, void *ctx)
{
    g_usbd_dcd.user_cb = cb;
    g_usbd_dcd.user_ctx = ctx;
}

void usbd_unit_send_reset(void)
{
    CHECK(g_usbd_dcd.evthandler != NULL);
    g_usbd_dcd.evthandler(g_usbd_dcd.param, USB_ON_RESET, 0);
    usbd_unit_host_pump();
}

void usbd_unit_send_detach(void)
{
    CHECK(g_usbd_dcd.evthandler != NULL);
    g_usbd_dcd.evthandler(g_usbd_dcd.param, USB_ON_DETACH, 0);
    usbd_unit_host_pump();
}

void usbd_unit_send_suspend(void)
{
    CHECK(g_usbd_dcd.evthandler != NULL);
    g_usbd_dcd.evthandler(g_usbd_dcd.param, USB_ON_SUSPEND, 0);
    usbd_unit_host_pump();
}

void usbd_unit_send_resume(void)
{
    CHECK(g_usbd_dcd.evthandler != NULL);
    g_usbd_dcd.evthandler(g_usbd_dcd.param, USB_ON_RESUME, 0);
    usbd_unit_host_pump();
}

void usbd_unit_send_setup(const struct usb_ctrlrequest_t *req)
{
    CHECK(g_usbd_dcd.evthandler != NULL);
    g_usbd_dcd.out_ep[0].stalled = false;
    g_usbd_dcd.in_ep[0].stalled = false;
    g_usbd_dcd.out_ep[0].armed = false;
    g_usbd_dcd.in_ep[0].armed = false;
    g_usbd_dcd.setup_req = *req;
    g_usbd_dcd.evthandler(g_usbd_dcd.param, USB_ON_SETUP, 0);
    usbd_unit_host_pump();
}

void usbd_unit_send_ep_out(uint8_t ep, const uint8_t *data, uint32_t len)
{
    uint8_t idx = (uint8_t)(ep & 0x0Fu);
    usbd_unit_ep_state_t *s = &g_usbd_dcd.out_ep[idx];
    CHECK(g_usbd_dcd.evthandler != NULL);
    if (s->armed && (s->buf != NULL) && (len > 0u)) {
        uint32_t copy_len = len < s->size ? len : s->size;
        memcpy(s->buf, data, copy_len);
    }
    s->data_size = len;
    s->armed = false;
    g_usbd_dcd.evthandler(g_usbd_dcd.param, USB_ON_OUT, idx);
    usbd_unit_host_pump();
}

void usbd_unit_send_ep_in_done(uint8_t ep)
{
    uint8_t idx = (uint8_t)(ep & 0x0Fu);
    usbd_unit_ep_state_t *s = &g_usbd_dcd.in_ep[idx];
    CHECK(g_usbd_dcd.evthandler != NULL);
    s->armed = false;
    g_usbd_dcd.evthandler(g_usbd_dcd.param, USB_ON_IN, idx);
    usbd_unit_host_pump();
}

void usbd_unit_send_status(void)
{
    CHECK(g_usbd_dcd.evthandler != NULL);
    g_usbd_dcd.evthandler(g_usbd_dcd.param, USB_ON_STATUS, 0);
    usbd_unit_host_pump();
}

vsf_err_t usbd_unit_ctrl_in(const struct usb_ctrlrequest_t *req,
                            uint8_t *out_buf, uint32_t out_cap, uint32_t *out_len)
{
    usbd_unit_send_setup(req);
    if (g_usbd_dcd.in_ep[0].stalled || g_usbd_dcd.out_ep[0].stalled) {
        return VSF_ERR_FAIL;
    }
    CHECK(g_usbd_dcd.in_ep[0].armed);
    uint32_t len = g_usbd_dcd.in_ep[0].size;
    if (out_len != NULL) {
        *out_len = len;
    }
    if ((out_buf != NULL) && (len > 0u)) {
        uint32_t copy_len = len < out_cap ? len : out_cap;
        if (copy_len > USBD_UNIT_MAX_COPY) {
            copy_len = USBD_UNIT_MAX_COPY;
        }
        memcpy(out_buf, g_usbd_dcd.in_ep[0].last_copy, copy_len);
    }
    usbd_unit_send_ep_in_done(0);
    if (g_usbd_dcd.in_ep[0].stalled || g_usbd_dcd.out_ep[0].stalled) {
        return VSF_ERR_FAIL;
    }
    usbd_unit_send_status();
    return VSF_ERR_NONE;
}

vsf_err_t usbd_unit_ctrl_out(const struct usb_ctrlrequest_t *req,
                             const uint8_t *in_data, uint32_t in_len)
{
    usbd_unit_send_setup(req);
    if (g_usbd_dcd.in_ep[0].stalled || g_usbd_dcd.out_ep[0].stalled) {
        return VSF_ERR_FAIL;
    }
    if (req->wLength > 0u) {
        CHECK(g_usbd_dcd.out_ep[0].armed);
        usbd_unit_send_ep_out(0, in_data, in_len);
        if (g_usbd_dcd.in_ep[0].stalled || g_usbd_dcd.out_ep[0].stalled) {
            return VSF_ERR_FAIL;
        }
    }
    usbd_unit_send_status();
    return VSF_ERR_NONE;
}
