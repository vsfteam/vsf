/* @cbmc-json {"sources": ["source/component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.c", "source/utilities/template/vsf_list.c"], "flags": ["-DVSF_CBMC_USE_USBIP_DCD=1", "-DVSF_CBMC_USE_KERNEL=1", "-std=gnu11"], "unwind": 2, "cfg": "usb_ext", "lower_plooc": true} */
/* Direct-link CBMC bounded proof for real VSF component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.c:
 * 1. Endpoint address mapping for all symbolic ep (0..15) and direction (0/1)
 *    preserves endpoint number + direction (never collapses to EP0).
 * 2. __vk_usbip_usbd_is_short with symbolic dcd_ep->size (including 0) never divides by zero.
 * 3. ep >= 16 bounds guard prevents OOB array access on usbd->ep / ep_in / ep_out.
 * 4. Transfer slice calculation bounded by urb->mem.size never overflows urb->mem.buffer.
 * 5. UNLINK with symbolic/missing seqnum never dereferences NULL. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBIP_DCD_CLASS_IMPLEMENT
#include "component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.h"

extern vsf_err_t __vk_usbip_server_done_urb(vk_usbip_server_t *server, vk_usbip_urb_t *urb);

typedef struct cbmc_usbip_env_t {
    vk_usbip_server_t *server;
    vk_usbip_urb_t *sent[2];
    uint32_t sent_cnt;
    uint32_t live_allocs;
    uint32_t on_in_cnt;
    uint32_t on_out_cnt;
    uint8_t last_in_ep;
    uint8_t last_out_ep;
} cbmc_usbip_env_t;

static cbmc_usbip_env_t __g_cbmc;
static vk_usbip_urb_t __urb_slots[2];
static bool __urb_used[2];
static uint8_t __buf_slots[2][8];
static bool __buf_used[2];

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static uint16_t __nondet_u16(void)
{
    uint16_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static uint32_t __nondet_u32(void)
{
    uint32_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

vsf_gint_state_t vsf_disable_interrupt(void) { return 0u; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state) { return state; }

uint_fast16_t bswap_16(uint_fast16_t value16)
{
    uint16_t v = (uint16_t)value16;
    return (uint_fast16_t)(((v & 0x00FFu) << 8) | ((v & 0xFF00u) >> 8));
}

uint_fast32_t bswap_32(uint_fast32_t value32)
{
    uint32_t v = (uint32_t)value32;
    return (uint_fast32_t)(((v & 0x000000FFu) << 24) |
                           ((v & 0x0000FF00u) << 8)  |
                           ((v & 0x00FF0000u) >> 8)  |
                           ((v & 0xFF000000u) >> 24));
}

void *__vsf_cbmc_usbip_malloc(uint_fast32_t size)
{
    if (size == sizeof(vk_usbip_urb_t)) {
        if (!__urb_used[0]) {
            __urb_used[0] = true;
            __g_cbmc.live_allocs++;
            return &__urb_slots[0];
        }
        if (!__urb_used[1]) {
            __urb_used[1] = true;
            __g_cbmc.live_allocs++;
            return &__urb_slots[1];
        }
        __CPROVER_assert(false, "urb slot exhausted");
        return NULL;
    }
    __CPROVER_assert((size > 0u) && (size <= 8u), "data buffer fits 8-byte slot");
    if (!__buf_used[0]) {
        __buf_used[0] = true;
        __g_cbmc.live_allocs++;
        return &__buf_slots[0][0];
    }
    if (!__buf_used[1]) {
        __buf_used[1] = true;
        __g_cbmc.live_allocs++;
        return &__buf_slots[1][0];
    }
    __CPROVER_assert(false, "buf slot exhausted");
    return NULL;
}

void __vsf_cbmc_usbip_free(void *buffer)
{
    if (buffer == NULL) {
        return;
    }
    if (buffer == (void *)&__urb_slots[0]) {
        __CPROVER_assert(__urb_used[0], "no double-free urb 0");
        __urb_used[0] = false;
        __g_cbmc.live_allocs--;
        return;
    }
    if (buffer == (void *)&__urb_slots[1]) {
        __CPROVER_assert(__urb_used[1], "no double-free urb 1");
        __urb_used[1] = false;
        __g_cbmc.live_allocs--;
        return;
    }
    if (buffer == (void *)&__buf_slots[0][0]) {
        __CPROVER_assert(__buf_used[0], "no double-free buf 0");
        __buf_used[0] = false;
        __g_cbmc.live_allocs--;
        return;
    }
    if (buffer == (void *)&__buf_slots[1][0]) {
        __CPROVER_assert(__buf_used[1], "no double-free buf 1");
        __buf_used[1] = false;
        __g_cbmc.live_allocs--;
        return;
    }
    __CPROVER_assert(false, "free of unknown pointer");
}

vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)priority;
    (void)feature;
    this_ptr->fn.evthandler(this_ptr, VSF_EVT_INIT);
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_msg(vsf_eda_t *this_ptr, void *msg)
{
    (void)this_ptr;
    (void)msg;
    return VSF_ERR_NONE;
}

void *vsf_eda_get_cur_msg(void) { return NULL; }

void __vk_usbip_server_backend_init(vk_usbip_server_t *server)
{
    __g_cbmc.server = server;
    server->err = VSF_ERR_NONE;
}

void __vk_usbip_server_backend_close(void) {}
void __vk_usbip_server_backend_recv(uint8_t *buff, uint_fast32_t size) { (void)buff; (void)size; }
void __vk_usbip_server_backend_send(uint8_t *buff, uint_fast32_t size) { (void)buff; (void)size; }

void __vk_usbip_server_backend_send_urb(vk_usbip_urb_t *urb)
{
    __CPROVER_assert(__g_cbmc.sent_cnt < 2u, "sent slot fits");
    __g_cbmc.sent[__g_cbmc.sent_cnt++] = urb;
}

static void __cbmc_dcd_evthandler(void *param, usb_evt_t evt, uint_fast8_t value)
{
    (void)param;
    if (evt == USB_ON_IN) {
        __g_cbmc.on_in_cnt++;
        __g_cbmc.last_in_ep = (uint8_t)value;
    } else if (evt == USB_ON_OUT) {
        __g_cbmc.on_out_cnt++;
        __g_cbmc.last_out_ep = (uint8_t)value;
    }
}

/* Proof 1: Symbolic ep (0..15) and direction (0/1) preserve endpoint number + direction. */
static void __prove_ep_mapping(vk_usbip_dcd_t *usbd)
{
    uint8_t ep = __nondet_u8();
    uint8_t dir = __nondet_u8();
    __CPROVER_assume((ep < 16u) && (dir <= 1u));

    uint8_t ep_addr = (uint8_t)(ep | (dir ? USB_DIR_IN : USB_DIR_OUT));
    vk_usbip_usbd_ep_add(usbd, ep_addr, USB_EP_TYPE_BULK, 64u);
    __CPROVER_assert(vk_usbip_usbd_ep_get_size(usbd, ep_addr) == 64u, "ep_add size preserved");

    if (ep != 0u) {
        __CPROVER_assert(usbd->ep_in[0].size == 0u, "non-zero ep never aliases ep0");
        __CPROVER_assert(dir ? (usbd->ep_out[ep].size == 0u) : (usbd->ep_in[ep].size == 0u),
                         "IN/OUT directions stay distinct");
    }
}

