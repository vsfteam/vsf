/* @cbmc-json {"name": "vsf_usbd_msc", "group": "component", "sources": ["source/component/usb/device/class/MSC/vsf_usbd_MSC.c"], "flags": ["-Itest/spec/cbmc/cfg/usb_ext", "-std=gnu11"], "unwind": 4, "cfg_dir": "test/spec/cbmc/component/usb/device/class/MSC", "lower_plooc": true, "mutants": [{"name": "revert_msc_error_out_stall_csw", "file": "source/component/usb/device/class/MSC/vsf_usbd_MSC.c", "find": "        if (cbw->dCBWDataTransferLength > 0) {\n            vk_usbd_ep_stall(msc->dev, msc->ep_out);\n        }", "replace": "        if (cbw->dCBWDataTransferLength > 0) {\n            vk_usbd_ep_stall(msc->dev, msc->ep_out);\n            return;\n        }"}, {"name": "revert_msc_residue_underflow", "file": "source/component/usb/device/class/MSC/vsf_usbd_MSC.c", "find": "        if (csw->dCSWDataResidue >= (uint32_t)msc->reply_len) {\n            csw->dCSWDataResidue -= (uint32_t)msc->reply_len;\n        } else {\n            csw->dCSWDataResidue = 0;\n        }", "replace": "        csw->dCSWDataResidue -= msc->reply_len;"}, {"name": "revert_msc_cbw_validate_before_init", "file": "source/component/usb/device/class/MSC/vsf_usbd_MSC.c", "find": "    if (    (trans->size > 0)\n        ||  (cbw->dCBWSignature != cpu_to_le32(USB_MSC_CBW_SIGNATURE))\n        ||  (cbw->bCBWCBLength < 1) || (cbw->bCBWCBLength > 16)) {\n        __vk_usbd_msc_error(msc, USB_MSC_CSW_PHASE_ERROR);\n        return;\n    }\n    if ((cbw->bCBWLUN > msc->max_lun) || (cbw->bCBWLUN > 7)) {\n        __vk_usbd_msc_error(msc, USB_MSC_CSW_FAIL);\n        return;\n    }\n    if (!(msc->scsi_inited_mask & (1U << cbw->bCBWLUN))) {\n        vsf_eda_post_evt(&msc->eda, VSF_EVT_INIT_SCSI | cbw->bCBWLUN);\n        return;\n    }", "replace": "    if (!(msc->scsi_inited_mask & (1 << cbw->bCBWLUN))) {\n        vsf_eda_post_evt(&msc->eda, VSF_EVT_INIT_SCSI | cbw->bCBWLUN);\n        return;\n    }\n\n    if (    (trans->size > 0)\n        ||  (cbw->dCBWSignature != cpu_to_le32(USB_MSC_CBW_SIGNATURE))\n        ||  (cbw->bCBWCBLength < 1) || (cbw->bCBWCBLength > 16)) {\n        __vk_usbd_msc_error(msc, USB_MSC_CSW_PHASE_ERROR);\n        return;\n    }\n    if (cbw->bCBWLUN > msc->max_lun) {\n        __vk_usbd_msc_error(msc, USB_MSC_CSW_FAIL);\n        return;\n    }"}, {"name": "revert_msc_csw_status_ok", "file": "source/component/usb/device/class/MSC/vsf_usbd_MSC.c", "find": "            if (is_data_done) {\n                msc->ctx.csw.dCSWStatus = USB_MSC_CSW_OK;\n                __vk_usbd_msc_send_csw(msc);\n            }", "replace": "            if (is_data_done) {\n                __vk_usbd_msc_send_csw(msc);\n            }"}, {"name": "revert_msc_error_stale_reply_len", "file": "source/component/usb/device/class/MSC/vsf_usbd_MSC.c", "find": "    if (msc->reply_len > 0) {\n        msc->reply_len = 0;\n    }\n    msc->ctx.csw.dCSWStatus = error;", "replace": "    msc->ctx.csw.dCSWStatus = error;"}]} */
/* Direct-link CBMC proof for real VSF component/usb/device/class/MSC/vsf_usbd_MSC.c:
 * 1. Invalid CBWs (short transfer, bad signature, bad bCBWCBLength, or LUN > max_lun / > 7)
 *    are rejected with PHASE_ERROR / FAIL before scsi_inited_mask or vk_scsi_init.
 * 2. Bulk-Out error stall still sends CSW (never deadlocks without CSW).
 * 3. Completed CSW always sets dCSWStatus = USB_MSC_CSW_OK (no bmCBWFlags union alias)
 *    and clamps dCSWDataResidue subtraction (no uint32 underflow). */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_SCSI_CLASS_INHERIT__
