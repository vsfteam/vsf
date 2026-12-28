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

#define __VSF_USBH_CLASS_IMPLEMENT_CLASS__
#include "vsf.h"

vk_usbh_pipe_t vk_usbh_urb_get_pipe(vk_usbh_urb_t *urb)
{
    return urb->pipe;
}

#include "shell/sys/linux/vsf_linux.h"
#include <unistd.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

extern void * vsf_linux_core_host_malloc(size_t size);
extern void * vsf_linux_core_host_realloc(void *ptr, size_t size);
extern void vsf_linux_core_host_free(void *ptr);
extern int vsf_linux_core_host_vsnprintf(char *buf, size_t size, const char *fmt, va_list ap);

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/
/*============================ LOCAL VARIABLES ===============================*/

static uint32_t __s_irq_depth = 0;
static uint32_t __s_sched_depth = 0;
static vsf_systimer_tick_t __s_tick = 0;
static size_t __s_heap_allocs = 0;
static size_t __s_heap_frees = 0;

static vsf_err_t __s_usbh_submit_result = VSF_ERR_NONE;
static vsf_eda_t *__s_last_posted_eda = NULL;
static vsf_evt_t __s_last_posted_evt = VSF_EVT_INVALID;
static uint32_t __s_usbh_unregister_cnt = 0;
static uint32_t __s_usbh_free_urb_cnt = 0;

static uint32_t __s_mouse_evt_cnt = 0;
static vk_mouse_evt_t __s_last_mouse_evt;
static uint32_t __s_ts_evt_cnt = 0;
static vk_touchscreen_evt_t __s_last_ts_evt;

static vsf_eda_t __s_dummy_eda;
static vsf_eda_t *__s_cur_eda = &__s_dummy_eda;

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

void vsf_linux_core_test_reset_stubs(void)
{
    __s_irq_depth = 0;
    __s_sched_depth = 0;
    __s_tick = 0;
    __s_usbh_submit_result = VSF_ERR_NONE;
    __s_last_posted_eda = NULL;
    __s_last_posted_evt = VSF_EVT_INVALID;
    __s_usbh_unregister_cnt = 0;
    __s_usbh_free_urb_cnt = 0;
    __s_mouse_evt_cnt = 0;
    memset(&__s_last_mouse_evt, 0, sizeof(__s_last_mouse_evt));
    __s_ts_evt_cnt = 0;
    memset(&__s_last_ts_evt, 0, sizeof(__s_last_ts_evt));
    __s_cur_eda = &__s_dummy_eda;
}

void vsf_linux_core_test_set_tick(vsf_systimer_tick_t tick)
{
    __s_tick = tick;
}

uint32_t vsf_linux_core_test_get_irq_depth(void)
{
    return __s_irq_depth;
}

void vsf_linux_core_test_reset_heap_counters(void)
{
    __s_heap_allocs = 0;
    __s_heap_frees = 0;
}

size_t vsf_linux_core_test_get_heap_live(void)
{
    return __s_heap_allocs - __s_heap_frees;
}

void vsf_linux_core_test_set_usbh_submit_result(vsf_err_t err)
{
    __s_usbh_submit_result = err;
}

vsf_eda_t * vsf_linux_core_test_get_last_posted_eda(vsf_evt_t *evt_out)
{
    if (evt_out != NULL) {
        *evt_out = __s_last_posted_evt;
    }
    return __s_last_posted_eda;
}

uint32_t vsf_linux_core_test_get_usbh_unregister_cnt(void)
{
    return __s_usbh_unregister_cnt;
}

uint32_t vsf_linux_core_test_get_usbh_free_urb_cnt(void)
{
    return __s_usbh_free_urb_cnt;
}

uint32_t vsf_linux_core_test_get_mouse_evt_cnt(vk_mouse_evt_t *out)
{
    if (out != NULL) {
        *out = __s_last_mouse_evt;
    }
    return __s_mouse_evt_cnt;
}

uint32_t vsf_linux_core_test_get_ts_evt_cnt(vk_touchscreen_evt_t *out)
{
    if (out != NULL) {
        *out = __s_last_ts_evt;
    }
    return __s_ts_evt_cnt;
}

/* --- Arch & systimer stubs --- */

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return (vsf_gint_state_t)(__s_irq_depth++ != 0u);
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    if (__s_irq_depth > 0u) {
        __s_irq_depth--;
    }
    return level;
}