/* Proof 1b: __vk_usbip_usbd_get_ep_by_urb via UNLINK maps all symbolic non-EP0 (ep, dir)
 * to the exact target endpoint without collapsing to EP0. */
static void __prove_ep_by_urb_mapping(vk_usbip_dcd_t *usbd)
{
    uint8_t ep = __nondet_u8();
    uint8_t dir = __nondet_u8();
    __CPROVER_assume((ep >= 1u) && (ep < 16u) && (dir <= 1u));

    vk_usbip_dcd_ep_t *target_ep = dir ? &usbd->ep_in[ep] : &usbd->ep_out[ep];
    target_ep->transfer.mem.size = 99u;
    usbd->ep_in[0].transfer.mem.size = 123u;

    vk_usbip_urb_t *u = __vsf_cbmc_usbip_malloc(sizeof(vk_usbip_urb_t));
    memset(u, 0, sizeof(*u));
    u->req.seqnum = 7u;
    u->req.ep = ep;
    u->req.direction = dir;
    u->state = VSF_USBIP_URB_COMITTED;
    __g_cbmc.server->urb_list.head = &u->urb_node;
    __g_cbmc.server->urb_list.tail = &u->urb_node;

    __g_cbmc.server->is_connected = true;
    __g_cbmc.server->req_state = VSF_USBIP_SERVER_REQ_PARAM;
    __g_cbmc.server->command = USBIP_CMD_UNLINK;
    __g_cbmc.server->req.unlink.seqnum = cpu_to_be32(8u);
    __g_cbmc.server->req.unlink.seqnum_to_unlink = cpu_to_be32(7u);
    __g_cbmc.server->teda.fn.evthandler(&__g_cbmc.server->teda.use_as__vsf_eda_t,
                                        VSF_USBIP_SERVER_EVT_BACKEND_RECV_DONE);

    __CPROVER_assert(usbd->ep_in[0].transfer.mem.size == 123u, "non-EP0 unlink never mutates EP0 size");
    __CPROVER_assert(target_ep->transfer.mem.size == 0u,
                     "target ep transfer size cleared");
    __CPROVER_assert(__g_cbmc.sent_cnt == 1u, "unlink reply sent");
    __vsf_cbmc_usbip_free(u);
}

