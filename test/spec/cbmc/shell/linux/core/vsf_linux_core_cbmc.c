/* @cbmc-json {"name": "vsf_linux_core", "group": "shell", "cfg_dir": "test/spec/cbmc/shell/linux/core/cfg", "sources": ["source/utilities/template/vsf_list.c", "source/utilities/template/vsf_bitmap.c"], "flags": ["-std=gnu11", "-Isource/shell/sys/linux/include", "-Isource/shell/sys/linux/include/simple_libc", "-D__LINUX__", "-D__CPU_X64__"], "unwind": 8, "lower_plooc": true, "mutants": [{"name": "revert_80211_floor_10", "file": "source/shell/sys/linux/kernel/core/80211/vsf_linux_core_80211.c", "find": "if (skb->len < sizeof(fc)) {", "replace": "if (skb->len < 10) {"}, {"name": "revert_sound_dma_bytes_reset", "file": "source/shell/sys/linux/kernel/core/sound/vsf_linux_core_sound.c", "find": "    runtime->dma_area = NULL;\n    runtime->dma_bytes = 0;", "replace": "    runtime->dma_area = NULL;"}, {"name": "revert_sound_card_free", "file": "source/shell/sys/linux/kernel/core/sound/vsf_linux_core_sound.c", "find": "void snd_card_free(struct snd_card *card)\n{\n    kfree(card);\n}", "replace": "void snd_card_free(struct snd_card *card)\n{\n}"}, {"name": "revert_usb_ep_reverse_oob", "file": "source/shell/sys/linux/kernel/core/usb/vsf_linux_core_usb.c", "find": "for (int i = alt->desc.bNumEndpoints - 1; i >= 0; --i)", "replace": "for (int i = alt->desc.bNumEndpoints; i >= 0; --i)"}, {"name": "revert_ida_min_le_max", "file": "source/shell/sys/linux/kernel/core/vsf_linux_core.c", "find": "if (__min_to_avoid_conflict <= __max_to_avoid_conflict)", "replace": "if (__min_to_avoid_conflict < __max_to_avoid_conflict)"}]} */
/* Direct-link CBMC bounded proof for PR #411 real source files:
 *   - source/shell/sys/linux/kernel/core/80211/vsf_linux_core_80211.c
 *   - source/shell/sys/linux/kernel/core/sound/vsf_linux_core_sound.c
 *   - source/shell/sys/linux/kernel/core/usb/vsf_linux_core_usb.c
 *   - source/shell/sys/linux/kernel/core/vsf_linux_core.c
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define __VSF_USBH_CLASS_IMPLEMENT_CLASS__
#include "vsf.h"
#include "shell/sys/linux/vsf_linux.h"
#include <pthread.h>
#include <simple_libc/time.h>

static uint32_t __cbmc_irq_depth = 0;
static size_t __cbmc_live_allocs = 0;
static vsf_systimer_tick_t __cbmc_tick = 100;
static vsf_eda_t __cbmc_cur_eda;
static vsf_eda_t *__cbmc_last_posted_eda = NULL;
static vsf_evt_t __cbmc_last_posted_evt = VSF_EVT_INVALID;
static vsf_err_t __cbmc_submit_err = VSF_ERR_FAIL;

vsf_gint_state_t vsf_disable_interrupt(void) { __cbmc_irq_depth++; return 1; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t s) { if (__cbmc_irq_depth > 0) __cbmc_irq_depth--; return s; }
vsf_sched_lock_status_t vsf_eda_sched_lock(void) { return 0; }
void vsf_eda_sched_unlock(vsf_sched_lock_status_t orig) { (void)orig; }
vsf_systimer_tick_t vsf_systimer_get_tick(void) { return __cbmc_tick; }
vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t ms) { return (vsf_systimer_tick_t)ms; }
vsf_systimer_tick_t vsf_systimer_us_to_tick(uint_fast32_t us) { return (vsf_systimer_tick_t)us; }
vsf_eda_t * vsf_eda_get_cur(void) { return &__cbmc_cur_eda; }
vsf_err_t __vsf_eda_init(vsf_eda_t *pthis, vsf_prio_t prio, vsf_eda_feature_t f) { (void)pthis; (void)prio; (void)f; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_post_evt(vsf_eda_t *pthis, vsf_evt_t evt) { __cbmc_last_posted_eda = pthis; __cbmc_last_posted_evt = evt; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_sync_init(vsf_sync_t *pthis, uint_fast16_t cur, uint_fast16_t max) { (void)pthis; (void)cur; (void)max; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_sync_increase_isr(vsf_sync_t *pthis) { (void)pthis; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_sync_increase(vsf_sync_t *pthis) { (void)pthis; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_sync_decrease(vsf_sync_t *pthis, vsf_timeout_tick_t t) { (void)pthis; (void)t; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_sync_decrease_ex(vsf_sync_t *pthis, vsf_timeout_tick_t t, vsf_eda_t *e) { (void)pthis; (void)t; (void)e; return VSF_ERR_NONE; }
vsf_sync_reason_t vsf_eda_sync_get_reason(vsf_sync_t *pthis, vsf_evt_t evt) { (void)pthis; (void)evt; return VSF_SYNC_GET; }
vsf_evt_t vsf_thread_wait(void) { return VSF_EVT_USER; }
void vsf_thread_wfe(vsf_evt_t evt) { (void)evt; }
void vsf_thread_delay(vsf_systimer_tick_t ticks) { (void)ticks; }
void * vsf_eda_get_cur_msg(void) { return NULL; }
int_fast8_t __vsf_arch_ffz(uintalu_t v)
{
    uint64_t inv = ~(uint64_t)v;
    if (inv == 0u) {
        return -1;
    }
    int_fast8_t n = 0;
    if ((inv & 0xFFFFFFFFULL) == 0u) { n += 32; inv >>= 32; }
    if ((inv & 0xFFFFULL) == 0u)     { n += 16; inv >>= 16; }
    if ((inv & 0xFFULL) == 0u)       { n += 8;  inv >>= 8;  }
    if ((inv & 0xFULL) == 0u)        { n += 4;  inv >>= 4;  }
    if ((inv & 0x3ULL) == 0u)        { n += 2;  inv >>= 2;  }
    if ((inv & 0x1ULL) == 0u)        { n += 1; }
    return (n < (int_fast8_t)(sizeof(uintalu_t) * 8)) ? n : -1;
}

#undef malloc
#undef calloc
#undef free
extern void *malloc(size_t);
extern void free(void *);

void * vsf_linux_process_heap_malloc(vsf_linux_process_t *p, size_t size)
{
    (void)p;
    void *ptr = malloc(size ? size : 1u);
    __CPROVER_assume(ptr != NULL);
    __cbmc_live_allocs++;
    return ptr;
}
void * vsf_linux_process_heap_malloc_aligned(vsf_linux_process_t *p, size_t size, size_t a)
{
    (void)a;
    return vsf_linux_process_heap_malloc(p, size);
}
void * vsf_linux_process_heap_calloc(vsf_linux_process_t *p, size_t n, size_t size)
{
    (void)p;
    size_t tot = n * size;
    void *ptr = malloc(tot ? tot : 1u);
    __CPROVER_assume(ptr != NULL);
    memset(ptr, 0, tot ? tot : 1u);
    __cbmc_live_allocs++;
    return ptr;
}
void vsf_linux_process_heap_free(vsf_linux_process_t *p, void *ptr)
{
    (void)p;
    if (ptr != NULL) {
        __CPROVER_assert(__cbmc_live_allocs > 0, "no double free");
        __cbmc_live_allocs--;
        free(ptr);
    }
}
void * vsf_heap_malloc_imp(uint_fast32_t size) { return vsf_linux_process_heap_malloc(NULL, size); }
void * vsf_heap_malloc_aligned_imp(uint_fast32_t size, uint_fast32_t alignment) { (void)alignment; return vsf_linux_process_heap_malloc(NULL, size); }
void vsf_heap_free_imp(void *ptr) { vsf_linux_process_heap_free(NULL, ptr); }
void * vsf_linux_malloc_res(size_t size) { return vsf_linux_process_heap_malloc(NULL, size); }
void vsf_linux_free_res(void *ptr) { vsf_linux_process_heap_free(NULL, ptr); }
ssize_t strscpy(char *dst, const char *src, size_t count)
{
    if (count == 0u) {
        return -7;
    }
    size_t i = 0u;
    while ((i + 1u < count) && (src[i] != '\0')) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
    return (ssize_t)i;
}
int pthread_create(pthread_t *t, const pthread_attr_t *a, void *(*fn)(void *), void *arg) { (void)t; (void)a; (void)fn; (void)arg; return 0; }
int pthread_mutex_init(pthread_mutex_t *m, const pthread_mutexattr_t *a) { (void)m; (void)a; return 0; }
int pthread_mutex_lock(pthread_mutex_t *m) { (void)m; return 0; }
int pthread_mutex_unlock(pthread_mutex_t *m) { (void)m; return 0; }
int usleep(useconds_t us) { (void)us; return 0; }
int vsnprintf(char *buf, size_t size, const char *fmt, va_list ap) { (void)fmt; (void)ap; if (size) buf[0] = '\0'; return 0; }
unsigned long long strtoull(const char *s, char **e, int b) { (void)s; (void)e; (void)b; return 0; }
long long strtoll(const char *s, char **e, int b) { (void)s; (void)e; (void)b; return 0; }
size_t strlcpy(char *dst, const char *src, size_t dsize) { (void)src; if (dsize) dst[0] = '\0'; return 0; }
int clock_gettime(clockid_t id, struct timespec *tp) { (void)id; tp->tv_sec = 0; tp->tv_nsec = 0; return 0; }
int gettimeofday(struct timeval *tv, struct timezone *tz) { (void)tz; tv->tv_sec = 0; tv->tv_usec = 0; return 0; }
int getrandom(void *buf, size_t buflen, unsigned int flags) { (void)buf; (void)buflen; (void)flags; return 0; }

vk_usbh_pipe_t vk_usbh_urb_get_pipe(vk_usbh_urb_t *urb) { return urb->pipe; }
bool vk_usbh_urb_is_alloced(vk_usbh_urb_t *urb) { return urb->urb_hcd != NULL; }
vsf_err_t vk_usbh_alloc_urb(vk_usbh_t *u, vk_usbh_dev_t *d, vk_usbh_urb_t *urb) { (void)u; (void)d; urb->urb_hcd = (vk_usbh_hcd_urb_t *)1; return VSF_ERR_NONE; }
void vk_usbh_free_urb(vk_usbh_t *u, vk_usbh_urb_t *urb) { (void)u; urb->urb_hcd = NULL; }
void vk_usbh_urb_set_pipe(vk_usbh_urb_t *urb, vk_usbh_pipe_t p) { urb->pipe = p; }
void vk_usbh_urb_set_buffer(vk_usbh_urb_t *urb, void *b, uint_fast32_t l) { (void)urb; (void)b; (void)l; }
vsf_err_t vk_usbh_submit_urb_ex(vk_usbh_t *u, vk_usbh_urb_t *urb, uint_fast16_t f, vsf_eda_t *e) { (void)u; (void)urb; (void)f; (void)e; return __cbmc_submit_err; }
void vk_usbh_unlink_urb(vk_usbh_t *u, vk_usbh_urb_t *urb) { (void)u; (void)urb; }
void vk_usbh_register_class(vk_usbh_t *u, vk_usbh_class_t *c) { (void)u; (void)c; }
void vk_usbh_unregister_class(vk_usbh_t *u, vk_usbh_class_t *c) { (void)u; (void)c; }
int_fast16_t vk_usbh_urb_get_status(vk_usbh_urb_t *urb) { (void)urb; return 0; }
uint_fast32_t vk_usbh_urb_get_actual_length(vk_usbh_urb_t *urb) { (void)urb; return 0; }
vsf_err_t vk_usbh_control_msg(vk_usbh_t *u, vk_usbh_dev_t *d, struct usb_ctrlrequest_t *r) { (void)u; (void)d; (void)r; return VSF_ERR_NONE; }
void vk_usbh_urb_prepare(vk_usbh_urb_t *urb, vk_usbh_dev_t *d, struct usb_endpoint_desc_t *e) { (void)urb; (void)d; (void)e; }
vsf_err_t vk_usbh_submit_urb(vk_usbh_t *u, vk_usbh_urb_t *urb) { (void)u; (void)urb; return VSF_ERR_NONE; }
void vk_usbh_reset_dev(vk_usbh_t *u, vk_usbh_dev_t *d) { (void)u; (void)d; }
bool vk_usbh_is_dev_resetting(vk_usbh_t *u, vk_usbh_dev_t *d) { (void)u; (void)d; return false; }
struct usb_endpoint_desc_t * vk_usbh_get_next_ep_descriptor(struct usb_endpoint_desc_t *e, uint_fast16_t s) { (void)e; (void)s; return NULL; }

#include "shell/sys/linux/kernel/core/80211/vsf_linux_core_80211.c"
#include "shell/sys/linux/kernel/core/sound/vsf_linux_core_sound.c"
#include "shell/sys/linux/kernel/core/usb/vsf_linux_core_usb.c"
#include "shell/sys/linux/kernel/core/vsf_linux_core.c"

static void __cbmc_verify_80211(void)
{
    uint8_t raw[32] = { 0 };
    uint16_t fc_sym;
    unsigned int len_sym;
    __CPROVER_assume(len_sym <= 30u);

    uint8_t *unaligned = raw + 1;
    memcpy(unaligned, &fc_sym, sizeof(fc_sym));
    struct sk_buff skb = { .data = unaligned, .len = len_sym };

    unsigned int got = ieee80211_get_hdrlen_from_skb(&skb);
    if (len_sym < 2u) {
        __CPROVER_assert(got == 0u, "short skb < 2 returns 0");
    } else {
        unsigned int expected = ieee80211_hdrlen(fc_sym);
        __CPROVER_assert(got == ((expected > len_sym) ? 0u : expected), "hdrlen matches");
    }

    /* Concrete 4-byte EXT frame must return 4 (not 0 from old floor 10) */
    __le16 fc_ext = cpu_to_le16(IEEE80211_FTYPE_EXT);
    memcpy(unaligned, &fc_ext, sizeof(fc_ext));
    skb.len = 4u;
    __CPROVER_assert(ieee80211_get_hdrlen_from_skb(&skb) == 4u, "4-byte EXT frame returns 4");
}

