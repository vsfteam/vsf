/* @cbmc-json {"sources": ["source/component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.c", "source/utilities/template/vsf_list.c"], "flags": ["-DVSF_CBMC_USE_USBD=1", "-DVSF_CBMC_USE_KERNEL=1", "-DVSF_USBD_USE_DCD_USBIP=ENABLED", "-DVSF_USBIP_DCD_CFG_BACKEND=VSF_USBIP_DCD_CFG_BACKEND_POSIX", "-DVSF_USBIP_SERVER_CFG_DEBUG=DISABLED", "-DVSF_USBIP_SERVER_CFG_DEBUG_URB=DISABLED", "-DVSF_USBIP_SERVER_CFG_DEBUG_TRAFFIC=DISABLED", "-DVSF_USBIP_DCD_CFG_PATH=\"/0\"", "-include", "test/spec/cbmc/component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd_reconnect_defs.h", "-std=gnu11"], "unwind": 4, "cfg": "usb_ext", "lower_plooc": true} */
/* Direct-link CBMC proof for real VSF source/component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.c:
 * verifies reconnect/SEND_DONE/reply state-machine invariants:
 *   1. OP_REQ_DEVLIST and OP_REQ_IMPORT defer re-arming backend_recv until REP_DONE completes.
 *   2. VSF_EVT_MESSAGE (RET_SUBMIT) sets server->reply = USBIP_RET_SUBMIT so a SEND_DONE event
 *      never re-enters USBIP_REP_IMPORT -> send_path ("/vsf/usbd/0").
 *   3. VSF_USBIP_SERVER_EVT_BACKEND_DISCONNECTED resets server->reply = USBIP_CMD_INVALID and
 *      server->rep_state = VSF_USBIP_SERVER_REP_DONE so late SEND_DONE cannot corrupt or re-arm rx.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBIP_DCD_CLASS_IMPLEMENT
#include "component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.h"

extern unsigned int nondet_uint(void);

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

static vk_usbip_server_t *g_srv = NULL;
static uint32_t g_recv_count = 0u;
static uint32_t g_send_count = 0u;
static uint32_t g_send_urb_count = 0u;
static void *g_cur_msg = NULL;

static vk_usbip_urb_t g_urb_slot;

void *vsf_heap_malloc(unsigned int size)
{
    (void)size;
    return NULL;
}

void vsf_heap_free(void *buffer)
{
    (void)buffer;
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
    (void)msg;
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
    g_recv_count++;
}

void __vk_usbip_server_backend_send(uint8_t *buff, uint_fast32_t size)
{
    (void)buff;
    (void)size;
    g_send_count++;
}

void __vk_usbip_server_backend_send_urb(vk_usbip_urb_t *urb)
{
    (void)urb;
    g_send_urb_count++;
}

static void dummy_usbd_evt(void *param, usb_evt_t evt, uint_fast8_t value)
{
    (void)param;
    (void)evt;
    (void)value;
}

static void reset_counters(void)
{
    g_recv_count = 0u;
    g_send_count = 0u;
    g_send_urb_count = 0u;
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
    __CPROVER_assume(scenario < 4u);

    if (scenario == 0u) {
        /* 1. OP_REQ_DEVLIST defers re-arming backend_recv until REP_DONE completes. */
        g_srv->req_state = VSF_USBIP_SERVER_REQ_PARAM;
        g_srv->command = USBIP_REQ_DEVLIST;
        reset_counters();
        g_srv->teda.fn.evthandler(&g_srv->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_RECV_DONE);
        __CPROVER_assert(g_send_count == 1u, "devlist header sent");
        __CPROVER_assert(g_recv_count == 0u, "recv deferred during devlist reply");

        g_srv->rep_state = VSF_USBIP_SERVER_REP_DONE;
        reset_counters();
        g_srv->teda.fn.evthandler(&g_srv->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_SEND_DONE);
        __CPROVER_assert(g_srv->reply == USBIP_CMD_INVALID, "reply cleared on DEVLIST REP_DONE");
        __CPROVER_assert(g_recv_count == 1u, "recv re-armed after DEVLIST REP_DONE");
    } else if (scenario == 1u) {
        /* 2. OP_REQ_IMPORT defers re-arming backend_recv until REP_DONE completes. */
        g_srv->req_state = VSF_USBIP_SERVER_REQ_PARAM;
        g_srv->command = USBIP_REQ_IMPORT;
        g_srv->req.import.busid[0] = '0';
        g_srv->req.import.busid[1] = '\0';
        reset_counters();
        g_srv->teda.fn.evthandler(&g_srv->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_RECV_DONE);
        __CPROVER_assert(g_send_count == 1u, "import header sent");
        __CPROVER_assert(g_recv_count == 0u, "recv deferred during import reply");

        g_srv->rep_state = VSF_USBIP_SERVER_REP_DONE;
        reset_counters();
        g_srv->teda.fn.evthandler(&g_srv->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_SEND_DONE);
        __CPROVER_assert(g_srv->reply == USBIP_CMD_INVALID, "reply cleared on IMPORT REP_DONE");
        __CPROVER_assert(g_recv_count == 1u, "recv re-armed after IMPORT REP_DONE");
    } else if (scenario == 2u) {
        /* 3. VSF_EVT_MESSAGE (RET_SUBMIT) sets server->reply = USBIP_RET_SUBMIT
         *    so a SEND_DONE event never jumps back into USBIP_REP_IMPORT -> send_path. */
        g_srv->reply = USBIP_REP_IMPORT;
        g_srv->rep_state = VSF_USBIP_SERVER_REP_DONE;
        memset(&g_urb_slot, 0, sizeof(g_urb_slot));
        vsf_dlist_init(&g_srv->urb_list);
        vsf_dlist_add_to_tail(vk_usbip_urb_t, urb_node, &g_srv->urb_list, &g_urb_slot);
        g_cur_msg = &g_urb_slot;

        reset_counters();
        g_srv->teda.fn.evthandler(&g_srv->teda.use_as__vsf_eda_t, VSF_EVT_MESSAGE);
        __CPROVER_assert(g_send_urb_count == 1u, "urb sent");
        __CPROVER_assert(g_srv->reply == USBIP_RET_SUBMIT, "reply tagged USBIP_RET_SUBMIT");

        reset_counters();
        g_srv->teda.fn.evthandler(&g_srv->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_SEND_DONE);
        __CPROVER_assert(g_send_count == 0u, "SEND_DONE must not inject path");
    } else {
        /* 4. BACKEND_DISCONNECTED resets reply and rep_state so late SEND_DONE is harmless. */
        g_srv->reply = USBIP_REP_IMPORT;
        g_srv->rep_state = VSF_USBIP_SERVER_REP_REPLY;

        g_srv->teda.fn.evthandler(&g_srv->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_DISCONNECTED);
        __CPROVER_assert(!g_srv->is_connected, "disconnected mid-import");
        __CPROVER_assert(g_srv->reply == USBIP_CMD_INVALID, "reply reset on disconnect");
        __CPROVER_assert(g_srv->rep_state == VSF_USBIP_SERVER_REP_DONE, "rep_state reset on disconnect");

        reset_counters();
        g_srv->teda.fn.evthandler(&g_srv->teda.use_as__vsf_eda_t, VSF_USBIP_SERVER_EVT_BACKEND_SEND_DONE);
        __CPROVER_assert(g_send_count == 0u, "late SEND_DONE after disconnect sends nothing");
        __CPROVER_assert(g_recv_count == 0u, "late SEND_DONE while disconnected does not arm recv");
    }

    return 0;
}
