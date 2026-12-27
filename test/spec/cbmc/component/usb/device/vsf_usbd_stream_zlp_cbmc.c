/* @cbmc-json {"name": "vsf_usbd_stream_zlp", "group": "component", "sources": ["source/utilities/template/vsf_list.c"], "flags": ["-DVSF_CBMC_USE_USBD=1", "-DVSF_CBMC_USE_USBD_STREAM=1", "-std=gnu11"], "unwind": 4, "cfg": "usb", "lower_plooc": true, "mutants": [{"name": "omit_zlp_save_restore", "file": "source/component/usb/device/vsf_usbd.c", "find": "            stream_ep->cur_size = stream_ep->size;\n            stream_ep->use_as__vk_usbd_trans_t.zlp = stream_ep->zlp_save;\n            vk_usbd_ep_send(stream_ep->dev, &stream_ep->use_as__vk_usbd_trans_t);", "replace": "            stream_ep->cur_size = stream_ep->size;\n            vk_usbd_ep_send(stream_ep->dev, &stream_ep->use_as__vk_usbd_trans_t);"}]} */
/* Direct-link CBMC proof for real VSF component/usb/device/vsf_usbd.c:
 * proves vk_usbd_ep_send_stream() + __vk_usbd_stream_rx_on_trans_finish() preserves
 * stream_ep->zlp_save across chained simple_stream TX chunks in both transfer-mode
 * and transaction-mode DCDs, for both zlp=true and zlp=false.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "component/usb/device/vsf_usbd.c"

bool nondet_bool(void);

#define CBMC_EP_NUM   2u
#define CBMC_EP_IN    (CBMC_EP_NUM | USB_DIR_IN)
#define CBMC_EP_MPS   2u

cbmc_dcd_obj_t g_cbmc_dcd_obj;

static struct {
    uint8_t  chunks[2][CBMC_EP_MPS];
    uint32_t lens[2];
    uint8_t  head;
    uint8_t  count;
} __cbmc_stream;

void vsf_stream_connect_rx(vsf_stream_t *stream) { (void)stream; }
void vsf_stream_disconnect_rx(vsf_stream_t *stream) { (void)stream; }
void vsf_stream_connect_tx(vsf_stream_t *stream) { (void)stream; }
void vsf_stream_disconnect_tx(vsf_stream_t *stream) { (void)stream; }

uint_fast32_t vsf_stream_get_rbuf(vsf_stream_t *stream, uint8_t **ptr)
{
    (void)stream;
    if (__cbmc_stream.count == 0u) {
        if (ptr != NULL) {
            *ptr = NULL;
        }
        return 0u;
    }
    if (ptr != NULL) {
        *ptr = __cbmc_stream.chunks[__cbmc_stream.head];
    }
    return __cbmc_stream.lens[__cbmc_stream.head];
}

uint_fast32_t vsf_stream_read(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size)
{
    (void)stream;
    (void)buf;
    if (__cbmc_stream.count > 0u) {
        __cbmc_stream.head++;
        __cbmc_stream.count--;
        return size;
    }
    return 0u;
}

uint_fast32_t vsf_stream_write(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size)
{
    (void)stream; (void)buf; (void)size;
    return 0u;
}

uint_fast32_t vsf_stream_get_wbuf(vsf_stream_t *stream, uint8_t **ptr)
{
    (void)stream;
    if (ptr != NULL) {
        *ptr = NULL;
    }
    return 0u;
}

uint_fast32_t vsf_stream_get_free_size(vsf_stream_t *stream)
{
    (void)stream;
    return 0u;
}

static struct {
    bool     tx_mode;
    bool     armed;
    uint32_t last_size;
    bool     last_zlp;
    uint32_t zlp_pkt_cnt;
} __cbmc_dcd;

vsf_err_t cbmc_dcd_init(cbmc_dcd_obj_t *obj, usb_dc_cfg_t *cfg)
{
    (void)obj; (void)cfg;
    return VSF_ERR_NONE;
}
void cbmc_dcd_fini(cbmc_dcd_obj_t *obj) { (void)obj; }
void cbmc_dcd_reset(cbmc_dcd_obj_t *obj, usb_dc_cfg_t *cfg) { (void)obj; (void)cfg; }
void cbmc_dcd_connect(cbmc_dcd_obj_t *obj) { (void)obj; }
void cbmc_dcd_disconnect(cbmc_dcd_obj_t *obj) { (void)obj; }
void cbmc_dcd_wakeup(cbmc_dcd_obj_t *obj, bool set) { (void)obj; (void)set; }
void cbmc_dcd_set_address(cbmc_dcd_obj_t *obj, uint_fast8_t addr) { (void)obj; (void)addr; }
void cbmc_dcd_get_setup(cbmc_dcd_obj_t *obj, uint8_t *buffer) { (void)obj; (void)buffer; }
void cbmc_dcd_status_stage(cbmc_dcd_obj_t *obj, bool is_in) { (void)obj; (void)is_in; }
vsf_err_t cbmc_dcd_ep_add(cbmc_dcd_obj_t *obj, uint_fast8_t ep, usb_ep_type_t type, uint_fast16_t size)
{
    (void)obj; (void)ep; (void)type; (void)size;
    return VSF_ERR_NONE;
}
uint_fast8_t cbmc_dcd_ep_get_feature(cbmc_dcd_obj_t *obj, uint_fast8_t ep, uint_fast8_t feature)
{
    (void)obj; (void)ep; (void)feature;
    return __cbmc_dcd.tx_mode ? 0u : USB_DC_FEATURE_TRANSFER;
}
uint_fast16_t cbmc_dcd_ep_get_size(cbmc_dcd_obj_t *obj, uint_fast8_t ep)
{
    (void)obj; (void)ep;
    return CBMC_EP_MPS;
}
bool cbmc_dcd_ep_is_stalled(cbmc_dcd_obj_t *obj, uint_fast8_t ep) { (void)obj; (void)ep; return false; }
vsf_err_t cbmc_dcd_ep_set_stall(cbmc_dcd_obj_t *obj, uint_fast8_t ep) { (void)obj; (void)ep; return VSF_ERR_NONE; }
vsf_err_t cbmc_dcd_ep_clear_stall(cbmc_dcd_obj_t *obj, uint_fast8_t ep) { (void)obj; (void)ep; return VSF_ERR_NONE; }
uint_fast32_t cbmc_dcd_ep_get_data_size(cbmc_dcd_obj_t *obj, uint_fast8_t ep) { (void)obj; (void)ep; return 0u; }
vsf_err_t cbmc_dcd_ep_transaction_read_buffer(cbmc_dcd_obj_t *obj, uint_fast8_t ep, uint8_t *buf, uint_fast16_t size)
{
    (void)obj; (void)ep; (void)buf; (void)size;
    return VSF_ERR_NONE;
}
vsf_err_t cbmc_dcd_ep_transaction_write_buffer(cbmc_dcd_obj_t *obj, uint_fast8_t ep, uint8_t *buf, uint_fast16_t size)
{
    (void)obj; (void)ep; (void)buf; (void)size;
    return VSF_ERR_NONE;
}
vsf_err_t cbmc_dcd_ep_transaction_set_data_size(cbmc_dcd_obj_t *obj, uint_fast8_t ep, uint_fast16_t size)
{
    (void)obj; (void)ep;
    __cbmc_dcd.armed = true;
    __cbmc_dcd.last_size = (uint32_t)size;
    if (size == 0u) {
        __cbmc_dcd.zlp_pkt_cnt++;
    }
    return VSF_ERR_NONE;
}
vsf_err_t cbmc_dcd_ep_transaction_enable_out(cbmc_dcd_obj_t *obj, uint_fast8_t ep)
{
    (void)obj; (void)ep;
    return VSF_ERR_NONE;
}
vsf_err_t cbmc_dcd_ep_transfer_recv(cbmc_dcd_obj_t *obj, uint_fast8_t ep, uint8_t *buf, uint_fast32_t size)
{
    (void)obj; (void)ep; (void)buf; (void)size;
    return VSF_ERR_NONE;
}
vsf_err_t cbmc_dcd_ep_transfer_send(cbmc_dcd_obj_t *obj, uint_fast8_t ep, uint8_t *buf, uint_fast32_t size, bool zlp)
{
    (void)obj; (void)ep; (void)buf;
    __cbmc_dcd.armed = true;
    __cbmc_dcd.last_size = (uint32_t)size;
    __cbmc_dcd.last_zlp = zlp;
    return VSF_ERR_NONE;
}

int main(void)
{
    bool tx_mode = nondet_bool();
    bool zlp_init = nondet_bool();

    vk_usbd_dev_t dev = {
        .speed = USB_DC_SPEED_HIGH,
    };

    memset(&__cbmc_dcd, 0, sizeof(__cbmc_dcd));
    memset(&__cbmc_stream, 0, sizeof(__cbmc_stream));
    __cbmc_dcd.tx_mode = tx_mode;
    vk_usbd_init(&dev);

    __cbmc_stream.lens[0] = tx_mode ? 1u : CBMC_EP_MPS;
    __cbmc_stream.lens[1] = CBMC_EP_MPS;
    __cbmc_stream.head = 0u;
    __cbmc_stream.count = 2u;

    vsf_stream_t stream = { 0 };
    vk_usbd_ep_stream_t stream_ep = {
        .dev = &dev,
        .stream = &stream,
    };
    stream_ep.use_as__vk_usbd_trans_t.ep = CBMC_EP_IN;
    stream_ep.use_as__vk_usbd_trans_t.zlp = zlp_init;

    /* Chunk 1 via __vk_usbd_stream_rx_evthandler -> vk_usbd_ep_send */
    vk_usbd_ep_send_stream(&stream_ep, 0u);
    __CPROVER_assert(__cbmc_dcd.armed, "chunk1 armed");
    __CPROVER_assert(stream_ep.use_as__vk_usbd_trans_t.on_finish == __vk_usbd_stream_rx_on_trans_finish,
                     "stream TX installs __vk_usbd_stream_rx_on_trans_finish");
    __CPROVER_assert(!stream_ep.use_as__vk_usbd_trans_t.zlp,
                     "chunk1 transfer clears trans->zlp before on_finish");

    if (!tx_mode) {
        __CPROVER_assert(__cbmc_dcd.last_zlp == zlp_init,
                         "transfer-mode chunk1 zlp must match zlp_save");
        /* Simulate transfer completion invoking trans->on_finish */
        vsf_slist_remove(vk_usbd_trans_t, node, &dev.trans_list, &stream_ep.use_as__vk_usbd_trans_t);
        __cbmc_dcd.armed = false;
        __vk_usbd_stream_rx_on_trans_finish(&stream_ep);

        __CPROVER_assert(__cbmc_dcd.armed && __cbmc_dcd.last_size == CBMC_EP_MPS,
                         "transfer-mode chunk2 chained");
        __CPROVER_assert(__cbmc_dcd.last_zlp == zlp_init,
                         "transfer-mode chained chunk2 zlp must match zlp_save");
    } else {
        /* Short chunk 1 cleared trans->zlp in __vk_usbd_ep_send_imp; completion chains chunk 2 */
        vsf_slist_remove(vk_usbd_trans_t, node, &dev.trans_list, &stream_ep.use_as__vk_usbd_trans_t);
        __cbmc_dcd.armed = false;
        __vk_usbd_stream_rx_on_trans_finish(&stream_ep);

        __CPROVER_assert(__cbmc_dcd.armed && __cbmc_dcd.last_size == CBMC_EP_MPS,
                         "tx-mode chunk2 chained");
        __CPROVER_assert(stream_ep.use_as__vk_usbd_trans_t.use_as__vsf_mem_t.size == 0u,
                         "tx-mode chunk2 single MPS packet sent");
        __CPROVER_assert(stream_ep.use_as__vk_usbd_trans_t.zlp == zlp_init,
                         "tx-mode chained exact-MPS chunk2 preserves trans->zlp for USB_ON_IN ZLP");
    }
    return 0;
}