static void __cbmc_verify_sound(void)
{
    size_t base = __cbmc_live_allocs;
    struct snd_card *card = NULL;
    __CPROVER_assert(snd_card_new(NULL, 0, "c", NULL, 0, &card) == 0, "snd_card_new ok");
    snd_card_free_when_closed(card);
    __CPROVER_assert(__cbmc_live_allocs == base, "snd_card freed with zero leak");

    struct snd_pcm_runtime rt = { 0 };
    struct snd_pcm_substream ss = { .runtime = &rt };
    __CPROVER_assert(snd_pcm_lib_alloc_vmalloc_buffer(&ss, 64) == 1, "pcm alloc 64");
    __CPROVER_assert(snd_pcm_lib_free_vmalloc_buffer(&ss) == 0, "pcm free");
    __CPROVER_assert(rt.dma_area == NULL && rt.dma_bytes == 0u, "pcm free resets dma_bytes");
    __CPROVER_assert(snd_pcm_lib_alloc_vmalloc_buffer(&ss, 32) == 1, "pcm realloc smaller");
    __CPROVER_assert(rt.dma_area != NULL && rt.dma_bytes == 32u, "pcm realloc fresh");
    __CPROVER_assert(snd_pcm_lib_free_vmalloc_buffer(&ss) == 0, "pcm free 2");
    __CPROVER_assert(__cbmc_live_allocs == base, "pcm zero leak");
}