vsf_sched_lock_status_t vsf_forced_sched_lock(void)
{
    return (vsf_sched_lock_status_t)__s_sched_depth++;
}

void vsf_forced_sched_unlock(vsf_sched_lock_status_t origlevel)
{
    __s_sched_depth = (uint32_t)origlevel;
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

vsf_systimer_tick_t vsf_systimer_get(void)
{
    return __s_tick;
}

vsf_systimer_tick_t vsf_systimer_get_tick(void)
{
    return __s_tick;
}

int_fast8_t vsf_msb32(uint_fast32_t a)
{
    int_fast8_t i = 31;
    while (i >= 0) {
        if ((a & ((uint_fast32_t)1 << i)) != 0) {
            return i;
        }
        i--;
    }
    return -1;
}

bool vsf_systimer_is_due(vsf_systimer_tick_t due)
{
    return __s_tick >= due;
}

vsf_systimer_tick_t vsf_systimer_get_duration(vsf_systimer_tick_t from, vsf_systimer_tick_t to)
{
    return to - from;
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (vsf_systimer_tick_t)time_ms;
}

vsf_systimer_tick_t vsf_systimer_us_to_tick(uint_fast32_t time_us)
{
    return (vsf_systimer_tick_t)time_us;
}

vsf_systimer_tick_t vsf_systimer_tick_to_ms(vsf_systimer_tick_t tick)
{
    return tick;
}

vsf_systimer_tick_t vsf_systimer_tick_to_us(vsf_systimer_tick_t tick)
{
    return tick;
}

/* --- Heap stubs --- */

void * __vsf_heap_malloc_aligned_imp(vsf_heap_t *heap, uint_fast32_t size, uint_fast32_t alignment)
{
    (void)heap;
    (void)alignment;
    void *ptr = vsf_linux_core_host_malloc(size);
    if (ptr != NULL) {
        __s_heap_allocs++;
    }
    return ptr;
}

void * __vsf_heap_realloc_aligned_imp(vsf_heap_t *heap, void *buffer, uint_fast32_t size, uint_fast32_t alignment)
{
    (void)heap;
    (void)alignment;
    if (buffer == NULL) {
        return __vsf_heap_malloc_aligned_imp(heap, size, alignment);
    }
    return vsf_linux_core_host_realloc(buffer, size);
}

void __vsf_heap_free_imp(vsf_heap_t *heap, void *buffer)
{
    (void)heap;
    if (buffer != NULL) {
        __s_heap_frees++;
        vsf_linux_core_host_free(buffer);
    }
}

void * vsf_heap_malloc_imp(uint_fast32_t size)
{
    return __vsf_heap_malloc_aligned_imp(NULL, size, 1);
}

void vsf_heap_free_imp(void *buffer)
{
    __vsf_heap_free_imp(NULL, buffer);
}

uint_fast32_t __vsf_heap_size_imp(vsf_heap_t *heap, void *buffer)
{
    (void)heap;
    (void)buffer;
    return 0;
}

/* --- Kernel EDA / thread / sync stubs --- */

vsf_eda_t * vsf_eda_get_cur(void)
{
    return __s_cur_eda;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt)
{
    __s_last_posted_eda = this_ptr;
    __s_last_posted_evt = evt;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt_ex(vsf_eda_t *this_ptr, vsf_evt_t evt, bool force)
{
    (void)force;
    return vsf_eda_post_evt(this_ptr, evt);
}

vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t pri, vsf_eda_feature_t feature)
{
    (void)this_ptr;
    (void)pri;
    (void)feature;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_init(vsf_sync_t *this_ptr, uint_fast16_t cur, uint_fast16_t max)
{
    memset(this_ptr, 0, sizeof(*this_ptr));
    this_ptr->cur_union.bits.cur = cur;
    this_ptr->max_union.bits.max = max;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_increase_ex(vsf_sync_t *this_ptr, vsf_eda_t *eda)
{
    (void)this_ptr;
    (void)eda;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_increase(vsf_sync_t *this_ptr)
{
    (void)this_ptr;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_increase_isr(vsf_sync_t *this_ptr)
{
    (void)this_ptr;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_sync_decrease_ex(vsf_sync_t *this_ptr, vsf_timeout_tick_t timeout, vsf_eda_t *eda)
{
    (void)this_ptr;
    (void)timeout;
    (void)eda;
    return VSF_ERR_NONE;
}

vsf_sync_reason_t vsf_eda_sync_get_reason(vsf_sync_t *this_ptr, vsf_evt_t evt)
{
    (void)this_ptr;
    (void)evt;
    return VSF_SYNC_GET;
}

void vsf_eda_sync_cancel(vsf_sync_t *this_ptr)
{
    (void)this_ptr;
}

vsf_err_t vsf_eda_mutex_enter_ex(vsf_mutex_t *this_ptr, vsf_timeout_tick_t timeout, vsf_eda_t *eda)
{
    (void)this_ptr;
    (void)timeout;
    (void)eda;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_thread_start(vsf_thread_t *this_ptr, vsf_thread_cb_t *cb, vsf_prio_t priority)
{
    (void)this_ptr;
    (void)cb;
    (void)priority;
    return VSF_ERR_NONE;
}

vsf_evt_t vsf_thread_wait(void)
{
    return VSF_EVT_USER;
}

void vsf_thread_wfe(vsf_evt_t evt)
{
    (void)evt;
}

void vsf_thread_delay(vsf_systimer_tick_t tick)
{
    (void)tick;
}

vsf_sync_reason_t __vsf_thread_wait_for_sync(vsf_sync_t *sync, vsf_timeout_tick_t timeout)
{
    (void)sync;
    (void)timeout;
    return VSF_SYNC_GET;
}

ssize_t strscpy(char *dest, const char *src, size_t n)
{
    if ((dest == NULL) || (src == NULL) || (n == 0)) {
        return -1;
    }
    size_t i = 0;
    while ((i + 1 < n) && (src[i] != '\0')) {
        dest[i] = src[i];
        i++;
    }
    dest[i] = '\0';
    return (src[i] == '\0') ? (ssize_t)i : -1;
}

/* --- Input stubs --- */

void vsf_input_on_mouse(vk_mouse_evt_t *mouse_evt)
{
    __s_mouse_evt_cnt++;
    if (mouse_evt != NULL) {
        __s_last_mouse_evt = *mouse_evt;
    }
}

void vsf_input_on_touchscreen(vk_touchscreen_evt_t *ts_evt)
{
    __s_ts_evt_cnt++;
    if (ts_evt != NULL) {
        __s_last_ts_evt = *ts_evt;
    }
}

void vsf_input_on_gamepad(vk_gamepad_evt_t *gamepad_evt) { (void)gamepad_evt; }
void vsf_input_on_keyboard(vk_keyboard_evt_t *keyboard_evt) { (void)keyboard_evt; }
void vsf_input_on_evt(vk_input_type_t type, vk_input_evt_t *evt) { (void)type; (void)evt; }
void vsf_input_on_new_dev(vk_input_type_t type, void *dev) { (void)type; (void)dev; }
void vsf_input_on_free_dev(vk_input_type_t type, void *dev) { (void)type; (void)dev; }

uint_fast32_t vk_input_update_timestamp(vk_input_timestamp_t *timestamp)
{
    (void)timestamp;
    return 0;
}

/* --- USB host stubs --- */

void vk_usbh_register_class(vk_usbh_t *usbh, vk_usbh_class_t *c)
{
    (void)usbh;
    (void)c;
}

void vk_usbh_unregister_class(vk_usbh_t *usbh, vk_usbh_class_t *c)
{
    (void)usbh;
    (void)c;
    __s_usbh_unregister_cnt++;
}

bool vk_usbh_urb_is_alloced(vk_usbh_urb_t *urb)
{
    return urb->urb_hcd != NULL;
}

vsf_err_t vk_usbh_alloc_urb(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_urb_t *urb)
{
    (void)usbh;
    (void)dev;
    static vk_usbh_hcd_urb_t dummy_hcd_urb;
    urb->urb_hcd = &dummy_hcd_urb;
    return VSF_ERR_NONE;
}

void vk_usbh_free_urb(vk_usbh_t *usbh, vk_usbh_urb_t *urb)
{
    (void)usbh;
    if (urb != NULL) {
        urb->urb_hcd = NULL;
    }
    __s_usbh_free_urb_cnt++;
}

void vk_usbh_urb_set_pipe(vk_usbh_urb_t *urb, vk_usbh_pipe_t pipe)
{
    (void)urb;
    (void)pipe;
}

void vk_usbh_urb_set_buffer(vk_usbh_urb_t *urb, void *buffer, uint_fast32_t size)
{
    (void)urb;
    (void)buffer;
    (void)size;
}

vsf_err_t vk_usbh_submit_urb(vk_usbh_t *usbh, vk_usbh_urb_t *urb)
{
    (void)usbh;
    (void)urb;
    return __s_usbh_submit_result;
}

vsf_err_t vk_usbh_submit_urb_ex(vk_usbh_t *usbh, vk_usbh_urb_t *urb, uint_fast16_t flags, vsf_eda_t *eda)
{
    (void)usbh;
    (void)urb;
    (void)flags;
    (void)eda;
    return __s_usbh_submit_result;
}

void vk_usbh_unlink_urb(vk_usbh_t *usbh, vk_usbh_urb_t *urb) { (void)usbh; (void)urb; }
void vk_usbh_urb_prepare(vk_usbh_urb_t *urb, vk_usbh_dev_t *dev, struct usb_endpoint_desc_t *ep) { (void)urb; (void)dev; (void)ep; }
int_fast16_t vk_usbh_urb_get_status(vk_usbh_urb_t *urb) { (void)urb; return URB_OK; }
uint_fast32_t vk_usbh_urb_get_actual_length(vk_usbh_urb_t *urb) { (void)urb; return 0; }
vsf_err_t vk_usbh_control_msg(vk_usbh_t *usbh, vk_usbh_dev_t *dev, struct usb_ctrlrequest_t *req) { (void)usbh; (void)dev; (void)req; return VSF_ERR_NONE; }
void vk_usbh_reset_dev(vk_usbh_t *usbh, vk_usbh_dev_t *dev) { (void)usbh; (void)dev; }
bool vk_usbh_is_dev_resetting(vk_usbh_t *usbh, vk_usbh_dev_t *dev) { (void)usbh; (void)dev; return false; }
vsf_err_t vk_usbh_set_interface(vk_usbh_t *usbh, vk_usbh_dev_t *dev, uint_fast8_t ifnum, uint_fast8_t alt) { (void)usbh; (void)dev; (void)ifnum; (void)alt; return VSF_ERR_NONE; }
vsf_err_t vk_usbh_clear_endpoint_halt(vk_usbh_t *usbh, vk_usbh_dev_t *dev, uint_fast8_t ep) { (void)usbh; (void)dev; (void)ep; return VSF_ERR_NONE; }
void vk_usbh_remove_interface(vk_usbh_t *usbh, vk_usbh_dev_t *dev, vk_usbh_ifs_t *ifs) { (void)usbh; (void)dev; (void)ifs; }

void * vsf_eda_get_cur_msg(void)
{
    return NULL;
}

uintptr_t vsf_thread_wait_for_msg(void)
{
    return 0;
}

usb_endpoint_desc_t * vk_usbh_get_next_ep_descriptor(usb_endpoint_desc_t *desc_ep, uint_fast16_t size)
{
    (void)desc_ep; (void)size;
    return NULL;
}

uint32_t __vk_usbh_get_pipe_value(vk_usbh_dev_t *dev, uint8_t endpoint, uint8_t type, uint16_t size)
{
    (void)dev; (void)endpoint; (void)type; (void)size;
    return 0;
}

int vsnprintf(char *str, size_t size, const char *format, va_list ap)
{
    return vsf_linux_core_host_vsnprintf(str, size, format, ap);
}

int pthread_create(pthread_t *tidp, const pthread_attr_t *attr, void *(*start_rtn)(void *), void *arg)
{
    (void)tidp; (void)attr; (void)start_rtn; (void)arg;
    return 0;
}

int open(const char *pathname, int flags, ...) { (void)pathname; (void)flags; return -1; }
int openat(int dirfd, const char *pathname, int flags, ...) { (void)dirfd; (void)pathname; (void)flags; return -1; }
int close(int fd) { (void)fd; return 0; }
off_t lseek(int fd, off_t offset, int whence) { (void)fd; (void)offset; (void)whence; return 0; }
ssize_t read(int fd, void *buf, size_t count) { (void)fd; (void)buf; (void)count; return 0; }

void vsf_linux_trigger_init(vsf_linux_trigger_t *trig) { (void)trig; }
int vsf_linux_trigger_pend(vsf_linux_trigger_t *trig, vsf_timeout_tick_t timeout) { (void)trig; (void)timeout; return 0; }
void vsf_linux_trigger_signal(vsf_linux_trigger_t *trig, int sig) { (void)trig; (void)sig; }