/* Proof 2 & 4: __vk_usbip_usbd_is_short with symbolic dcd_ep->size (incl. 0) never divides by zero,
 * and transfer slice bounded by urb->mem.size never overflows urb->mem.buffer. */
static void __prove_is_short_and_slice_bounds(vk_usbip_dcd_t *usbd)
{
    uint16_t mps = __nondet_u16();
    uint8_t xlen = __nondet_u8();
    __CPROVER_assume(xlen <= 6u);

    vk_usbip_usbd_ep_add(usbd, 0x82u, USB_EP_TYPE_BULK, mps);
    vk_usbip_urb_t *urb = __vsf_cbmc_usbip_malloc(sizeof(vk_usbip_urb_t));
    memset(urb, 0, sizeof(*urb));
    urb->req.ep = 2u;
    urb->req.direction = 1u;
    urb->req.transfer_length = 4u;
    urb->dynmem.size = 4u;
    urb->dynmem.buffer = __vsf_cbmc_usbip_malloc(4u);
    urb->dynmem.buffer[2] = 0xA5u;
    urb->mem = urb->dynmem;
    urb->mem.size = 2u;
    urb->rep.actual_length = 2u;
    urb->state = VSF_USBIP_URB_COMITTED;

    vsf_dlist_add_to_tail(vk_usbip_urb_t, urb_node_ep, &usbd->ep_in[2].urb_list, urb);

    uint8_t xfer[6] = { 1u, 2u, 3u, 4u, 5u, 6u };
    vk_usbip_usbd_ep_transfer_send(usbd, 0x82u, xfer, xlen, false);

    __CPROVER_assert(urb->dynmem.buffer[2] == 0xA5u, "byte past urb->mem.size untouched");
    __CPROVER_assert(urb->rep.actual_length <= 4u, "actual_length bounded by urb->req.transfer_length");
    __CPROVER_assert(urb->mem.size == (4u - urb->rep.actual_length), "mem.size tracks remaining");
    __vsf_cbmc_usbip_free(urb->dynmem.buffer);
    __vsf_cbmc_usbip_free(urb);
}

