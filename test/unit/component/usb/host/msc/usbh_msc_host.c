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
#include "./usbh_msc_host.h"
#include "kernel/vsf_os.h"

#include <stdio.h>
#include <string.h>

#define __USBH_UNIT_PRIORITIES  2u
#define __USBH_UNIT_EVTQ_TASK   0u
#define __USBH_UNIT_EVTQ_KERN   1u
#define __USBH_UNIT_EVT_NODES   64u

extern vsf_err_t vsf_kernel_start(void);
extern void vsf_kernel_init(const vsf_kernel_cfg_t *cfg);
extern vsf_evtq_t *__vsf_set_cur_evtq(vsf_evtq_t *queue);

static vsf_evtq_t __evtqs[__USBH_UNIT_PRIORITIES];
static vsf_evt_node_t __evt_nodes[__USBH_UNIT_EVT_NODES];
static vsf_evt_node_t *__free_evt_node = NULL;
static bool __runnable[__USBH_UNIT_PRIORITIES];
static uint32_t __irq_depth = 0u;
static uint32_t __sched_depth = 0u;
static uint64_t __clock_tick = 1u;

usbh_mock_hcd_state_t g_usbh_mock;

void vsf_usbh_msc_unit_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    fflush(stderr);
    _Exit(1);
}

void *__vsf_unit_usbh_malloc(uint_fast32_t size)
{
    return malloc((size_t)size);
}

void *__vsf_unit_usbh_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    return malloc((size_t)size);
}

void __vsf_unit_usbh_free(void *buffer)
{
    free(buffer);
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
    VSF_TEST_ASSERT(__irq_depth == ((uint32_t)level + 1u));
    __irq_depth = (uint32_t)level;
    return (vsf_gint_state_t)__irq_depth;
}

vsf_sched_lock_status_t vsf_forced_sched_lock(void)
{
    return (vsf_sched_lock_status_t)__sched_depth++;
}

void vsf_forced_sched_unlock(vsf_sched_lock_status_t level)
{
    VSF_TEST_ASSERT(__sched_depth == ((uint32_t)level + 1u));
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
    VSF_TEST_ASSERT((uint32_t)priority < __USBH_UNIT_PRIORITIES);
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
    VSF_TEST_ASSERT(node != NULL);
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
    VSF_TEST_ASSERT(frame != NULL);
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
        VSF_TEST_ASSERT(budget-- > 0u);
        __runnable[prio] = false;
        vsf_evtq_t *old = __vsf_set_cur_evtq(&__evtqs[prio]);
        vsf_evtq_poll(&__evtqs[prio]);
        __vsf_set_cur_evtq(old);
        VSF_TEST_ASSERT((__irq_depth == 0u) && (__sched_depth == 0u));
    }
}

void usbh_msc_host_pump(void)
{
    for (uint32_t pass = 0u; pass < 16u; pass++) {
        if (!__runnable[__USBH_UNIT_EVTQ_KERN] && !__runnable[__USBH_UNIT_EVTQ_TASK]) {
            break;
        }
        __pump_prio(__USBH_UNIT_EVTQ_KERN);
        __pump_prio(__USBH_UNIT_EVTQ_TASK);
    }
}

void usbh_msc_host_boot(void)
{
    __irq_depth = 0u;
    __sched_depth = 0u;
    __clock_tick = 1u;
    __free_evt_node = NULL;
    memset(__evt_nodes, 0, sizeof(__evt_nodes));
    for (uint32_t i = 0u; i < __USBH_UNIT_EVT_NODES; i++) {
        __vsf_os_free_evt_node(&__evt_nodes[i]);
    }
    for (uint32_t p = 0u; p < __USBH_UNIT_PRIORITIES; p++) {
        __runnable[p] = false;
        vsf_evtq_init(&__evtqs[p]);
    }
    const vsf_kernel_cfg_t cfg = { __USBH_UNIT_PRIORITIES, __USBH_UNIT_PRIORITIES };
    vsf_kernel_init(&cfg);
    VSF_TEST_ASSERT(vsf_kernel_start() == VSF_ERR_NONE);
    __vsf_set_cur_evtq(&__evtqs[__USBH_UNIT_EVTQ_TASK]);
    usbh_msc_host_pump();
}

void vsf_scsi_on_new(vk_scsi_t *scsi)
{
    g_usbh_mock.scsi_new_cnt++;
    g_usbh_mock.last_scsi_new = scsi;
}

void vsf_scsi_on_delete(vk_scsi_t *scsi)
{
    g_usbh_mock.scsi_del_cnt++;
    g_usbh_mock.last_scsi_del = scsi;
}

static vsf_err_t __mock_init_evthandler(vsf_eda_t *eda, vsf_evt_t evt, vk_usbh_hcd_t *hcd)
{
    (void)eda;
    (void)evt;
    (void)hcd;
    return VSF_ERR_NONE;
}