static void __cbmc_verify_usb(void)
{
    size_t base = __cbmc_live_allocs;
    uint8_t n;
    __CPROVER_assume(n <= 2u);
    struct usb_host_endpoint eps[2] = { 0 };
    if (n == 2u) {
        eps[0].desc.bmAttributes = USB_ENDPOINT_XFER_BULK;
        eps[0].desc.bEndpointAddress = USB_DIR_IN | 1;
        eps[1].desc.bmAttributes = USB_ENDPOINT_XFER_BULK;
        eps[1].desc.bEndpointAddress = USB_DIR_OUT | 2;
    }
    struct usb_host_interface alt = { .desc.bNumEndpoints = n, .endpoint = (n > 0u) ? eps : NULL };
    struct usb_endpoint_descriptor *bin = NULL, *bout = NULL;
    int rc = usb_find_common_endpoints_reverse(&alt, &bin, &bout, NULL, NULL);
    if (n == 2u) {
        __CPROVER_assert(rc == 0 && bin == &eps[0].desc && bout == &eps[1].desc, "ep match");
    } else {
        __CPROVER_assert(rc == -ENXIO, "ep enxo");
    }

    struct usb_device udev = { 0 };
    vk_usbh_dev_t vdev = { 0 };
    udev.__dev = &vdev;
    struct urb *urb = usb_alloc_urb(0, GFP_KERNEL);
    __CPROVER_assert(urb != NULL, "urb alloc");
    urb->dev = &udev;
    vsf_eda_t waiter = { 0 };
    urb->eda_pending = &waiter;
    __CPROVER_assert(usb_submit_urb(urb, GFP_KERNEL) == -EIO, "submit fail");
    __CPROVER_assert(!urb->is_submitted && urb->eda_pending == NULL, "submit rollback");
    __CPROVER_assert(__cbmc_last_posted_eda == &waiter && __cbmc_last_posted_evt == VSF_EVT_USER, "waiter woken");
    usb_free_urb(urb);
    __CPROVER_assert(__cbmc_live_allocs == base, "urb freed zero leak");
}

