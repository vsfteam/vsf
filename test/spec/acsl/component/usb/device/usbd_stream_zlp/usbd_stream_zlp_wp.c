/* @acsl-json {"unit": "usbd_stream_zlp", "description": "USBD simple_stream chained TX zlp_save restoration WP/RTE + mutant", "mode": "wp", "cpp_args": ["-Itest/spec/cbmc/cfg/usb", "-DVSF_ACSL_USBD=1", "-DVSF_ACSL_USBD_STREAM=1"], "wp_args": ["-acsl-import", "test/spec/acsl/component/usb/device/usbd_stream_zlp/usbd_stream_zlp_contracts.acsl", "-wp-rte", "-wp-par", "8", "-wp-model", "Typed+cast"], "functions": ["__vk_usbd_stream_rx_on_trans_finish"], "provers": "qed,alt-ergo", "timeout": 10, "mutants": [{"name": "omit_zlp_save_restore", "file": "source/component/usb/device/vsf_usbd.c", "old": "            stream_ep->cur_size = stream_ep->size;\n            stream_ep->use_as__vk_usbd_trans_t.zlp = stream_ep->zlp_save;\n            vk_usbd_ep_send(stream_ep->dev, &stream_ep->use_as__vk_usbd_trans_t);", "new": "            stream_ep->cur_size = stream_ep->size;\n            vk_usbd_ep_send(stream_ep->dev, &stream_ep->use_as__vk_usbd_trans_t);"}]} */
#define __OOC_DEBUG__ 1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___
#define VSF_CBMC_USE_USBD 1

#include "component/usb/device/vsf_usbd.c"

bool __wp_last_zlp;
bool __wp_send_called;

void __wp_stream_cb_on_finish(void *param)
{
    (void)param;
}