static vk_usbh_hcd_urb_t *__mock_alloc_urb(vk_usbh_hcd_t *hcd)
{
    (void)hcd;
    g_usbh_mock.alloc_urb_cnt++;
    return (vk_usbh_hcd_urb_t *)calloc(1, sizeof(vk_usbh_hcd_urb_t));
}

static void __mock_free_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb_hcd)
{
    (void)hcd;
    if (urb_hcd != NULL) {
        for (uint32_t i = 0u; i < g_usbh_mock.submitted_count; i++) {
            if (g_usbh_mock.submitted_urbs[i] == urb_hcd) {
                for (uint32_t j = i; j + 1u < g_usbh_mock.submitted_count; j++) {
                    g_usbh_mock.submitted_urbs[j] = g_usbh_mock.submitted_urbs[j + 1u];
                }
                g_usbh_mock.submitted_count--;
                break;
            }
        }
        urb_hcd->pipe.is_submitted = false;
        if (urb_hcd->transfer_flags & __URB_NEED_FREE) {
            if ((urb_hcd->buffer != NULL) && (urb_hcd->free_buffer != NULL)) {
                urb_hcd->free_buffer(urb_hcd->free_buffer_param);
            }
            g_usbh_mock.free_urb_cnt++;
            free(urb_hcd);
        }
    }
}

static vsf_err_t __mock_submit_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb_hcd)
{
    (void)hcd;
    g_usbh_mock.submit_urb_cnt++;
    if (g_usbh_mock.fail_next_submit) {
        g_usbh_mock.fail_next_submit = false;
        g_usbh_mock.submit_fail_cnt++;
        return g_usbh_mock.next_submit_err != VSF_ERR_NONE ? g_usbh_mock.next_submit_err : VSF_ERR_FAIL;
    }

    VSF_TEST_ASSERT(g_usbh_mock.submitted_count < USBH_MOCK_MAX_URBS);
    g_usbh_mock.submitted_urbs[g_usbh_mock.submitted_count++] = urb_hcd;
    return VSF_ERR_NONE;
}

static vsf_err_t __mock_realloc_urb(vk_usbh_hcd_t *hcd, vk_usbh_hcd_urb_t *urb_hcd)
{
    (void)hcd;
    (void)urb_hcd;
    return VSF_ERR_NONE;
}

static uint_fast16_t __mock_get_frame_number(vk_usbh_hcd_t *hcd)
{
    (void)hcd;
    return 10u;
}

const vk_usbh_hcd_drv_t g_usbh_mock_hcd_drv = {
    .init_evthandler  = __mock_init_evthandler,
    .alloc_urb        = __mock_alloc_urb,
    .free_urb         = __mock_free_urb,
    .submit_urb       = __mock_submit_urb,
    .relink_urb       = __mock_realloc_urb,
    .get_frame_number = __mock_get_frame_number,
};

void usbh_msc_host_reset(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_ifs_t *ifs)
{
    usbh_msc_host_boot();
    memset(&g_usbh_mock, 0, sizeof(g_usbh_mock));
    memset(usbh, 0, sizeof(*usbh));
    memset(dev, 0, sizeof(*dev));
    memset(ifs, 0, sizeof(*ifs));

    usbh->drv = &g_usbh_mock_hcd_drv;
    vsf_slist_init(&usbh->class_list);
    vsf_bitmap_reset(&usbh->device_bitmap, VSF_USBH_CFG_MAX_DEVICE);
    vsf_bitmap_set(&usbh->device_bitmap, 0);

    dev->devnum = 2u;
    dev->speed = USB_SPEED_HIGH;
    dev->num_of_ifs = 1u;
    dev->ifs = ifs;
    __vsf_eda_crit_npb_init(&dev->ep0.crit);
    dev->ep0.urb.pipe = vk_usbh_get_pipe(dev, 0, USB_ENDPOINT_XFER_CONTROL, 64);
    VSF_TEST_ASSERT_ERR_NONE(vk_usbh_alloc_urb(usbh, dev, &dev->ep0.urb));
    dev->ep0.urb.urb_hcd->dev_hcd = &dev->use_as__vk_usbh_hcd_dev_t;
    dev->is_ep0_rdy = true;
}

vk_usbh_hcd_urb_t *usbh_msc_pop_submitted(void)
{
    if (g_usbh_mock.submitted_count == 0u) {
        return NULL;
    }
    vk_usbh_hcd_urb_t *u = g_usbh_mock.submitted_urbs[0];
    for (uint32_t i = 0u; i + 1u < g_usbh_mock.submitted_count; i++) {
        g_usbh_mock.submitted_urbs[i] = g_usbh_mock.submitted_urbs[i + 1u];
    }
    g_usbh_mock.submitted_count--;
    return u;
}

void usbh_msc_complete_urb(vk_usbh_hcd_urb_t *urb_hcd, int16_t status, uint32_t actual_length)
{
    VSF_TEST_ASSERT(urb_hcd != NULL);
    urb_hcd->pipe.is_submitted = false;
    urb_hcd->status = status;
    urb_hcd->actual_length = actual_length;
    vk_usbh_hcd_urb_complete(urb_hcd);
    usbh_msc_host_pump();
}