static void __cbmc_verify_wq_ida(void)
{
    DEFINE_IDA(ida);
    ida_init(&ida);
    __CPROVER_assert(ida_alloc_range(&ida, 0, 0, GFP_KERNEL) == 0, "ida 0..0 ok");
    __CPROVER_assert(ida_alloc_range(&ida, 0, 0, GFP_KERNEL) == -1, "ida 0..0 exhausted");
    __CPROVER_assert(ida_alloc_range(&ida, 32, 32, GFP_KERNEL) == 32, "ida 32..32 ok");
    __CPROVER_assert(ida_alloc_range(&ida, 32, 32, GFP_KERNEL) == -1, "ida 32..32 exhausted");

    struct workqueue_struct wq = { 0 };
    vsf_dlist_init(&wq.work_list);
    vsf_dlist_init(&wq.dwork_list);
    struct delayed_work d1 = { 0 }, d2 = { 0 };
    d1.start_tick = 1;
    d2.start_tick = 9999;
    __cbmc_tick = 100;
    __CPROVER_assert(queue_delayed_work(&wq, &d1, 50), "q d1");
    __CPROVER_assert(queue_delayed_work(&wq, &d2, 10), "q d2");
    __CPROVER_assert(d2.work.entry.next == &d1.work.entry, "d2 sorted ahead of d1");
    struct delayed_work d3 = { 0 };
    __CPROVER_assert(!mod_delayed_work(&wq, &d3, 25), "mod unqueued");
    __CPROVER_assert(__cbmc_irq_depth == 0u, "irq depth balanced");
}

int main(void)
{
    __cbmc_verify_80211();
    __cbmc_verify_sound();
    __cbmc_verify_usb();
    __cbmc_verify_wq_ida();
    return 0;
}
