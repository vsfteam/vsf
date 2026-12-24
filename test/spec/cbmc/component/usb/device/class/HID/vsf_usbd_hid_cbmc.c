/* @cbmc-json {"sources": ["source/component/usb/device/class/HID/vsf_usbd_HID.c"], "flags": ["-DVSF_CBMC_USE_USBD=1", "-DVSF_CBMC_USE_USBD_HID=1", "-DVSF_CBMC_USE_KERNEL=1", "-std=gnu11"], "unwind": 4, "cfg": "usb", "lower_plooc": true} */
/* Direct-link CBMC proof for real VSF component/usb/device/class/HID/vsf_usbd_HID.c:
 * 1. When vk_usbd_ep_send fails, report->changed, report->idle_cnt, hid->cur_report,
 *    hid->cur_in_id, and !hid->busy are preserved so the IN report is retried later.
 * 2. When vk_usbd_ep_recv fails in VSF_EVT_INIT or vk_usbd_hid_out_report_processed,
 *    hid->out_rearm_pending is set and VSF_EVT_TIMER retries re-arming EP OUT,
 *    clearing out_rearm_pending iff vk_usbd_ep_recv succeeds. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_USBD_CLASS_IMPLEMENT
#define __VSF_USBD_HID_CLASS_IMPLEMENT
#include "component/usb/device/vsf_usbd.h"
#include "component/usb/device/class/HID/vsf_usbd_HID.h"

static vsf_err_t __hid_ep_send_ret = VSF_ERR_NONE;
static vsf_err_t __hid_ep_recv_ret = VSF_ERR_NONE;
static uint32_t __hid_ep_send_cnt = 0u;
static uint32_t __hid_ep_recv_cnt = 0u;
static uint32_t __hid_timer_set_cnt = 0u;

vsf_gint_state_t vsf_disable_interrupt(void) { return 0u; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state) { return state; }
vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms)
{
    return (vsf_systimer_tick_t)time_ms;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *this_ptr, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)this_ptr;
    (void)priority;
    (void)feature;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_teda_set_timer(vsf_systimer_tick_t tick)
{
    (void)tick;
    __hid_timer_set_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_teda_set_timer_ex(vsf_teda_t *this_ptr, vsf_systimer_tick_t tick)
{
    (void)this_ptr;
    (void)tick;
    __hid_timer_set_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_teda_cancel_timer(vsf_teda_t *this_ptr)
{
    (void)this_ptr;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_fini(vsf_eda_t *this_ptr)
{
    (void)this_ptr;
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

void *vsf_eda_get_cur_msg(void) { return NULL; }

vk_usbd_ifs_t *vk_usbd_get_ifs(vk_usbd_dev_t *dev, uint_fast8_t ifs_no)
{
    (void)dev;
    (void)ifs_no;
    return NULL;
}

vk_usbd_desc_t *vk_usbd_get_descriptor(
    vk_usbd_desc_t *desc, uint_fast8_t desc_num, uint_fast8_t type, uint_fast8_t index, uint_fast16_t lanid)
{
    (void)desc;
    (void)desc_num;
    (void)type;
    (void)index;
    (void)lanid;
    return NULL;
}

vsf_err_t vk_usbd_ep_send(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    (void)dev;
    (void)trans;
    __hid_ep_send_cnt++;
    return __hid_ep_send_ret;
}

vsf_err_t vk_usbd_ep_recv(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    (void)dev;
    (void)trans;
    __hid_ep_recv_cnt++;
    return __hid_ep_recv_ret;
}

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static void __verify_in_send_fail_preserve(
    vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs, vk_usbd_hid_t *hid, vk_usbd_hid_report_t *reports)
{
    __CPROVER_assert(vk_usbd_hid.init(dev, ifs) == VSF_ERR_NONE, "HID init succeeds");
    hid->teda.fn.evthandler(&hid->teda.use_as__vsf_eda_t, VSF_EVT_INIT);

    uint8_t sym_idle = __nondet_u8();
    __CPROVER_assume((sym_idle >= 1u) && (sym_idle <= 10u));
    reports[0].changed = true;
    reports[0].idle_cnt = sym_idle;
    hid->cur_in_id = 0x5Au;
    hid->cur_report = 0u;
    hid->busy = false;

    bool fail_send = (__nondet_u8() & 1u) != 0u;
    __hid_ep_send_ret = fail_send ? VSF_ERR_FAIL : VSF_ERR_NONE;
    hid->teda.fn.evthandler(&hid->teda.use_as__vsf_eda_t, VSF_EVT_USER);

    __CPROVER_assert(__hid_ep_send_cnt == 1u, "IN report send attempted");
    if (fail_send) {
        __CPROVER_assert(reports[0].changed, "ep_send failure preserves report->changed");
        __CPROVER_assert(reports[0].idle_cnt == sym_idle, "ep_send failure preserves idle_cnt");
        __CPROVER_assert(hid->cur_report == 0u, "ep_send failure preserves cur_report");
        __CPROVER_assert(hid->cur_in_id == 0x5Au, "ep_send failure preserves cur_in_id");
        __CPROVER_assert(!hid->busy, "ep_send failure leaves !busy for retry");

        __hid_ep_send_ret = VSF_ERR_NONE;
        hid->teda.fn.evthandler(&hid->teda.use_as__vsf_eda_t, VSF_EVT_TIMER);
        __CPROVER_assert(__hid_ep_send_cnt == 2u, "timer retries pending IN report");
        __CPROVER_assert(!reports[0].changed, "successful retry clears report->changed");
        __CPROVER_assert(reports[0].idle_cnt == 0u, "successful retry resets idle_cnt");
        __CPROVER_assert(hid->cur_in_id == reports[0].id, "successful retry records cur_in_id");
        __CPROVER_assert(hid->cur_report == 1u, "successful retry advances cur_report");
        __CPROVER_assert(hid->busy, "successful retry marks hid->busy");
    } else {
        __CPROVER_assert(!reports[0].changed, "successful send clears report->changed");
        __CPROVER_assert(reports[0].idle_cnt == 0u, "successful send resets idle_cnt");
        __CPROVER_assert(hid->cur_in_id == reports[0].id, "successful send records cur_in_id");
        __CPROVER_assert(hid->cur_report == 1u, "successful send advances cur_report");
        __CPROVER_assert(hid->busy, "successful send marks hid->busy");
    }
}

static void __verify_out_rearm_on_init(
    vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs, vk_usbd_hid_t *hid)
{
    bool fail_init = (__nondet_u8() & 1u) != 0u;
    bool retry_ok = (__nondet_u8() & 1u) != 0u;

    __CPROVER_assert(vk_usbd_hid.init(dev, ifs) == VSF_ERR_NONE, "HID init succeeds");
    __hid_ep_recv_ret = fail_init ? VSF_ERR_FAIL : VSF_ERR_NONE;
    hid->teda.fn.evthandler(&hid->teda.use_as__vsf_eda_t, VSF_EVT_INIT);

    __CPROVER_assert(__hid_ep_recv_cnt == 1u, "INIT attempts ep_recv once");
    __CPROVER_assert(hid->out_rearm_pending == fail_init,
                     "out_rearm_pending matches INIT ep_recv failure");

    __hid_ep_recv_ret = retry_ok ? VSF_ERR_NONE : VSF_ERR_FAIL;
    hid->teda.fn.evthandler(&hid->teda.use_as__vsf_eda_t, VSF_EVT_TIMER);
    if (fail_init) {
        __CPROVER_assert(__hid_ep_recv_cnt == 2u, "TIMER retries failed INIT ep_recv");
        __CPROVER_assert(hid->out_rearm_pending == !retry_ok,
                         "TIMER clears out_rearm_pending iff retry succeeds");
    } else {
        __CPROVER_assert(__hid_ep_recv_cnt == 1u, "TIMER skips re-arm when not pending");
        __CPROVER_assert(!hid->out_rearm_pending, "out_rearm_pending remains false");
    }
}

static void __verify_out_rearm_on_processed(
    vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs, vk_usbd_hid_t *hid, vk_usbd_hid_report_t *reports)
{
    __CPROVER_assert(vk_usbd_hid.init(dev, ifs) == VSF_ERR_NONE, "HID init succeeds");
    hid->teda.fn.evthandler(&hid->teda.use_as__vsf_eda_t, VSF_EVT_INIT);
    __CPROVER_assert(!hid->out_rearm_pending, "INIT ep_recv succeeded");

    hid->report_from_control = false;
    bool fail_proc = (__nondet_u8() & 1u) != 0u;
    __hid_ep_recv_ret = fail_proc ? VSF_ERR_FAIL : VSF_ERR_NONE;
    vk_usbd_hid_out_report_processed(hid, &reports[1]);

    __CPROVER_assert(__hid_ep_recv_cnt == 2u, "out_report_processed calls ep_recv");
    __CPROVER_assert(hid->out_rearm_pending == fail_proc,
                     "out_report_processed tracks ep_recv failure in out_rearm_pending");

    if (fail_proc) {
        __hid_ep_recv_ret = VSF_ERR_NONE;
        hid->teda.fn.evthandler(&hid->teda.use_as__vsf_eda_t, VSF_EVT_TIMER);
        __CPROVER_assert(__hid_ep_recv_cnt == 3u, "TIMER retries after processed ep_recv failure");
        __CPROVER_assert(!hid->out_rearm_pending, "successful TIMER retry clears out_rearm_pending");
        __CPROVER_assert(hid->transact_out.use_as__vsf_mem_t.size == hid->rx_buffer.size,
                         "TIMER retry restores transact_out size");
    }
}

int main(void)
{
    uint8_t in_buf[8] = { 0 };
    uint8_t out_buf[8] = { 0 };
    uint8_t rx_buf[8] = { 0 };
    vk_usbd_hid_report_t reports[2] = {
        VSF_USBD_HID_REPORT(USB_HID_REPORT_INPUT, 1u, in_buf, sizeof(in_buf), 0u),
        VSF_USBD_HID_REPORT(USB_HID_REPORT_OUTPUT, 2u, out_buf, sizeof(out_buf), 0u),
    };
    vk_usbd_hid_t hid = {
        .ep_out = 0x01u,
        .ep_in = 0x81u,
        .num_of_report = 2u,
        .rx_buffer = { .buffer = rx_buf, .size = sizeof(rx_buf) },
        .reports = reports,
    };
    vk_usbd_ifs_t ifs = { .class_op = &vk_usbd_hid, .class_param = &hid };
    vk_usbd_cfg_t cfg = { .num_of_ifs = 1u, .ifs = &ifs };
    vk_usbd_dev_t dev = { .num_of_config = 1u, .config = &cfg };

    uint8_t scenario = __nondet_u8();
    __CPROVER_assume(scenario <= 2u);
    if (scenario == 0u) {
        __verify_in_send_fail_preserve(&dev, &ifs, &hid, reports);
    } else if (scenario == 1u) {
        __verify_out_rearm_on_init(&dev, &ifs, &hid);
    } else {
        __verify_out_rearm_on_processed(&dev, &ifs, &hid, reports);
    }
    return 0;
}