/* Proof 3: ep >= 16 bounds guard prevents OOB access on usbd->ep / ep_in / ep_out. */
static void __prove_ep_oob_guard(vk_usbip_dcd_t *usbd)
{
    uint8_t dir = __nondet_u8();
    __CPROVER_assume(dir <= 1u);

    __g_cbmc.server->is_connected = true;
    __g_cbmc.server->req_state = VSF_USBIP_SERVER_REQ_PARAM;
    __g_cbmc.server->command = USBIP_CMD_SUBMIT;
    __g_cbmc.server->req.submit.ep = cpu_to_be32(16u);
    __g_cbmc.server->req.submit.direction = dir;
    __g_cbmc.server->req.submit.transfer_length = 0u;
    __g_cbmc.server->teda.fn.evthandler(&__g_cbmc.server->teda.use_as__vsf_eda_t,
                                        VSF_USBIP_SERVER_EVT_BACKEND_RECV_DONE);

    __CPROVER_assert(__g_cbmc.live_allocs == 0u, "ep>=16 frees temporary URB");
    __CPROVER_assert(vsf_dlist_is_empty(&__g_cbmc.server->urb_list), "ep>=16 never enqueues URB");
    __CPROVER_assert(usbd->ep_in[0].size == 0u, "ep array untouched");
}

/* Proof 5: UNLINK with symbolic/missing seqnum never dereferences NULL. */
static void __prove_unlink_null_safe(void)
{
    uint32_t unlink_seq = __nondet_u32();
    uint32_t target_seq = __nondet_u32();

    __g_cbmc.server->is_connected = true;
    __g_cbmc.server->req_state = VSF_USBIP_SERVER_REQ_PARAM;
    __g_cbmc.server->command = USBIP_CMD_UNLINK;
    __g_cbmc.server->req.unlink.seqnum = cpu_to_be32(unlink_seq);
    __g_cbmc.server->req.unlink.seqnum_to_unlink = cpu_to_be32(target_seq);
    __g_cbmc.server->teda.fn.evthandler(&__g_cbmc.server->teda.use_as__vsf_eda_t,
                                        VSF_USBIP_SERVER_EVT_BACKEND_RECV_DONE);

    __CPROVER_assert(__g_cbmc.sent_cnt == 1u, "missing seqnum sends 1 unlink reply");
    __CPROVER_assert(__g_cbmc.sent[0]->is_unlinked, "reply marked unlinked");
    __CPROVER_assert(__g_cbmc.sent[0]->unlink.status == 0u, "missing seqnum status is 0");
    __vk_usbip_server_done_urb(__g_cbmc.server, __g_cbmc.sent[0]);
    __CPROVER_assert(__g_cbmc.live_allocs == 0u, "unlink reply URB freed cleanly");
}

int main(void)
{
    static vk_usbip_dcd_param_t param = { .port = 3240u };
    vk_usbip_dcd_t usbd = { .param = &param };
    usb_dc_cfg_t cfg = { .evthandler = __cbmc_dcd_evthandler, .param = NULL };
    vk_usbip_usbd_init(&usbd, &cfg);
    vk_usbip_usbd_connect(&usbd);

    uint8_t scenario = __nondet_u8();
    __CPROVER_assume(scenario <= 4u);

    if (scenario == 0u) {
        __prove_ep_mapping(&usbd);
    } else if (scenario == 1u) {
        __prove_is_short_and_slice_bounds(&usbd);
    } else if (scenario == 2u) {
        __prove_ep_oob_guard(&usbd);
    } else if (scenario == 3u) {
        __prove_unlink_null_safe();
    } else {
        __prove_ep_by_urb_mapping(&usbd);
    }
    return 0;
}