#define __VSF_USBD_CLASS_IMPLEMENT
#define __VSF_USBD_MSC_CLASS_IMPLEMENT
#include "component/usb/device/vsf_usbd.h"
#include "component/usb/device/class/MSC/vsf_usbd_MSC.h"

enum {
    CBMC_MSC_EP_IN  = USB_DIR_IN | 1u,
    CBMC_MSC_EP_OUT = USB_DIR_OUT | 1u,
};

static struct {
    uint32_t    send_cnt;
    uint8_t     last_send_ep;
    uint32_t    last_send_size;
    uint8_t     last_csw_status;
    uint32_t    last_csw_residue;
    uint32_t    last_csw_sig;
    bool        csw_sent;
    uint32_t    stall_cnt;
    uint8_t     last_stall_ep;
    uint32_t    recv_cnt;
    bool        eda_init_called;
    bool        scsi_init_posted;
    bool        scsi_init_called;
    bool        scsi_exec_called;
    bool        scsi_buf_mode;
    int_fast32_t eda_ret_val;
    void       (*last_in_finish)(void *);
    void       *last_in_param;
    void       (*last_out_finish)(void *);
    void       *last_out_param;
    uint8_t     scsi_buf[64];
} __g_cbmc_msc;

vsf_gint_state_t vsf_disable_interrupt(void) { return 0u; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state) { (void)state; return 0u; }

