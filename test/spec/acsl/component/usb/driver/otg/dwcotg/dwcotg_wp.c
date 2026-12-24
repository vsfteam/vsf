/* @acsl-json {"unit": "component_dwcotg", "description": "DWCOTG ULPI/UTMI PWRDWN mask, daintmsk reset, FIFO underflow, odd-tail PIO, and armed IRQ guard Plan-2 WP/RTE + revert-source mutants", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/component/usb/cfg"], "wp_args": ["-instantiate", "-instantiate-fct", "vk_dwcotg_dcd_reset", "-acsl-import", "test/spec/acsl/component/usb/driver/otg/dwcotg/dwcotg_calls.acsl,test/spec/acsl/component/usb/driver/otg/dwcotg/dwcotg_contracts.acsl,test/spec/acsl/component/usb/driver/otg/dwcotg/dwcotg_loops.acsl", "-acsl-import-keep-unused-symbols", "-wp-no-volatile", "-wp-rte", "-rte-no-pointer-call", "-wp-par", "8", "-wp-model", "Typed+cast"], "functions": ["get_unaligned_cpu32", "put_unaligned_cpu32", "acsl_dwcotg_get_info", "acsl_dwcotg_evthandler", "vk_dwcotg_phy_init", "vk_dwcotg_dcd_reset", "__vk_dwcotg_dcd_get_ep_ctrl", "vk_dwcotg_dcd_ep_get_size", "__vk_dwcotg_dcd_get_trans", "vk_dwcotg_dcd_ep_add", "__vk_dwcotg_dcd_ep_write", "__vk_dwcotg_dcd_ep_read", "__vk_dwcotg_dcd_notify", "vk_dwcotg_dcd_irq"], "provers": "qed,alt-ergo,z3", "timeout": 3, "mutants": [{"name": "dwcotg_revert_pwrdwn_mask", "file": "source/component/usb/driver/otg/dwcotg/vsf_dwcotg_common.c", "old": "        global_regs->gccfg &= ~USB_OTG_GCCFG_PWRDWN;\n\n        // init ulpi", "new": "        global_regs->gccfg &= USB_OTG_GCCFG_PWRDWN;\n\n        // init ulpi"}, {"name": "dwcotg_revert_reset_daintmsk", "file": "source/component/usb/driver/otg/dwcotg/vsf_dwcotg_dcd.c", "old": "    dev_global_regs->daintmsk = 0;\n    dev_global_regs->dcfg &= ~USB_OTG_DCFG_DAD;", "new": "    dev_global_regs->dcfg &= ~USB_OTG_DCFG_DAD;"}, {"name": "dwcotg_revert_ep_add_underflow", "file": "source/component/usb/driver/otg/dwcotg/vsf_dwcotg_dcd.c", "old": "        size >>= 2;\n        if (dwcotg_dcd->buffer_word_pos < size) {\n            return VSF_ERR_NOT_ENOUGH_RESOURCES;\n        }\n        dwcotg_dcd->buffer_word_pos -= size;", "new": "        size >>= 2;\n        dwcotg_dcd->buffer_word_pos -= size;"}, {"name": "dwcotg_revert_ep_write_tail", "file": "source/component/usb/driver/otg/dwcotg/vsf_dwcotg_dcd.c", "old": "        uint_fast16_t words = size >> 2;\n        uint_fast16_t tail = size & 3;\n        for (uint_fast16_t i = 0; i < words; i++, buffer += 4) {\n#ifndef UNALIGNED\n            data = get_unaligned_cpu32(buffer);\n#else\n            data = *(uint32_t UNALIGNED *)buffer;\n#endif\n            *dwcotg_dcd->reg.dfifo[ep_idx] = data;\n        }\n        if (tail > 0) {\n            data = 0;\n            memcpy(&data, buffer, tail);\n            *dwcotg_dcd->reg.dfifo[ep_idx] = data;\n            buffer += tail;\n        }", "new": "        for (uint_fast16_t i = 0; i < size; i += 4, buffer += 4) {\n#ifndef UNALIGNED\n            data = get_unaligned_cpu32(buffer);\n#else\n            data = *(uint32_t UNALIGNED *)buffer;\n#endif\n            *dwcotg_dcd->reg.dfifo[ep_idx] = data;\n        }"}, {"name": "dwcotg_revert_irq_armed_guard", "file": "source/component/usb/driver/otg/dwcotg/vsf_dwcotg_dcd.c", "old": "                        trans = &dwcotg_dcd->trans[VSF_DWCOTG_DCD_CFG_EP_NUM + ep_idx];\n                        if (trans->armed) {\n                            if (trans->remain) {\n                                __vk_dwcotg_dcd_ep_in_transfer(dwcotg_dcd, ep_idx);\n                            } else if (trans->zlp) {\n                                // OTG Programmer's Guild, 8.4:\n                                // To transmit a few maximum-packet-size packets and a zero-length\n                                //  data packet at the end of the transfer, the application must split\n                                //  the transfer in two parts. The first sends maximum-packet-sizedata\n                                //  packets and the second sends the zero-length data packet alone.\n                                trans->zlp = false;\n                                __vk_dwcotg_dcd_ep_in_transfer(dwcotg_dcd, ep_idx);\n                            } else {\n                                trans->armed = 0;\n                                __vk_dwcotg_dcd_notify(dwcotg_dcd, USB_ON_IN, ep_idx);\n                            }\n                        }", "new": "                        trans = &dwcotg_dcd->trans[VSF_DWCOTG_DCD_CFG_EP_NUM + ep_idx];\n                        if (trans->remain) {\n                            __vk_dwcotg_dcd_ep_in_transfer(dwcotg_dcd, ep_idx);\n                        } else if (trans->zlp) {\n                            trans->zlp = false;\n                            __vk_dwcotg_dcd_ep_in_transfer(dwcotg_dcd, ep_idx);\n                        } else {\n                            __vk_dwcotg_dcd_notify(dwcotg_dcd, USB_ON_IN, ep_idx);\n                        }"}]} */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define VSF_USE_USB_DEVICE          ENABLED
#define VSF_USBD_USE_DCD_DWCOTG     ENABLED
#define VSF_DWCOTG_DCD_CFG_EP_NUM   2

