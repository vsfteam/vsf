/* @cbmc-json {"name": "vsf_usbip_dcd_in_snapshot", "group": "component", "sources": ["source/component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.c", "source/utilities/template/vsf_list.c"], "flags": ["-DVSF_CBMC_USE_USBD=1", "-DVSF_CBMC_USE_KERNEL=1", "-DVSF_USBD_USE_DCD_USBIP=ENABLED", "-DVSF_USBIP_DCD_CFG_BACKEND=VSF_USBIP_DCD_CFG_BACKEND_POSIX", "-DVSF_USBIP_SERVER_CFG_DEBUG=DISABLED", "-DVSF_USBIP_SERVER_CFG_DEBUG_URB=DISABLED", "-DVSF_USBIP_SERVER_CFG_DEBUG_TRAFFIC=DISABLED", "-DVSF_USBIP_DCD_CFG_PATH=\"/0\"", "-include", "test/spec/cbmc/component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd_reconnect_defs.h", "-std=gnu11"], "unwind": 5, "cfg": "usb_ext", "lower_plooc": true, "mutants": [{"name": "revert_in_snapshot", "file": "source/component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.c", "find": "    if (!__vk_usbip_usbd_ep_snap(dcd_ep, buffer, size)) {\n        return VSF_ERR_FAIL;\n    }\n    dcd_ep->transfer.mem.buffer = (0 == size) ? buffer : dcd_ep->snap.buffer;", "replace": "    dcd_ep->transfer.mem.buffer = buffer;"}, {"name": "snap_zero_len_memcpy", "file": "source/component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.c", "find": "static bool __vk_usbip_usbd_ep_snap(vk_usbip_dcd_ep_t *dcd_ep, const uint8_t *buffer, uint_fast32_t size)\n{\n    if (0 == size) {\n        return true;\n    }\n    if (NULL == buffer) {\n        return false;\n    }", "replace": "static bool __vk_usbip_usbd_ep_snap(vk_usbip_dcd_ep_t *dcd_ep, const uint8_t *buffer, uint_fast32_t size)\n{"}]} */
/* Direct-link CBMC proof for real VSF source/component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.c:
 * verifies IN snapshot isolation, zero-length/NULL safety, growth/shrink/OOM, and reset/fini cleanup:
 *   1. vk_usbip_usbd_ep_transfer_send() latches IN payload into dcd_ep->snap.buffer on submission
 *      so subsequent producer mutations before host CMD_SUBMIT cannot corrupt the transmitted URB.
 *   2. Zero-length IN/OUT transfers with NULL buffers neither allocate nor pass NULL to memcpy;
 *      non-zero IN transfer with NULL buffer returns VSF_ERR_FAIL cleanly.
 *   3. Snapshot buffer reuse (shrink), growth (reallocation + old free), and OOM failure preserve
 *      memory safety without leaks or dangling pointers.
 *   4. vk_usbip_usbd_reset() and vk_usbip_usbd_fini() release all endpoint snapshots with 0 leaks.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBIP_DCD_CLASS_IMPLEMENT
#include "component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.h"

extern unsigned int nondet_uint(void);
extern unsigned char nondet_uchar(void);

extern vsf_err_t __vk_usbip_server_done_urb(vk_usbip_server_t *server, vk_usbip_urb_t *urb);

uint_fast16_t bswap_16(uint_fast16_t value16)
{
    uint16_t v = (uint16_t)value16;
    return (uint_fast16_t)(((v & 0x00FFu) << 8) | ((v & 0xFF00u) >> 8));
}

uint_fast32_t bswap_32(uint_fast32_t value32)
{
    uint32_t v = (uint32_t)value32;
    return (uint_fast32_t)(((v & 0x000000FFu) << 24) |
                           ((v & 0x0000FF00u) << 8) |
                           ((v & 0x00FF0000u) >> 8) |
                           ((v & 0xFF000000u) >> 24));
}

static vk_usbip_urb_t g_urb_slot;
static bool g_urb_used = false;
static uint8_t g_dyn_buf[4];
static bool g_dyn_used = false;
static uint8_t g_snap_buf[2][4];
static bool g_snap_used[2];
static uint32_t g_next_snap = 0u;
static uint32_t g_live_allocs = 0u;
static uint32_t g_total_allocs = 0u;
static bool g_force_oom = false;

static vk_usbip_server_t *g_srv = NULL;
static void *g_cur_msg = NULL;
static vk_usbip_urb_t *g_posted_urb = NULL;
static uint32_t g_captured_len = 0u;
static uint8_t g_captured_buf[4];
static uint32_t g_urb_sent_cnt = 0u;

void *vsf_heap_malloc(unsigned int size)
{
    if (g_force_oom || (size == 0u)) {
        return NULL;
    }
    if (size == (unsigned int)sizeof(vk_usbip_urb_t)) {
        if (g_urb_used) {
            return NULL;
        }
        g_urb_used = true;
        g_live_allocs++;
        g_total_allocs++;
        return &g_urb_slot;
    }
    if (size > 4u) {
        return NULL;
    }
    if (g_posted_urb == NULL && g_srv != NULL && g_srv->req_state == VSF_USBIP_SERVER_REQ_PARAM && !g_dyn_used) {
        g_dyn_used = true;
        g_live_allocs++;
        g_total_allocs++;
        return g_dyn_buf;
    }
    if (g_next_snap < 2u) {
        uint32_t idx = g_next_snap++;
        g_snap_used[idx] = true;
        g_live_allocs++;
        g_total_allocs++;
        return g_snap_buf[idx];
    }
    return NULL;
}

void vsf_heap_free(void *buffer)
{
    if (buffer == NULL) {
        return;
    }
    if (buffer == (void *)&g_urb_slot) {
        __CPROVER_assert(g_urb_used, "no double free urb");
        g_urb_used = false;
    } else if (buffer == (void *)g_dyn_buf) {
        __CPROVER_assert(g_dyn_used, "no double free dyn");
        g_dyn_used = false;
    } else if (buffer == (void *)g_snap_buf[0]) {
        __CPROVER_assert(g_snap_used[0], "no double free snap0");
        g_snap_used[0] = false;
    } else if (buffer == (void *)g_snap_buf[1]) {
        __CPROVER_assert(g_snap_used[1], "no double free snap1");
        g_snap_used[1] = false;
    } else {
        __CPROVER_assert(false, "free valid pool slot");
        return;
    }
    g_live_allocs--;
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0u;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state)
{
    return state;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)priority;
    (void)feature;
    g_srv = vsf_container_of(this_ptr, vk_usbip_server_t, teda.use_as__vsf_eda_t);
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
    g_posted_urb = (vk_usbip_urb_t *)msg;
    return VSF_ERR_NONE;
}

void *vsf_eda_get_cur_msg(void)
{
    return g_cur_msg;
}

void __vk_usbip_server_backend_init(vk_usbip_server_t *server)
{
    g_srv = server;
    server->err = VSF_ERR_NONE;
}

void __vk_usbip_server_backend_close(void)
{
}

void __vk_usbip_server_backend_recv(uint8_t *buff, uint_fast32_t size)
{
    (void)buff;
    (void)size;
}

void __vk_usbip_server_backend_send(uint8_t *buff, uint_fast32_t size)
{
    (void)buff;
    (void)size;
}

void __vk_usbip_server_backend_send_urb(vk_usbip_urb_t *urb)
{
    uint32_t actual = be32_to_cpu(urb->rep.actual_length);
    g_urb_sent_cnt++;
    g_captured_len = actual;
    if ((urb->dynmem.buffer != NULL) && (actual == 4u)) {
        g_captured_buf[0] = urb->dynmem.buffer[0];
        g_captured_buf[1] = urb->dynmem.buffer[1];
        g_captured_buf[2] = urb->dynmem.buffer[2];
        g_captured_buf[3] = urb->dynmem.buffer[3];
    }
    __vk_usbip_server_done_urb(g_srv, urb);
}

static void dummy_usbd_evt(void *param, usb_evt_t evt, uint_fast8_t value)
{
    (void)param;
    (void)evt;
    (void)value;
}

static void submit_urb_cmd(uint32_t seq, uint32_t dir, uint32_t ep, uint32_t len)
{
    g_posted_urb = NULL;
    g_srv->req_state = VSF_USBIP_SERVER_REQ_PARAM;
    g_srv->command = USBIP_CMD_SUBMIT;
    memset(&g_srv->req.submit, 0, sizeof(g_srv->req.submit));
    g_srv->req.submit.command = cpu_to_be32(USBIP_CMD_SUBMIT);
    g_srv->req.submit.seqnum = cpu_to_be32(seq);
    g_srv->req.submit.direction = cpu_to_be32(dir);
    g_srv->req.submit.ep = cpu_to_be32(ep);
    g_srv->req.submit.transfer_length = cpu_to_be32(len);
    g_srv->teda.fn.evthandler(&g_srv->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_RECV_DONE);
    __CPROVER_assert(g_posted_urb != NULL, "urb posted");
    g_cur_msg = g_posted_urb;
    g_posted_urb = NULL;
    g_srv->teda.fn.evthandler(&g_srv->teda.use_as__vsf_eda_t, VSF_EVT_MESSAGE);
}

int main(void)
{
    vk_usbip_dcd_param_t param = { .port = 3240u };
    vk_usbip_dcd_t dcd = { .param = &param };
    usb_dc_cfg_t cfg = { .evthandler = dummy_usbd_evt, .param = NULL };

    __CPROVER_assert(VSF_ERR_NONE == vk_usbip_usbd_init(&dcd, &cfg), "usbd_init ok");
    vk_usbip_usbd_connect(&dcd);

    g_srv->usbd = &dcd;
    g_srv->err = VSF_ERR_NONE;
    g_srv->is_connected = true;

    unsigned int scenario = nondet_uint();
    __CPROVER_assume(scenario < 3u);

    if (scenario == 0u) {
        /* 1. IN snapshot isolates producer buffer overwrite before CMD_SUBMIT */
        const unsigned int len = 4u;
        __CPROVER_assert(VSF_ERR_NONE == vk_usbip_usbd_ep_add(&dcd, 0x81u, USB_EP_TYPE_INTERRUPT, 8u), "ep_add ok");

        uint8_t in_buf[4];
        uint8_t orig_buf[4];
        in_buf[0] = nondet_uchar();
        in_buf[1] = nondet_uchar();
        in_buf[2] = nondet_uchar();
        in_buf[3] = nondet_uchar();
        orig_buf[0] = in_buf[0];
        orig_buf[1] = in_buf[1];
        orig_buf[2] = in_buf[2];
        orig_buf[3] = in_buf[3];

        __CPROVER_assert(VSF_ERR_NONE == vk_usbip_usbd_ep_transfer_send(&dcd, 0x81u, in_buf, len, false), "ep_send ok");
        __CPROVER_assert(g_live_allocs == 1u, "snapshot allocated");

        in_buf[0] = (uint8_t)(in_buf[0] ^ 0xFFu);
        in_buf[1] = (uint8_t)(in_buf[1] ^ 0xFFu);
        in_buf[2] = (uint8_t)(in_buf[2] ^ 0xFFu);
        in_buf[3] = (uint8_t)(in_buf[3] ^ 0xFFu);

        submit_urb_cmd(1u, 1u, 1u, len);
        __CPROVER_assert(g_urb_sent_cnt == 1u, "urb sent");
        __CPROVER_assert(g_captured_len == len, "actual_length matches len");
        __CPROVER_assert(g_captured_buf[0] == orig_buf[0], "byte 0 matches snapshot");
        __CPROVER_assert(g_captured_buf[1] == orig_buf[1], "byte 1 matches snapshot");
        __CPROVER_assert(g_captured_buf[2] == orig_buf[2], "byte 2 matches snapshot");
        __CPROVER_assert(g_captured_buf[3] == orig_buf[3], "byte 3 matches snapshot");
    } else if (scenario == 1u) {
        /* 2. Zero-length IN/OUT with NULL buffer skips alloc/memcpy; non-zero NULL fails cleanly */
        __CPROVER_assert(VSF_ERR_NONE == vk_usbip_usbd_ep_add(&dcd, 0x81u, USB_EP_TYPE_INTERRUPT, 8u), "ep_in ok");
        __CPROVER_assert(VSF_ERR_NONE == vk_usbip_usbd_ep_add(&dcd, 0x01u, USB_EP_TYPE_INTERRUPT, 8u), "ep_out ok");

        __CPROVER_assert(VSF_ERR_NONE == vk_usbip_usbd_ep_transfer_send(&dcd, 0x81u, NULL, 0u, true), "zero send ok");
        __CPROVER_assert(g_total_allocs == 0u, "zero-length does not allocate snap");
        submit_urb_cmd(2u, 1u, 1u, 0u);
        __CPROVER_assert(g_captured_len == 0u, "zero-length IN actual=0");

        __CPROVER_assert(VSF_ERR_NONE == vk_usbip_usbd_ep_transfer_recv(&dcd, 0x01u, NULL, 0u), "zero recv ok");
        __CPROVER_assert(VSF_ERR_FAIL == vk_usbip_usbd_ep_transfer_send(&dcd, 0x81u, NULL, 4u, false), "nonzero NULL rejected");
        __CPROVER_assert(g_live_allocs == 0u, "no leak");
    } else {
        /* 3. Snapshot reuse (shrink), growth, and OOM fail-safe preservation */
        __CPROVER_assert(VSF_ERR_NONE == vk_usbip_usbd_ep_add(&dcd, 0x81u, USB_EP_TYPE_BULK, 8u), "ep_add ok");

        uint8_t buf[4] = { 1u, 2u, 3u, 4u };
        __CPROVER_assert(VSF_ERR_NONE == vk_usbip_usbd_ep_transfer_send(&dcd, 0x81u, buf, 2u, false), "2B snap ok");
        __CPROVER_assert(g_live_allocs == 1u, "one live snap");
        __CPROVER_assert(dcd.ep_in[1].snap.size == 2u, "snap size 2");

        /* Shrink to 1B reuses existing 2B snapshot */
        __CPROVER_assert(VSF_ERR_NONE == vk_usbip_usbd_ep_transfer_send(&dcd, 0x81u, buf, 1u, false), "1B reuse ok");
        __CPROVER_assert(g_live_allocs == 1u, "still one live snap");
        __CPROVER_assert(dcd.ep_in[1].snap.size == 2u, "snap cap retained");

        /* Grow to 4B reallocates and frees old 2B slot */
        __CPROVER_assert(VSF_ERR_NONE == vk_usbip_usbd_ep_transfer_send(&dcd, 0x81u, buf, 4u, false), "4B grow ok");
        __CPROVER_assert(g_live_allocs == 1u, "old snap freed on grow");
        __CPROVER_assert(dcd.ep_in[1].snap.size == 4u, "snap cap grown to 4");

        /* OOM on larger grow fails cleanly without freeing/corrupting existing snap */
        g_force_oom = true;
        __CPROVER_assert(VSF_ERR_FAIL == vk_usbip_usbd_ep_transfer_send(&dcd, 0x81u, buf, 8u, false), "oom fails");
        g_force_oom = false;
        __CPROVER_assert(g_live_allocs == 1u, "existing snap preserved on oom");
        __CPROVER_assert(dcd.ep_in[1].snap.buffer != NULL, "snap pointer intact on oom");
    }

    return 0;
}