vsf_err_t vk_usbd_ep_send(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    (void)dev;
    __g_cbmc_msc.send_cnt++;
    __g_cbmc_msc.last_send_ep = trans->ep;
    __g_cbmc_msc.last_send_size = trans->size;
    if (trans->size == sizeof(usb_msc_csw_t) && trans->buffer != NULL &&
        trans->buffer != __g_cbmc_msc.scsi_buf) {
        const usb_msc_csw_t *csw = (const usb_msc_csw_t *)trans->buffer;
        __g_cbmc_msc.csw_sent = true;
        __g_cbmc_msc.last_csw_sig = csw->dCSWSignature;
        __g_cbmc_msc.last_csw_status = csw->dCSWStatus;
        __g_cbmc_msc.last_csw_residue = csw->dCSWDataResidue;
    } else {
        __g_cbmc_msc.last_in_finish = trans->on_finish;
        __g_cbmc_msc.last_in_param = trans->param;
    }
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbd_ep_recv(vk_usbd_dev_t *dev, vk_usbd_trans_t *trans)
{
    (void)dev;
    __g_cbmc_msc.recv_cnt++;
    __g_cbmc_msc.last_out_finish = trans->on_finish;
    __g_cbmc_msc.last_out_param = trans->param;
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbd_ep_stall(vk_usbd_dev_t *dev, uint_fast8_t ep)
{
    (void)dev;
    __g_cbmc_msc.stall_cnt++;
    __g_cbmc_msc.last_stall_ep = (uint8_t)ep;
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbd_ep_send_stream(vk_usbd_ep_stream_t *stream, uint_fast32_t size)
{
    (void)stream;
    (void)size;
    return VSF_ERR_NONE;
}

vsf_err_t vk_usbd_ep_recv_stream(vk_usbd_ep_stream_t *stream, uint_fast32_t size)
{
    (void)stream;
    (void)size;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *pthis, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)pthis;
    (void)priority;
    (void)feature;
    __g_cbmc_msc.eda_init_called = true;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *this_ptr, vsf_evt_t evt)
{
    (void)this_ptr;
    if ((evt & ~0xFF) == (VSF_EVT_USER + 0x100)) {
        __g_cbmc_msc.scsi_init_posted = true;
    }
    return VSF_ERR_NONE;
}

uintptr_t vsf_eda_get_return_value(void)
{
    return (uintptr_t)__g_cbmc_msc.eda_ret_val;
}

vsf_err_t vsf_stream_init(vsf_stream_t *stream)
{
    (void)stream;
    return VSF_ERR_NONE;
}

vsf_err_t vk_scsi_init(vk_scsi_t *pthis)
{
    (void)pthis;
    __g_cbmc_msc.scsi_init_called = true;
    return VSF_ERR_NONE;
}

bool vk_scsi_prepare_buffer(vk_scsi_t *pthis, uint8_t *cbd, vsf_mem_t *mem)
{
    (void)pthis;
    (void)cbd;
    if (__g_cbmc_msc.scsi_buf_mode) {
        mem->buffer = __g_cbmc_msc.scsi_buf;
        mem->size = sizeof(__g_cbmc_msc.scsi_buf);
        return true;
    }
    mem->buffer = NULL;
    mem->size = 0u;
    return false;
}

vsf_err_t vk_scsi_execute(vk_scsi_t *pthis, uint8_t *cbd, vsf_mem_t *mem)
{
    (void)pthis;
    (void)cbd;
    (void)mem;
    __g_cbmc_msc.scsi_exec_called = true;
    return VSF_ERR_NONE;
}

vsf_err_t vk_scsi_execute_stream(vk_scsi_t *pthis, uint8_t *cbd, vsf_stream_t *stream)
{
    (void)pthis;
    (void)cbd;
    (void)stream;
    __g_cbmc_msc.scsi_exec_called = true;
    return VSF_ERR_NONE;
}

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static uint32_t __nondet_u32(void)
{
    uint32_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static int32_t __nondet_i32(void)
{
    int32_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static void __init_msc(vk_usbd_dev_t *dev, vk_usbd_ifs_t *ifs, vk_usbd_msc_t *msc,
                       vk_scsi_t *scsi, vk_scsi_t **scsi_devs, vsf_stream_t *stream)
{
    memset(&__g_cbmc_msc, 0, sizeof(__g_cbmc_msc));
    memset(dev, 0, sizeof(*dev));
    memset(ifs, 0, sizeof(*ifs));
    memset(msc, 0, sizeof(*msc));
    memset(scsi, 0, sizeof(*scsi));
    scsi_devs[0] = scsi;

    vk_usbd_msc_t cfg_init = {
        USB_MSC_PARAM(CBMC_MSC_EP_IN, CBMC_MSC_EP_OUT, stream, 0u, scsi_devs)
    };
    memcpy(msc, &cfg_init, sizeof(*msc));
    ifs->class_op = &vk_usbd_msc;
    ifs->class_param = msc;

    __CPROVER_assert(vk_usbd_msc.init(dev, ifs) == VSF_ERR_NONE, "MSC init succeeds");
    msc->eda.fn.evthandler(&msc->eda, VSF_EVT_INIT);
    __CPROVER_assert(__g_cbmc_msc.last_out_finish != NULL, "idle arms CBW OUT transfer");
}

static void __verify_cbw_validation_and_error(vk_usbd_msc_t *msc)
{
    uint32_t rem = __nondet_u32();
    uint32_t sig = __nondet_u32();
    uint32_t xfer_len = __nondet_u32();
    uint8_t cb_len = __nondet_u8();
    uint8_t lun = __nondet_u8();
    uint8_t flags = __nondet_u8();

    __CPROVER_assume(rem <= sizeof(usb_msc_cbw_t));
    msc->reply_len = __nondet_i32();
    msc->ep_stream.use_as__vk_usbd_trans_t.size = rem;
    msc->ctx.cbw.dCBWSignature = sig;
    msc->ctx.cbw.dCBWTag = 0xCAFEBABEu;
    msc->ctx.cbw.dCBWDataTransferLength = xfer_len;
    msc->ctx.cbw.bmCBWFlags = flags;
    msc->ctx.cbw.bCBWLUN = lun;
    msc->ctx.cbw.bCBWCBLength = cb_len;

    bool invalid_hdr = (rem > 0u) || (sig != cpu_to_le32(USB_MSC_CBW_SIGNATURE)) ||
                       (cb_len < 1u) || (cb_len > 16u);
    bool invalid_lun = (lun > msc->max_lun) || (lun > 7u);
    __CPROVER_assume(invalid_hdr || invalid_lun);

    __g_cbmc_msc.last_out_finish(msc);

    __CPROVER_assert(!__g_cbmc_msc.scsi_init_posted, "invalid CBW never posts SCSI init");
    __CPROVER_assert(msc->scsi_inited_mask == 0u, "invalid CBW never marks scsi_inited_mask");

    bool is_in = (flags & USB_DIR_MASK) == USB_DIR_IN;
    uint8_t expect_status = invalid_hdr ? USB_MSC_CSW_PHASE_ERROR : USB_MSC_CSW_FAIL;
    if (is_in && xfer_len > 0u) {
        __CPROVER_assert(__g_cbmc_msc.last_in_finish != NULL, "IN error sends ZLP first");
        __g_cbmc_msc.last_in_finish(msc);
    } else if (!is_in && xfer_len > 0u) {
        __CPROVER_assert(__g_cbmc_msc.stall_cnt == 1u && __g_cbmc_msc.last_stall_ep == CBMC_MSC_EP_OUT,
                         "OUT error stalls ep_out");
    }
    __CPROVER_assert(__g_cbmc_msc.csw_sent, "error path always sends CSW");
    __CPROVER_assert(__g_cbmc_msc.last_csw_status == expect_status, "CSW carries expected error status");
    __CPROVER_assert(__g_cbmc_msc.last_csw_residue == xfer_len, "error CSW preserves full residue");
}

static void __verify_csw_status_and_residue(vk_usbd_msc_t *msc)
{
    uint32_t xfer_len = __nondet_u32();
    int32_t reply_len = __nondet_i32();
    uint8_t flags = __nondet_u8();
    uint8_t buf_mode = __nondet_u8();

    __CPROVER_assume(buf_mode <= 1u);
    __CPROVER_assume(reply_len >= 0);

    msc->scsi_inited_mask = 1u;
    msc->ep_stream.use_as__vk_usbd_trans_t.size = 0u;
    msc->ctx.cbw.dCBWSignature = cpu_to_le32(USB_MSC_CBW_SIGNATURE);
    msc->ctx.cbw.dCBWTag = 0x13572468u;
    msc->ctx.cbw.dCBWDataTransferLength = xfer_len;
    msc->ctx.cbw.bmCBWFlags = flags;
    msc->ctx.cbw.bCBWLUN = 0u;
    msc->ctx.cbw.bCBWCBLength = 10u;
    __g_cbmc_msc.scsi_buf_mode = (buf_mode != 0u);

    __g_cbmc_msc.last_out_finish(msc);
    bool is_in = (flags & USB_DIR_MASK) == USB_DIR_IN;
    if (__g_cbmc_msc.scsi_buf_mode && !is_in && xfer_len > 0u) {
        __g_cbmc_msc.last_out_finish(msc);
    }

    msc->eda.fn.evthandler(&msc->eda, VSF_EVT_USER);
    __CPROVER_assert(__g_cbmc_msc.scsi_exec_called, "valid CBW executes SCSI");

    __g_cbmc_msc.eda_ret_val = reply_len;
    msc->eda.fn.evthandler(&msc->eda, VSF_EVT_RETURN);
    if (is_in && xfer_len > 0u && !msc->is_stream) {
        __CPROVER_assert(__g_cbmc_msc.last_in_finish != NULL, "IN buffered sends data before CSW");
        __g_cbmc_msc.last_in_finish(msc);
    } else if (is_in && xfer_len > 0u && msc->is_stream) {
        msc->ep_stream.callback.on_finish(msc);
    }

    __CPROVER_assert(__g_cbmc_msc.csw_sent, "completed transfer sends CSW");
    __CPROVER_assert(__g_cbmc_msc.last_csw_sig == cpu_to_le32(USB_MSC_CSW_SIGNATURE),
                     "CSW has valid signature");
    __CPROVER_assert(__g_cbmc_msc.last_csw_status == USB_MSC_CSW_OK,
                     "CSW status is OK and never aliased by bmCBWFlags");
    uint32_t expected_residue = 0u;
    if (xfer_len > 0u) {
        if ((uint32_t)reply_len <= xfer_len) {
            expected_residue = xfer_len - (uint32_t)reply_len;
        } else {
            expected_residue = 0u;
        }
    }
    __CPROVER_assert(__g_cbmc_msc.last_csw_residue == expected_residue,
                     "CSW dCSWDataResidue never underflows");
}

int main(void)
{
    vk_usbd_dev_t dev;
    vk_usbd_ifs_t ifs;
    vk_usbd_msc_t msc;
    vk_scsi_t scsi;
    vk_scsi_t *scsi_devs[1];
    vsf_stream_t stream = { 0 };

    __init_msc(&dev, &ifs, &msc, &scsi, scsi_devs, &stream);
    uint8_t scenario = __nondet_u8();
    __CPROVER_assume(scenario <= 1u);
    if (scenario == 0u) {
        __verify_cbw_validation_and_error(&msc);
    } else {
        __verify_csw_status_and_residue(&msc);
    }
    return 0;
}