#include "vsf_acsl_usb_cfg.h"
#define __VSF_DWCOTG_DCD_CLASS_IMPLEMENT
#include "component/usb/driver/otg/dwcotg/vsf_dwcotg_dcd.h"

static vsf_protect_t __acsl_dwcotg_prot_enter(void) { return 0; }
static void __acsl_dwcotg_prot_leave(vsf_protect_t orig) { (void)orig; }
const vsf_protect_region_t vsf_protect_region_int = {
    .enter = __acsl_dwcotg_prot_enter,
    .leave = __acsl_dwcotg_prot_leave,
};

uint_fast32_t get_unaligned_cpu32(const void *p)
{
    const uint8_t *b = (const uint8_t *)p;
    return (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}

void put_unaligned_cpu32(uint_fast32_t val, void *p)
{
    uint8_t *b = (uint8_t *)p;
    b[0] = (uint8_t)(val & 0xFFu);
    b[1] = (uint8_t)((val >> 8) & 0xFFu);
    b[2] = (uint8_t)((val >> 16) & 0xFFu);
    b[3] = (uint8_t)((val >> 24) & 0xFFu);
}

static uint16_t acsl_dwcotg_buf_words = 128u;
static uint32_t acsl_dwcotg_in_cnt = 0u;
static uint32_t acsl_dwcotg_out_cnt = 0u;

static void acsl_dwcotg_get_info(usb_dc_ip_info_t *info)
{
    vk_dwcotg_dc_ip_info_t *dw = (vk_dwcotg_dc_ip_info_t *)info;
    dw->ep_num = 2u * VSF_DWCOTG_DCD_CFG_EP_NUM;
    dw->buffer_word_size = acsl_dwcotg_buf_words;
    dw->speed = USB_DC_SPEED_HIGH;
    dw->ulpi_en = 1u;
    dw->utmi_en = 1u;
}

static void acsl_dwcotg_evthandler(void *param, usb_evt_t evt, uint_fast8_t value)
{
    (void)param;
    (void)value;
    if (evt == USB_ON_IN) {
        acsl_dwcotg_in_cnt++;
    } else if (evt == USB_ON_OUT) {
        acsl_dwcotg_out_cnt++;
    }
}

static void __acsl_memcpy_to_u32(uint32_t *dst, const uint8_t *src, size_t n)
{
    (void)dst;
    (void)src;
    (void)n;
}

static void __acsl_memcpy_from_u32(uint8_t *dst, const uint32_t *src, size_t n)
{
    (void)dst;
    (void)src;
    (void)n;
}

#include "component/usb/driver/otg/dwcotg/vsf_dwcotg_common.c"
#define memcpy(d, s, n)                                                       \
    (sizeof(*(d)) == sizeof(uint32_t)                                         \
        ? (__acsl_memcpy_to_u32((uint32_t *)(d), (const uint8_t *)(s), (n)), (void *)(d)) \
        : (sizeof(*(s)) == sizeof(uint32_t)                                   \
            ? (__acsl_memcpy_from_u32((uint8_t *)(d), (const uint32_t *)(s), (n)), (void *)(d)) \
            : memcpy((d), (s), (n))))
#include "component/usb/driver/otg/dwcotg/vsf_dwcotg_dcd.c"
#undef memcpy

/* Hardware CSRST/TXFFLSH/RXFFLSH loops are modularized via __vk_dwcotg_reset & flush contracts */
