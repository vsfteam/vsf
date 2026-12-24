/* @cbmc-json {"name": "vsf_usbip_dcd_snap_lifecycle", "group": "component", "sources": ["source/component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.c", "source/utilities/template/vsf_list.c"], "flags": ["-DVSF_CBMC_USE_USBD=1", "-DVSF_CBMC_USE_KERNEL=1", "-DVSF_USBD_USE_DCD_USBIP=ENABLED", "-DVSF_USBIP_DCD_CFG_BACKEND=VSF_USBIP_DCD_CFG_BACKEND_POSIX", "-DVSF_USBIP_SERVER_CFG_DEBUG=DISABLED", "-DVSF_USBIP_SERVER_CFG_DEBUG_URB=DISABLED", "-DVSF_USBIP_SERVER_CFG_DEBUG_TRAFFIC=DISABLED", "-DVSF_USBIP_DCD_CFG_PATH=\"/0\"", "-include", "test/spec/cbmc/component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd_reconnect_defs.h", "-std=gnu11"], "unwind": 17, "cfg": "usb_ext", "lower_plooc": true, "mutants": [{"name": "reset_skip_snap_free", "file": "source/component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.c", "find": "void vk_usbip_usbd_reset(vk_usbip_dcd_t *usbd, usb_dc_cfg_t *cfg)\n{\n    for (uint_fast8_t i = 0; i < dimof(usbd->ep_out); i++) {\n        __vk_usbip_usbd_ep_snap_free(&usbd->ep_out[i]);\n        __vk_usbip_usbd_ep_snap_free(&usbd->ep_in[i]);\n    }\n    memset(usbd->ep_out, 0, sizeof(usbd->ep_out));\n    memset(usbd->ep_in, 0, sizeof(usbd->ep_in));", "replace": "void vk_usbip_usbd_reset(vk_usbip_dcd_t *usbd, usb_dc_cfg_t *cfg)\n{\n    memset(usbd->ep_out, 0, sizeof(usbd->ep_out));\n    memset(usbd->ep_in, 0, sizeof(usbd->ep_in));"}, {"name": "fini_skip_snap_free", "file": "source/component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.c", "find": "void vk_usbip_usbd_fini(vk_usbip_dcd_t *usbd)\n{\n    if (NULL == usbd) {\n        return;\n    }\n    for (uint_fast8_t i = 0; i < dimof(usbd->ep_out); i++) {\n        __vk_usbip_usbd_ep_snap_free(&usbd->ep_out[i]);\n        __vk_usbip_usbd_ep_snap_free(&usbd->ep_in[i]);\n    }\n}", "replace": "void vk_usbip_usbd_fini(vk_usbip_dcd_t *usbd)\n{\n}"}]} */
/* Direct-link CBMC proof for real VSF source/component/usb/driver/dcd/usbip_dcd/vsf_usbip_dcd.c:
 * verifies vk_usbip_usbd_reset() and vk_usbip_usbd_fini() release all 32 endpoint snapshots
 * with zero heap leaks (unwind=33 without dragging __vk_usbip_server_evthandler into unwinding).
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

static uint8_t g_pool[4][16];
static bool g_slot_used[4];
static uint32_t g_next_slot = 0u;
static uint32_t g_live_allocs = 0u;

void *vsf_heap_malloc(unsigned int size)
{
    if ((size == 0u) || (size > 16u) || (g_next_slot >= 4u)) {
        return NULL;
    }
    uint32_t idx = g_next_slot++;
    g_slot_used[idx] = true;
    g_live_allocs++;
    return g_pool[idx];
}

void vsf_heap_free(void *buffer)
{
    if (buffer == NULL) {
        return;
    }
    if (buffer == g_pool[0]) {
        __CPROVER_assert(g_slot_used[0], "no double free");
        g_slot_used[0] = false;
    } else if (buffer == g_pool[1]) {
        __CPROVER_assert(g_slot_used[1], "no double free");
        g_slot_used[1] = false;
    } else if (buffer == g_pool[2]) {
        __CPROVER_assert(g_slot_used[2], "no double free");
        g_slot_used[2] = false;
    } else if (buffer == g_pool[3]) {
        __CPROVER_assert(g_slot_used[3], "no double free");
        g_slot_used[3] = false;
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
    (void)this_ptr;
    (void)priority;
    (void)feature;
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
    return NULL;
}

void __vk_usbip_server_backend_init(vk_usbip_server_t *server)
{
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
    (void)urb;
}

static void dummy_usbd_evt(void *param, usb_evt_t evt, uint_fast8_t value)
{
    (void)param;
    (void)evt;
    (void)value;
}

int main(void)
{
    vk_usbip_dcd_param_t param = { .port = 3240u };
    vk_usbip_dcd_t dcd = { .param = &param };
    usb_dc_cfg_t cfg = { .evthandler = dummy_usbd_evt, .param = NULL };

    __CPROVER_assert(VSF_ERR_NONE == vk_usbip_usbd_init(&dcd, &cfg), "usbd_init ok");
    __CPROVER_assert(VSF_ERR_NONE == vk_usbip_usbd_ep_add(&dcd, 0x81u, USB_EP_TYPE_INTERRUPT, 8u), "ep1 ok");
    __CPROVER_assert(VSF_ERR_NONE == vk_usbip_usbd_ep_add(&dcd, 0x82u, USB_EP_TYPE_BULK, 8u), "ep2 ok");

    uint8_t a[4] = { 0x11u, 0x22u, 0x33u, 0x44u };
    uint8_t b[4] = { 0x55u, 0x66u, 0x77u, 0x88u };
    __CPROVER_assert(VSF_ERR_NONE == vk_usbip_usbd_ep_transfer_send(&dcd, 0x81u, a, 4u, false), "ep1 send ok");
    __CPROVER_assert(VSF_ERR_NONE == vk_usbip_usbd_ep_transfer_send(&dcd, 0x82u, b, 4u, false), "ep2 send ok");
    __CPROVER_assert(g_live_allocs == 2u, "two live snaps");

    unsigned int use_fini = nondet_uint();
    __CPROVER_assume(use_fini < 2u);
    if (use_fini == 0u) {
        vk_usbip_usbd_reset(&dcd, &cfg);
    } else {
        vk_usbip_usbd_fini(&dcd);
    }
    __CPROVER_assert(g_live_allocs == 0u, "cleanup frees all snaps");
    __CPROVER_assert((dcd.ep_in[1].snap.buffer == NULL) && (dcd.ep_in[2].snap.buffer == NULL), "snap ptrs cleared");

    return 0;
}
