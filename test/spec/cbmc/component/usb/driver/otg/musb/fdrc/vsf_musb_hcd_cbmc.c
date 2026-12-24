/* @cbmc-json {"name": "vsf_musb_hcd", "group": "component", "sources": ["test/spec/cbmc/component/usb/driver/otg/musb/fdrc/vsf_musb_hcd_cbmc.c", "source/component/usb/driver/otg/musb/fdrc/__vsf_musb_fdrc_common.c", "source/utilities/template/vsf_list.c"], "flags": ["-DVSF_CBMC_USE_MUSB_HCD=1", "-DVSF_CBMC_USE_KERNEL=1", "-DVSF_USB_ASSERT(c)=((void)0)", "-std=gnu11"], "unwind": 4, "cfg": "usb_ext", "lower_plooc": true, "mutants": [{"name": "revert_reset_timeout", "file": "source/component/usb/driver/otg/musb/fdrc/vsf_musb_fdrc_hcd.c", "find": "            } else if (musb->reset_retry < VSF_MUSB_FDRC_HCD_RESET_RETRY_MAX) {\n                musb->reset_retry++;\n                goto delay_another_100ms;\n            } else {\n                if (musb->dev != NULL) {\n                    vk_usbh_disconnect_device((vk_usbh_t *)musb->hcd, musb->dev);\n                    musb->dev = NULL;\n                }\n                reg->Common->FAddr = 0;\n                musb->state = MUSB_FDRC_HCD_STATE_WAIT_CONNECT;\n                reg->Common->IntrUSBE = MUSB_INTRUSBE_CONN;\n                break;\n            }", "replace": "            } else {\n                // some device need a really long delay\n                // TODO: add a timeout here\n                goto delay_another_100ms;\n            }"}, {"name": "revert_init_null_guard", "file": "source/component/usb/driver/otg/musb/fdrc/vsf_musb_fdrc_hcd.c", "find": "    vk_musb_fdrc_hcd_t *musb = NULL;\n    vk_musb_fdrc_hcd_param_t *param;\n    vk_musb_fdrc_reg_t *reg = NULL;\n\n    VSF_USB_ASSERT(hcd != NULL);\n    if (hcd->priv != NULL) {\n        musb = hcd->priv;\n        reg = &musb->reg;\n    }\n    param = hcd->param;\n\n    switch (evt) {\n    case VSF_EVT_INIT:\n        hcd->rh_speed = USB_SPEED_FULL;\n        musb = hcd->priv = vsf_usbh_malloc(sizeof(*musb));\n        if (NULL == musb) {\n            VSF_USB_ASSERT(false);\n            return VSF_ERR_NOT_ENOUGH_RESOURCES;\n        }\n        memset(musb, 0, sizeof(*musb));\n        musb->hcd = hcd;\n\n        {\n            usb_hc_ip_cfg_t cfg = {\n                .priority       = param->priority,\n                .irqhandler     = __vk_musb_fdrc_hcd_isrhandler,\n                .param          = musb,\n            };\n            param->op->Init(&cfg);\n        }\n        {\n            vk_musb_fdrc_hc_ip_info_t info;\n            param->op->GetInfo(&info.use_as__usb_hc_ip_info_t);\n            musb->reg.info = info.use_as__vk_musb_fdrc_reg_info_t;\n#if defined(VSF_MUSB_FDRC_NO_EP_IDX) || defined(VSF_MUSB_FDRC_NO_HWFIFO)\n            musb->reg.__cur_ep = 0;\n#endif\n            reg = &musb->reg;\n            vk_musb_fdrc_fifo_init(reg);\n            musb->epnum = info.ep_num;\n            // ep0 is reserved for control transfer\n            musb->ep_out_mask = musb->ep_in_mask = (0xFFFF & ~((1 << musb->epnum) - 1)) | 1;\n        }\n\n        // POWER MUST be cleared in param->op->Init\n//        reg->Common->Power = 0;\n        vk_musb_fdrc_interrupt_init(reg);\n        reg->Common->IntrUSBE = MUSB_INTRUSBE_CONN;\n        reg->Common->IntrTx1E = 1 << 0;      // enable ep0 interrupt\n        reg->Common->DevCtl = MUSB_DEVCTL_SESSION | MUSB_DEVCTL_HOSTREQ;\n        musb->state = MUSB_FDRC_HCD_STATE_WAIT_HOSTMODE;\n        // fall through\n    case VSF_EVT_TIMER:\n        VSF_USB_ASSERT((musb != NULL) && (reg != NULL) && (MUSB_FDRC_HCD_STATE_WAIT_HOSTMODE == musb->state));\n        if ((NULL == musb) || (NULL == reg)) {\n            return VSF_ERR_FAIL;\n        }", "replace": "    vk_musb_fdrc_hcd_t *musb;\n    vk_musb_fdrc_hcd_param_t *param;\n    vk_musb_fdrc_reg_t *reg;\n\n    VSF_USB_ASSERT(hcd != NULL);\n    if (hcd->priv != NULL) {\n        musb = hcd->priv;\n        reg = &musb->reg;\n    }\n    param = hcd->param;\n\n    switch (evt) {\n    case VSF_EVT_INIT:\n        hcd->rh_speed = USB_SPEED_FULL;\n        musb = hcd->priv = vsf_usbh_malloc(sizeof(*musb));\n        if (NULL == musb) {\n            VSF_USB_ASSERT(false);\n            return VSF_ERR_NOT_ENOUGH_RESOURCES;\n        }\n        memset(musb, 0, sizeof(*musb));\n        musb->hcd = hcd;\n\n        {\n            usb_hc_ip_cfg_t cfg = {\n                .priority       = param->priority,\n                .irqhandler     = __vk_musb_fdrc_hcd_isrhandler,\n                .param          = musb,\n            };\n            param->op->Init(&cfg);\n        }\n        {\n            vk_musb_fdrc_hc_ip_info_t info;\n            param->op->GetInfo(&info.use_as__usb_hc_ip_info_t);\n            musb->reg.info = info.use_as__vk_musb_fdrc_reg_info_t;\n#if defined(VSF_MUSB_FDRC_NO_EP_IDX) || defined(VSF_MUSB_FDRC_NO_HWFIFO)\n            musb->reg.__cur_ep = 0;\n#endif\n            reg = &musb->reg;\n            vk_musb_fdrc_fifo_init(reg);\n            musb->epnum = info.ep_num;\n            // ep0 is reserved for control transfer\n            musb->ep_out_mask = musb->ep_in_mask = (0xFFFF & ~((1 << musb->epnum) - 1)) | 1;\n        }\n\n        // POWER MUST be cleared in param->op->Init\n//        reg->Common->Power = 0;\n        vk_musb_fdrc_interrupt_init(reg);\n        reg->Common->IntrUSBE = MUSB_INTRUSBE_CONN;\n        reg->Common->IntrTx1E = 1 << 0;      // enable ep0 interrupt\n        reg->Common->DevCtl = MUSB_DEVCTL_SESSION | MUSB_DEVCTL_HOSTREQ;\n        musb->state = MUSB_FDRC_HCD_STATE_WAIT_HOSTMODE;\n        // fall through\n    case VSF_EVT_TIMER:\n        VSF_USB_ASSERT(MUSB_FDRC_HCD_STATE_WAIT_HOSTMODE == musb->state);"}]} */
/* Direct-link CBMC proof for real VSF source/component/usb/driver/otg/musb/fdrc/vsf_musb_fdrc_hcd.c:
 * verifies:
 *   1. __vk_musb_fdrc_hcd_init_evthandler null musb/reg pointer guard on VSF_EVT_TIMER
 *      even when VSF_USB_ASSERT is compiled out.
 *   2. Bounded reset retry (VSF_MUSB_FDRC_HCD_RESET_RETRY_MAX) at WAIT_RESET_CLEAR:
 *      unresponsive device cleanly disconnects, clears FAddr, returns to WAIT_CONNECT,
 *      re-arms MUSB_INTRUSBE_CONN, and allows subsequent enumeration.
 *   3. Delayed attach before retry limit succeeds without spurious disconnect.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBH_CLASS_IMPLEMENT_HCD__
#define __VSF_USBH_CLASS_IMPLEMENT_HUB__
#include "kernel/vsf_kernel.h"
#include "component/usb/host/vsf_usbh.h"
#include "component/usb/driver/otg/musb/fdrc/vsf_musb_fdrc_hcd.h"
#include "component/usb/driver/otg/musb/fdrc/__vsf_musb_fdrc_common.h"

extern unsigned int nondet_uint(void);

enum {
    CBMC_MUSB_EVT_CONN  = VSF_EVT_USER + 0x000,
    CBMC_MUSB_EVT_RESET = VSF_EVT_USER + 0x200,
};

static uint64_t g_hcd_slot[32];
static bool g_hcd_slot_in_use = false;

static vk_musb_fdrc_common_reg_t g_common_reg;
static vk_musb_fdrc_ep_reg_t g_ep_regs[4];
static vk_musb_fdrc_fifo_reg_t g_fifo_reg;
static vk_musb_fdrc_epn_dynfifo_reg_t g_dynfifo_reg;

static vsf_teda_t *g_hcd_teda = NULL;
static vk_usbh_dev_t g_fake_dev;
static vk_usbh_dev_t *g_last_disconn_dev = NULL;
static uint32_t g_timer_set_cnt = 0u;
static uint32_t g_new_dev_cnt = 0u;
static enum usb_device_speed_t g_last_new_speed = USB_SPEED_UNKNOWN;
static uint32_t g_disconn_cnt = 0u;

void *__vsf_cbmc_usbh_malloc(uint_fast32_t size)
{
    __CPROVER_assert(size <= sizeof(g_hcd_slot), "hcd allocation fits static slot");
    __CPROVER_assert(!g_hcd_slot_in_use, "single-slot allocator not double-allocated");
    g_hcd_slot_in_use = true;
    return g_hcd_slot;
}

void *__vsf_cbmc_usbh_malloc_aligned(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    return __vsf_cbmc_usbh_malloc(size);
}

void __vsf_cbmc_usbh_free(void *buffer)
{
    if (buffer == (void *)g_hcd_slot) {
        g_hcd_slot_in_use = false;
    }
}

vsf_gint_state_t vsf_disable_interrupt(void) { return 0u; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state) { return state; }
vsf_sched_lock_status_t vsf_forced_sched_lock(void) { return 0u; }
void vsf_forced_sched_unlock(vsf_sched_lock_status_t state) { (void)state; }

int_fast8_t __vsf_arch_ffs(uintalu_t a)
{
    return (a == 0u) ? -1 : (int_fast8_t)__builtin_ctz((unsigned int)a);
}

int_fast8_t __vsf_arch_ffz(uintalu_t a) { return __vsf_arch_ffs(~a); }

int_fast8_t vsf_ffz32(uint_fast32_t value)
{
    uint32_t v = ~(uint32_t)value;
    return (v == 0u) ? -1 : (int_fast8_t)__builtin_ctz(v);
}

int_fast8_t vsf_ffs32(uint_fast32_t value)
{
    uint32_t v = (uint32_t)value;
    return (v == 0u) ? -1 : (int_fast8_t)__builtin_ctz(v);
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (vsf_systimer_tick_t)time_ms;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)priority;
    (void)feature;
    g_hcd_teda = vsf_container_of(this_ptr, vsf_teda_t, use_as__vsf_eda_t);
    return VSF_ERR_NONE;
}

vsf_err_t vsf_teda_set_timer(vsf_systimer_tick_t tick)
{
    (void)tick;
    g_timer_set_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_teda_cancel_timer(vsf_teda_t *this_ptr) { (void)this_ptr; return VSF_ERR_NONE; }
vsf_err_t vsf_teda_cancel_timer(void) { return VSF_ERR_NONE; }
vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt) { (void)this_ptr; (void)evt; return VSF_ERR_NONE; }
vsf_err_t vsf_eda_post_msg(vsf_eda_t *this_ptr, void *msg) { (void)this_ptr; (void)msg; return VSF_ERR_NONE; }
void *vsf_eda_get_cur_msg(void) { return NULL; }
void vk_usbh_hcd_urb_free_buffer(vk_usbh_hcd_urb_t *urb) { (void)urb; }
void vk_usbh_hcd_urb_complete(vk_usbh_hcd_urb_t *urb) { (void)urb; }

vk_usbh_dev_t *vk_usbh_new_device(vk_usbh_t *usbh, enum usb_device_speed_t speed,
                                  vk_usbh_dev_t *dev_hub, uint_fast8_t idx)
{
    (void)usbh;
    (void)dev_hub;
    (void)idx;
    g_new_dev_cnt++;
    g_last_new_speed = speed;
    return &g_fake_dev;
}

void vk_usbh_disconnect_device(vk_usbh_t *usbh, vk_usbh_dev_t *dev)
{
    (void)usbh;
    g_disconn_cnt++;
    g_last_disconn_dev = dev;
}

static vsf_err_t __cbmc_ip_init(usb_hc_ip_cfg_t *cfg) { (void)cfg; return VSF_ERR_NONE; }

static void __cbmc_ip_get_info(usb_hc_ip_info_t *info)
{
    vk_musb_fdrc_hc_ip_info_t *minfo = (vk_musb_fdrc_hc_ip_info_t *)info;
    memset(minfo, 0, sizeof(*minfo));
    minfo->use_as__usb_hc_ip_info_t.ep_num = 4u;
    minfo->use_as__vk_musb_fdrc_reg_info_t.Common = &g_common_reg;
    minfo->use_as__vk_musb_fdrc_reg_info_t.EP = g_ep_regs;
    minfo->use_as__vk_musb_fdrc_reg_info_t.FIFO = &g_fifo_reg;
    minfo->use_as__vk_musb_fdrc_reg_info_t.DynFIFO = &g_dynfifo_reg;
}

static const i_usb_hc_ip_t __cbmc_hc_ip = {
    .Init    = __cbmc_ip_init,
    .GetInfo = __cbmc_ip_get_info,
};

#include "component/usb/driver/otg/musb/fdrc/vsf_musb_fdrc_hcd.c"

static void init_hcd_wait_connect(vk_usbh_hcd_t *hcd, vk_musb_fdrc_hcd_param_t *param,
                                  vk_musb_fdrc_hcd_t *musb, vsf_eda_t *eda)
{
    g_common_reg = (vk_musb_fdrc_common_reg_t){ 0 };
    *hcd = (vk_usbh_hcd_t){ 0 };
    *param = (vk_musb_fdrc_hcd_param_t){ 0 };
    *musb = (vk_musb_fdrc_hcd_t){ 0 };

    param->op = &__cbmc_hc_ip;
    hcd->drv = &vk_musb_fdrc_hcd_drv;
    hcd->param = param;
    hcd->priv = musb;

    musb->hcd = hcd;
    musb->reg.Common = &g_common_reg;
    musb->reg.EP = g_ep_regs;
    musb->reg.FIFO = &g_fifo_reg;
    musb->reg.DynFIFO = &g_dynfifo_reg;
    musb->epnum = 4u;
    musb->ep_out_mask = musb->ep_in_mask = 0xFFF1u;
    musb->state = MUSB_FDRC_HCD_STATE_WAIT_HOSTMODE;

    vsf_err_t err = __vk_musb_fdrc_hcd_init_evthandler(eda, VSF_EVT_TIMER, hcd);
    __CPROVER_assert(err == VSF_ERR_NOT_READY, "stays wait_hostmode without HOSTMODE");
    g_common_reg.DevCtl |= MUSB_DEVCTL_HOSTMODE;
    err = __vk_musb_fdrc_hcd_init_evthandler(eda, VSF_EVT_TIMER, hcd);
    __CPROVER_assert(err == VSF_ERR_NONE, "hostmode transition succeeds");
    __CPROVER_assert(g_hcd_teda == &musb->teda, "teda initialized");
}

int main(void)
{
    vk_usbh_hcd_t hcd = { 0 };
    vk_musb_fdrc_hcd_param_t param = { 0 };
    vk_musb_fdrc_hcd_t musb = { 0 };
    vsf_eda_t eda = { 0 };

    unsigned int scenario = nondet_uint();
    __CPROVER_assume(scenario < 3u);

    if (scenario == 0u) {
        /* 1. Null musb/reg pointer guard in init timer handler */
        hcd.param = &param;
        vsf_err_t err = __vk_musb_fdrc_hcd_init_evthandler(&eda, VSF_EVT_TIMER, &hcd);
        __CPROVER_assert(err == VSF_ERR_FAIL, "null priv returns VSF_ERR_FAIL");
    } else if (scenario == 1u) {
        /* 2. Reset timeout disconnects dead device and re-arms CONN */
        init_hcd_wait_connect(&hcd, &param, &musb, &eda);
        vsf_eda_t *teda_eda = &musb.teda.use_as__vsf_eda_t;

        __vk_musb_fdrc_hcd_evthandler(teda_eda, CBMC_MUSB_EVT_CONN);
        g_common_reg.DevCtl = MUSB_DEVCTL_HOSTMODE | MUSB_DEVCTL_FSDEV;
        __vk_musb_fdrc_hcd_evthandler(teda_eda, VSF_EVT_TIMER);
        __vk_musb_fdrc_hcd_evthandler(teda_eda, VSF_EVT_TIMER);
        __CPROVER_assert(g_new_dev_cnt == 1u, "initial attach succeeded");

        g_common_reg.FAddr = 3u;
        g_common_reg.DevCtl = MUSB_DEVCTL_HOSTMODE;
        __vk_musb_fdrc_hcd_reset_dev(&hcd, NULL);
        __vk_musb_fdrc_hcd_evthandler(teda_eda, CBMC_MUSB_EVT_RESET);
        __vk_musb_fdrc_hcd_evthandler(teda_eda, VSF_EVT_TIMER);

        for (unsigned int i = 0u; i < VSF_MUSB_FDRC_HCD_RESET_RETRY_MAX; i++) {
            __vk_musb_fdrc_hcd_evthandler(teda_eda, VSF_EVT_TIMER);
            __CPROVER_assert(g_disconn_cnt == 0u, "no disconnect before retry budget");
        }

        uint32_t timers_before_timeout = g_timer_set_cnt;
        __vk_musb_fdrc_hcd_evthandler(teda_eda, VSF_EVT_TIMER);
        __CPROVER_assert(g_timer_set_cnt == timers_before_timeout, "no timer armed on timeout");
        __CPROVER_assert(g_disconn_cnt == 1u, "dead device disconnected");
        __CPROVER_assert(g_last_disconn_dev == &g_fake_dev, "disconnected tracked dev");
        __CPROVER_assert(g_common_reg.FAddr == 0u, "FAddr cleared on timeout");
        __CPROVER_assert(g_common_reg.IntrUSBE == MUSB_INTRUSBE_CONN, "CONN IRQ re-enabled");
        __CPROVER_assert(__vk_musb_fdrc_hcd_is_dev_reset(&hcd, NULL), "port back in wait_connect");

        __vk_musb_fdrc_hcd_evthandler(teda_eda, CBMC_MUSB_EVT_CONN);
        g_common_reg.DevCtl = MUSB_DEVCTL_HOSTMODE | MUSB_DEVCTL_FSDEV;
        __vk_musb_fdrc_hcd_evthandler(teda_eda, VSF_EVT_TIMER);
        __vk_musb_fdrc_hcd_evthandler(teda_eda, VSF_EVT_TIMER);
        __CPROVER_assert(g_new_dev_cnt == 2u, "subsequent connect enumerates cleanly");
        __CPROVER_assert(!__vk_musb_fdrc_hcd_is_dev_reset(&hcd, NULL), "port connected");
    } else {
        /* 3. Delayed attach within retry budget connects as LSDEV */
        init_hcd_wait_connect(&hcd, &param, &musb, &eda);
        vsf_eda_t *teda_eda = &musb.teda.use_as__vsf_eda_t;

        __vk_musb_fdrc_hcd_evthandler(teda_eda, CBMC_MUSB_EVT_CONN);
        __vk_musb_fdrc_hcd_evthandler(teda_eda, VSF_EVT_TIMER);
        __vk_musb_fdrc_hcd_evthandler(teda_eda, VSF_EVT_TIMER);
        __CPROVER_assert(g_disconn_cnt == 0u, "still within retry budget");

        g_common_reg.DevCtl = MUSB_DEVCTL_HOSTMODE | MUSB_DEVCTL_LSDEV;
        __vk_musb_fdrc_hcd_evthandler(teda_eda, VSF_EVT_TIMER);
        __CPROVER_assert(g_new_dev_cnt == 1u, "delayed attach succeeded");
        __CPROVER_assert(g_last_new_speed == USB_SPEED_LOW, "low-speed detected");
        __CPROVER_assert(!__vk_musb_fdrc_hcd_is_dev_reset(&hcd, NULL), "port connected");
    }

    return 0;
}
