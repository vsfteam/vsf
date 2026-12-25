/*****************************************************************************
 *   Copyright(C)2009-2022 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
 *  You may obtain a copy of the License at                                  *
 *                                                                           *
 *     http://www.apache.org/licenses/LICENSE-2.0                            *
 *                                                                           *
 *  Unless required by applicable law or agreed to in writing, software      *
 *  distributed under the License is distributed on an "AS IS" BASIS,        *
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. *
 *  See the License for the specific language governing permissions and      *
 *  limitations under the License.                                           *
 *                                                                           *
 ****************************************************************************/

/*============================ INCLUDES ======================================*/
#include "./usbd_hs.h"

#if VSF_USE_USB_DEVICE == ENABLED

#if VSF_HAL_USBD_TRACE_EN == ENABLED
#include "./service/trace/vsf_trace.h"
#endif

/*============================ MACROS ========================================*/

// CEPCTL
#define USB_CEPCTL_NAKCLR                   ((uint32_t)0x00000000)
#define USB_CEPCTL_STALL                    ((uint32_t)0x00000002)
#define USB_CEPCTL_ZEROLEN                  ((uint32_t)0x00000004)
#define USB_CEPCTL_FLUSH                    ((uint32_t)0x00000008)

// EPxCFG
#define USB_EP_CFG_VALID                    ((uint32_t)0x00000001)
#define USB_EP_CFG_TYPE_BULK                ((uint32_t)0x00000002)
#define USB_EP_CFG_TYPE_INT                 ((uint32_t)0x00000004)
#define USB_EP_CFG_TYPE_ISO                 ((uint32_t)0x00000006)
#define USB_EP_CFG_TYPE_MASK                ((uint32_t)0x00000006)
#define USB_EP_CFG_DIR_OUT                  ((uint32_t)0x00000000)
#define USB_EP_CFG_DIR_IN                   ((uint32_t)0x00000008)

// EPxRSPCTL
#define USB_EP_RSPCTL_FLUSH                 ((uint32_t)0x00000001)
#define USB_EP_RSPCTL_MODE_AUTO             ((uint32_t)0x00000000)
#define USB_EP_RSPCTL_MODE_MANUAL           ((uint32_t)0x00000002)
#define USB_EP_RSPCTL_MODE_FLY              ((uint32_t)0x00000004)
#define USB_EP_RSPCTL_MODE_MASK             ((uint32_t)0x00000006)
#define USB_EP_RSPCTL_TOGGLE                ((uint32_t)0x00000008)
#define USB_EP_RSPCTL_HALT                  ((uint32_t)0x00000010)
#define USB_EP_RSPCTL_ZEROLEN               ((uint32_t)0x00000020)
#define USB_EP_RSPCTL_SHORTTXEN             ((uint32_t)0x00000040)
#define USB_EP_RSPCTL_DISBUF                ((uint32_t)0x00000080)

#define M480_USBD_EP_REG(__IDX, __REG)                                          \
    *((__IO uint32_t *)((uint32_t)&reg->__REG + (uint32_t)((uint8_t)(__IDX) * 0x28)))
#define M480_USBD_EP_REG8(__IDX, __REG)                                         \
    *((__IO uint8_t *)((uint32_t)&reg->__REG + (uint32_t)((uint8_t)(__IDX) * 0x28)))

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/

static const uint8_t m480_usbd_hs_ep_type[4] = {
    [USB_EP_TYPE_CONTROL]   = 0 << 1,
    [USB_EP_TYPE_BULK]      = 1 << 1,
    [USB_EP_TYPE_INTERRUPT] = 2 << 1,
    [USB_EP_TYPE_ISO]       = 3 << 1,
};

/*============================ PROTOTYPES ====================================*/
/*============================ IMPLEMENTATION ================================*/

static HSUSBD_T * m480_usbd_hs_get_reg(m480_usbd_hs_t *usbd_hs)
{
    return usbd_hs->param->reg;
}

static int_fast8_t m480_usbd_hs_get_idx(m480_usbd_hs_t *usbd_hs, uint_fast8_t ep)
{
    uint8_t ep_num = usbd_hs->param->ep_num - 2;
    HSUSBD_T *reg;

    if (!(ep & 0x0F)) {
        return ep >> 7;
    }

    reg = m480_usbd_hs_get_reg(usbd_hs);
    for (uint_fast8_t idx = 0; idx < ep_num; idx++) {
        uint32_t cfg = reg->EP[idx].EPCFG;
        if (cfg & USB_EP_CFG_VALID) {
            cfg = ((cfg & 0xF0u) >> 4) | ((cfg & 0x08u) << 4);
            if (ep == cfg) {
                return (int_fast8_t)(idx + 2);
            }
        }
    }
    return -1;
}

static int_fast8_t m480_usbd_hs_get_free_idx(m480_usbd_hs_t *usbd_hs, uint_fast8_t ep)
{
    uint8_t ep_num = usbd_hs->param->ep_num - 2;
    HSUSBD_T *reg;

    if (!(ep & 0x0F)) {
        return ep >> 7;
    }

    reg = m480_usbd_hs_get_reg(usbd_hs);
    for (int_fast8_t cfg, idx = 0; idx < ep_num; idx++) {
        cfg = M480_USBD_EP_REG(idx, EP[0].EPCFG);
        if (!(cfg & USB_EP_CFG_VALID)) {
            return idx + 2;
        }
    }
    return -1;
}

#if __IS_COMPILER_IAR__
//! statement is unreachable
#   pragma diag_suppress=pe111
#endif

static void m480_usbd_hs_reset_eps(m480_usbd_hs_t *usbd_hs)
{
    uint8_t ep_num = usbd_hs->param->ep_num - 2;
    HSUSBD_T *reg = m480_usbd_hs_get_reg(usbd_hs);

    if (ep_num > M480_USBD_HS_EP_MAX) {
        ep_num = M480_USBD_HS_EP_MAX;
    }

    usbd_hs->ep_buf_ptr = 0x1000;
#ifdef M480_USBD_HS_WROKAROUND_ISO
    usbd_hs->ep_tx_mask = 0;
#endif
    for (uint_fast8_t i = 0; i < ep_num; i++) {
        reg->EP[i].EPCFG = 0;
        reg->EP[i].EPINTEN = 0;
        reg->EP[i].EPINTSTS = 0x1FFFul;
        reg->EP[i].EPMPS = 0;
    }
    reg->FADDR = 0;
    reg->CEPCTL = USB_CEPCTL_FLUSH;
    reg->DMACNT = 0;
    reg->DMACTL = HSUSBD_DMACTL_DMARST_Msk;
    reg->DMACTL = 0;
}

vsf_err_t m480_usbd_hs_init(m480_usbd_hs_t *usbd_hs, usb_dc_cfg_t *cfg)
{
    HSUSBD_T *reg = m480_usbd_hs_get_reg(usbd_hs);

    usbd_hs->callback.evthandler = cfg->evthandler;
    usbd_hs->callback.param = cfg->param;

    m480_enable_usbphy(usbd_hs->param->phy, M480_USBPHY_DEV);

    CLK->AHBCLK |= CLK_AHBCLK_HSUSBDCKEN_Msk;

    reg->PHYCTL = (reg->PHYCTL & ~HSUSBD_PHYCTL_DPPUEN_Msk) | HSUSBD_PHYCTL_PHYEN_Msk;
    // vsf-qa: allow-non-fifo-hw-wait (HSUSBD PHY clock ready wait during controller init)
    for (uint32_t timeout = 500000u; timeout > 0u; timeout--) {
        reg->EP[0ul].EPMPS = 0x20ul;
        if (reg->EP[0ul].EPMPS == 0x20ul) {
            break;
        }
    }
    if (reg->EP[0ul].EPMPS != 0x20ul) {
        return VSF_ERR_FAIL;
    }

    m480_usbd_hs_reset_eps(usbd_hs);

    switch (cfg->speed) {
    case USB_DC_SPEED_FULL:
        reg->OPER = 0;
        break;
    case USB_DC_SPEED_HIGH:
        reg->OPER = HSUSBD_OPER_HISPDEN_Msk;
        break;
    default:
        VSF_HAL_ASSERT(false);
        return VSF_ERR_NOT_SUPPORT;
    }

    // 8 nop for reg sync
    __asm("nop");
    __asm("nop");
    __asm("nop");
    __asm("nop");
    __asm("nop");
    __asm("nop");
    __asm("nop");
    __asm("nop");

    // Disable & clear pending USB interrupts
    reg->GINTEN = 0;
    reg->BUSINTSTS = 0x1FFul;
    reg->CEPINTSTS = 0x1FFEul;
    // Enable BUS & CEP interrupts
    reg->BUSINTEN = HSUSBD_BUSINTEN_RSTIEN_Msk;
    reg->CEPINTEN = HSUSBD_CEPINTEN_SETUPPKIEN_Msk | HSUSBD_CEPINTEN_RXPKIEN_Msk |
            HSUSBD_CEPINTEN_TXPKIEN_Msk | HSUSBD_CEPINTEN_STSDONEIEN_Msk;
    // Enable USB interrupt
    reg->GINTEN = HSUSBD_GINTEN_USBIEN_Msk | HSUSBD_GINTEN_CEPIEN_Msk;

    if (cfg->priority >= 0) {
        IRQn_Type irq = usbd_hs->param->irq;
        NVIC_SetPriority(irq, (uint32_t)cfg->priority);
        NVIC_EnableIRQ(irq);
    }
    return VSF_ERR_NONE;
}

#if __IS_COMPILER_IAR__
//! statement is unreachable
#   pragma diag_warning=pe111
#endif

void m480_usbd_hs_fini(m480_usbd_hs_t *usbd_hs)
{
    HSUSBD_T *reg = m480_usbd_hs_get_reg(usbd_hs);
    reg->PHYCTL &= ~(HSUSBD_PHYCTL_PHYEN_Msk | HSUSBD_PHYCTL_DPPUEN_Msk);
    reg->GINTEN = 0;
    NVIC_DisableIRQ(usbd_hs->param->irq);
    CLK->AHBCLK &= ~CLK_AHBCLK_HSUSBDCKEN_Msk;
    m480_disable_usbphy(usbd_hs->param->phy);
}

void m480_usbd_hs_reset(m480_usbd_hs_t *usbd_hs, usb_dc_cfg_t *cfg)
{
    HSUSBD_T *reg = m480_usbd_hs_get_reg(usbd_hs);

    if (cfg != NULL) {
        usbd_hs->callback.evthandler = cfg->evthandler;
        usbd_hs->callback.param = cfg->param;
    }

    reg->GINTEN = 0;
    m480_usbd_hs_reset_eps(usbd_hs);

    reg->BUSINTSTS = 0x1FFul;
    reg->CEPINTSTS = 0x1FFEul;
    reg->BUSINTEN = HSUSBD_BUSINTEN_RSTIEN_Msk;
    reg->CEPINTEN = HSUSBD_CEPINTEN_SETUPPKIEN_Msk | HSUSBD_CEPINTEN_RXPKIEN_Msk |
            HSUSBD_CEPINTEN_TXPKIEN_Msk | HSUSBD_CEPINTEN_STSDONEIEN_Msk;
    reg->GINTEN = HSUSBD_GINTEN_USBIEN_Msk | HSUSBD_GINTEN_CEPIEN_Msk;
}

void m480_usbd_hs_connect(m480_usbd_hs_t *usbd_hs)
{
    HSUSBD_T *reg = m480_usbd_hs_get_reg(usbd_hs);
    reg->PHYCTL |= HSUSBD_PHYCTL_DPPUEN_Msk;
}

void m480_usbd_hs_disconnect(m480_usbd_hs_t *usbd_hs)
{
    HSUSBD_T *reg = m480_usbd_hs_get_reg(usbd_hs);
    reg->PHYCTL &= ~HSUSBD_PHYCTL_DPPUEN_Msk;
}

void m480_usbd_hs_wakeup(m480_usbd_hs_t *usbd_hs, bool set)
{
    HSUSBD_T *reg = m480_usbd_hs_get_reg(usbd_hs);
    if (set) {
        reg->OPER |= HSUSBD_OPER_RESUMEEN_Msk;
    } else {
        reg->OPER &= ~HSUSBD_OPER_RESUMEEN_Msk;
    }
}

void m480_usbd_hs_set_address(m480_usbd_hs_t *usbd_hs, uint_fast8_t addr)
{
    HSUSBD_T *reg = m480_usbd_hs_get_reg(usbd_hs);
    reg->FADDR = addr;
}

uint_fast8_t m480_usbd_hs_get_address(m480_usbd_hs_t *usbd_hs)
{
    HSUSBD_T *reg = m480_usbd_hs_get_reg(usbd_hs);
    return reg->FADDR;
}

uint_fast16_t m480_usbd_hs_get_frame_number(m480_usbd_hs_t *usbd_hs)
{
    HSUSBD_T *reg = m480_usbd_hs_get_reg(usbd_hs);
    return reg->FRAMECNT >> 3;
}

uint_fast8_t m480_usbd_hs_get_mframe_number(m480_usbd_hs_t *usbd_hs)
{
    HSUSBD_T *reg = m480_usbd_hs_get_reg(usbd_hs);
    return reg->FRAMECNT & 7;
}

void m480_usbd_hs_get_setup(m480_usbd_hs_t *usbd_hs, uint8_t *buffer)
{
    HSUSBD_T *reg = m480_usbd_hs_get_reg(usbd_hs);
    uint_fast16_t temp = reg->SETUP1_0;
    buffer[0] = temp & 0xFF;
    buffer[1] = temp >> 8;
    temp = reg->SETUP3_2;
    buffer[2] = temp & 0xFF;
    buffer[3] = temp >> 8;
    temp = reg->SETUP5_4;
    buffer[4] = temp & 0xFF;
    buffer[5] = temp >> 8;
    temp = reg->SETUP7_6;
    buffer[6] = temp & 0xFF;
    buffer[7] = temp >> 8;
}

void m480_usbd_hs_status_stage(m480_usbd_hs_t *usbd_hs, bool is_in)
{
    HSUSBD_T *reg = m480_usbd_hs_get_reg(usbd_hs);
    VSF_UNUSED_PARAM(is_in);
    reg->CEPCTL = USB_CEPCTL_NAKCLR;
}

uint_fast8_t m480_usbd_hs_ep_get_feature(m480_usbd_hs_t *usbd_hs, uint_fast8_t ep, uint_fast8_t feature)
{
    VSF_UNUSED_PARAM(usbd_hs);
    VSF_UNUSED_PARAM(ep);
    VSF_UNUSED_PARAM(feature);
    return 0;
}

#if __IS_COMPILER_IAR__
//! statement is unreachable
#   pragma diag_suppress=pe111
#endif

vsf_err_t m480_usbd_hs_ep_add(m480_usbd_hs_t *usbd_hs, uint_fast8_t ep, usb_ep_type_t type, uint_fast16_t size)
{
    HSUSBD_T *reg;
    int_fast8_t idx;
    uint_fast16_t alloc_size = (size & 1) ? (size + 1) : size;

    if ((0 == size) || (usbd_hs->ep_buf_ptr < alloc_size)) {
        VSF_HAL_ASSERT(false);
        return VSF_ERR_NOT_ENOUGH_RESOURCES;
    }

    reg = m480_usbd_hs_get_reg(usbd_hs);
    idx = m480_usbd_hs_get_free_idx(usbd_hs, ep);
    if (idx < 0) {
        VSF_HAL_ASSERT(false);
        return VSF_ERR_NOT_ENOUGH_RESOURCES;
    }

    if (idx <= 1) {
        if (0 == idx) {
            usbd_hs->ep_buf_ptr -= alloc_size;
            reg->CEPBUFST = usbd_hs->ep_buf_ptr;
            reg->CEPBUFEND = usbd_hs->ep_buf_ptr + size - 1;
        }
    } else {
        idx -= 2;
        if (idx >= M480_USBD_HS_EP_MAX) {
            VSF_HAL_ASSERT(false);
            return VSF_ERR_NOT_ENOUGH_RESOURCES;
        }
        ep = ((ep & 0x80) >> 4) | ((ep & 0x0F) << 4);
        usbd_hs->ep_buf_ptr -= alloc_size;
        reg->EP[idx].EPBUFST    = usbd_hs->ep_buf_ptr;
        reg->EP[idx].EPBUFEND   = usbd_hs->ep_buf_ptr + size - 1;
        reg->EP[idx].EPMPS      = size;
        reg->EP[idx].EPRSPCTL   = USB_EP_RSPCTL_FLUSH | USB_EP_RSPCTL_MODE_MANUAL;
        reg->EP[idx].EPINTSTS   = 0x1FFFul;
        reg->EP[idx].EPCFG      = ep | m480_usbd_hs_ep_type[type] | USB_EP_CFG_VALID;
        if (ep & 0x08) {
            reg->EP[idx].EPINTEN = HSUSBD_EPINTEN_TXPKIEN_Msk;
        } else {
            reg->EP[idx].EPINTEN = 0;
        }
        reg->GINTEN |= HSUSBD_GINTEN_EPAIEN_Msk << idx;
    }
    return VSF_ERR_NONE;
}

uint_fast16_t m480_usbd_hs_ep_get_size(m480_usbd_hs_t *usbd_hs, uint_fast8_t ep)
{
    HSUSBD_T *reg = m480_usbd_hs_get_reg(usbd_hs);
    int_fast8_t idx = m480_usbd_hs_get_idx(usbd_hs, ep);

    if (idx < 0) {
        VSF_HAL_ASSERT(false);
        return 0;
    }

    if (idx <= 1) {
        // make compiler happy
        uint_fast16_t tmp = reg->CEPBUFEND;
        return tmp - reg->CEPBUFST + 1;
    } else {
        idx -= 2;
        return M480_USBD_EP_REG(idx, EP[0].EPMPS);
    }
}

vsf_err_t m480_usbd_hs_ep_set_stall(m480_usbd_hs_t *usbd_hs, uint_fast8_t ep)
{
    HSUSBD_T *reg = m480_usbd_hs_get_reg(usbd_hs);
    int_fast8_t idx = m480_usbd_hs_get_idx(usbd_hs, ep);

    if (idx < 0) {
        VSF_HAL_ASSERT(false);
        return VSF_ERR_FAIL;
    }

    if (idx <= 1) {
        reg->CEPCTL = USB_CEPCTL_STALL | USB_CEPCTL_FLUSH;
    } else {
        idx -= 2;
        reg->EP[idx].EPRSPCTL =
            (reg->EP[idx].EPRSPCTL & ~HSUSBD_EPRSPCTL_TOGGLE_Msk)
            | USB_EP_RSPCTL_HALT | USB_EP_RSPCTL_FLUSH;
    }
    return VSF_ERR_NONE;
}

bool m480_usbd_hs_ep_is_stalled(m480_usbd_hs_t *usbd_hs, uint_fast8_t ep)
{
    HSUSBD_T *reg = m480_usbd_hs_get_reg(usbd_hs);
    int_fast8_t idx = m480_usbd_hs_get_idx(usbd_hs, ep);

    if (idx < 0) {
        VSF_HAL_ASSERT(false);
        return true;
    }

    if (idx <= 1) {
        return (reg->CEPCTL & USB_CEPCTL_STALL) > 0;
    } else {
        idx -= 2;
        return (M480_USBD_EP_REG(idx, EP[0].EPRSPCTL) & USB_EP_RSPCTL_HALT) > 0;
    }
}

vsf_err_t m480_usbd_hs_ep_clear_stall(m480_usbd_hs_t *usbd_hs, uint_fast8_t ep)
{
    HSUSBD_T *reg = m480_usbd_hs_get_reg(usbd_hs);
    int_fast8_t idx = m480_usbd_hs_get_idx(usbd_hs, ep);

    if (idx < 0) {
        VSF_HAL_ASSERT(false);
        return VSF_ERR_FAIL;
    }

    if (idx <= 1) {
        reg->CEPCTL &= ~(HSUSBD_CEPCTL_STALLEN_Msk | HSUSBD_CEPCTL_NAKCLR_Msk);
    } else {
        idx -= 2;
        reg->EP[idx].EPRSPCTL =
            (reg->EP[idx].EPRSPCTL & ~USB_EP_RSPCTL_HALT)
            | USB_EP_RSPCTL_FLUSH | USB_EP_RSPCTL_TOGGLE;
    }
    return VSF_ERR_NONE;
}

uint_fast32_t m480_usbd_hs_ep_get_data_size(m480_usbd_hs_t *usbd_hs, uint_fast8_t ep)
{
    VSF_HAL_ASSERT(!(ep & 0x80));
    HSUSBD_T *reg = m480_usbd_hs_get_reg(usbd_hs);
    int_fast8_t idx = m480_usbd_hs_get_idx(usbd_hs, ep);

    if (idx < 0) {
        VSF_HAL_ASSERT(false);
        return 0;
    }

    if (idx <= 1) {
        return reg->CEPRXCNT;
    } else {
        idx -= 2;
        return M480_USBD_EP_REG(idx, EP[0].EPDATCNT) & 0xFFFF;
    }
}

vsf_err_t m480_usbd_hs_ep_transaction_read_buffer(m480_usbd_hs_t *usbd_hs, uint_fast8_t ep, uint8_t *buffer, uint_fast16_t size)
{
    VSF_HAL_ASSERT(!(ep & 0x80) && (size <= m480_usbd_hs_ep_get_data_size(usbd_hs, ep)));
    HSUSBD_T *reg = m480_usbd_hs_get_reg(usbd_hs);
    int_fast8_t idx = m480_usbd_hs_get_idx(usbd_hs, ep);

    if (idx < 0) {
        VSF_HAL_ASSERT(false);
        return VSF_ERR_FAIL;
    }

    if (idx <= 1) {
        for (uint_fast16_t i = 0; i < size; i++) {
            buffer[i] = reg->CEPDAT_BYTE;
        }
    } else {
        idx -= 2;
        // EPJ - EPL has BUG in DWORD read
        if ((idx < 8) && !((uintptr_t)buffer & 0x03u)) {
            while (size >= 4) {
                uint32_t val = reg->EP[idx].EPDAT;
                buffer[0] = (uint8_t)(val & 0xFFu);
                buffer[1] = (uint8_t)((val >> 8) & 0xFFu);
                buffer[2] = (uint8_t)((val >> 16) & 0xFFu);
                buffer[3] = (uint8_t)((val >> 24) & 0xFFu);
                size -= 4;
                buffer += 4;
            }
        }
        while (size > 0) {
            *buffer = reg->EP[idx].EPDAT_BYTE;
            size -= 1;
            buffer += 1;
        }
    }
    return VSF_ERR_NONE;
}

vsf_err_t m480_usbd_hs_ep_transaction_enable_out(m480_usbd_hs_t *usbd_hs, uint_fast8_t ep)
{
    VSF_HAL_ASSERT(!(ep & 0x80));
    HSUSBD_T *reg = m480_usbd_hs_get_reg(usbd_hs);
    int_fast8_t idx = m480_usbd_hs_get_idx(usbd_hs, ep);

    if (idx < 0) {
        VSF_HAL_ASSERT(false);
        return VSF_ERR_FAIL;
    }

    if (idx <= 1) {
    } else {
        idx -= 2;
        M480_USBD_EP_REG(idx, EP[0].EPINTEN) |= HSUSBD_EPINTEN_RXPKIEN_Msk;
    }
    return VSF_ERR_NONE;
}

vsf_err_t m480_usbd_hs_ep_transaction_set_data_size(m480_usbd_hs_t *usbd_hs, uint_fast8_t ep, uint_fast16_t size)
{
    VSF_HAL_ASSERT(ep & 0x80);
    HSUSBD_T *reg = m480_usbd_hs_get_reg(usbd_hs);
    int_fast8_t idx = m480_usbd_hs_get_idx(usbd_hs, ep);

    if (idx < 0) {
        VSF_HAL_ASSERT(false);
        return VSF_ERR_FAIL;
    }

    if (idx <= 1) {
        reg->CEPTXCNT = size;
    } else {
        idx -= 2;
#ifdef M480_USBD_HS_WROKAROUND_ISO
        uint32_t ep_int_en = reg->EP[idx].EPINTEN & HSUSBD_EPINTEN_TXPKIEN_Msk;
        reg->EP[idx].EPINTEN &= ~HSUSBD_EPINTEN_TXPKIEN_Msk;
            VSF_HAL_ASSERT(!(usbd_hs->ep_tx_mask & (1u << idx)));
            if (0 == size) {
                reg->EP[idx].EPRSPCTL = (reg->EP[idx].EPRSPCTL & 0xF7ul) | USB_EP_RSPCTL_ZEROLEN;
            } else {
                reg->EP[idx].EPTXCNT = size;
            }
            usbd_hs->tx_retry_cnt[idx] = 0;
            usbd_hs->tx_size[idx] = size;
            usbd_hs->ep_tx_mask |= (uint16_t)(1u << idx);
        reg->EP[idx].EPINTEN |= ep_int_en;
#else
        if (0 == size) {
            reg->EP[idx].EPRSPCTL = (reg->EP[idx].EPRSPCTL & 0xF7ul) | USB_EP_RSPCTL_ZEROLEN;
        } else {
            reg->EP[idx].EPTXCNT = size;
        }
#endif

#if VSF_HAL_USBD_TRACE_EN == ENABLED
        vsf_trace(0, "set ep%d DATSIZE to %d.\r\n", idx, size);
//        vsf_trace(0, "EPTXCNT=%d,EPDATCNT=%d\r\n",
//                              M480_USBD_EP_REG(idx, EP[0].EPTXCNT),
//                              M480_USBD_EP_REG(idx, EP[0].EPDATCNT) & 0xFFFF);
#endif
    }
    return VSF_ERR_NONE;
}

vsf_err_t m480_usbd_hs_ep_transaction_write_buffer(m480_usbd_hs_t *usbd_hs, uint_fast8_t ep, uint8_t *buffer, uint_fast16_t size)
{
    VSF_HAL_ASSERT(ep & 0x80);
    HSUSBD_T *reg = m480_usbd_hs_get_reg(usbd_hs);
    int_fast8_t idx = m480_usbd_hs_get_idx(usbd_hs, ep);

    if (idx < 0) {
        VSF_HAL_ASSERT(false);
        return VSF_ERR_FAIL;
    }

    if (idx <= 1) {
        // Keep CEPCTL[1:0] == 2'b01 so FLUSH does not prematurely clear NAKCLR
        reg->CEPCTL = USB_CEPCTL_FLUSH | HSUSBD_CEPCTL_NAKCLR_Msk;
        for (uint_fast16_t i = 0; i < size; i++) {
            reg->CEPDAT_BYTE = buffer[i];
        }
    } else {
        idx -= 2;

#if VSF_HAL_USBD_TRACE_EN == ENABLED
        vsf_trace(0, "write ep%d buffer %d bytes.\r\n", idx, size);
#endif

        // EPJ - EPL has BUG in DWORD write
        if ((idx < 8) && !((uintptr_t)buffer & 0x03u)) {
            while (size >= 4) {
                uint32_t val = (uint32_t)buffer[0]
                             | ((uint32_t)buffer[1] << 8)
                             | ((uint32_t)buffer[2] << 16)
                             | ((uint32_t)buffer[3] << 24);
                reg->EP[idx].EPDAT = val;
                size -= 4;
                buffer += 4;
            }
        }
        while (size > 0) {
            reg->EP[idx].EPDAT_BYTE = *buffer;
            size -= 1;
            buffer += 1;
        }

#if VSF_HAL_USBD_TRACE_EN == ENABLED
//        vsf_trace(0, "EPTXCNT=%d,EPDATCNT=%d\r\n",
//                              M480_USBD_EP_REG(idx, EP[0].EPTXCNT),
//                              M480_USBD_EP_REG(idx, EP[0].EPDATCNT) & 0xFFFF);
#endif
    }
    return VSF_ERR_NONE;
}

#if __IS_COMPILER_IAR__
//! statement is unreachable
#   pragma diag_warning=pe111
#endif

vsf_err_t m480_usbd_hs_ep_transfer_recv(m480_usbd_hs_t *usbd_hs, uint_fast8_t ep, uint8_t *buffer, uint_fast32_t size)
{
    VSF_HAL_ASSERT(!(ep & 0x80) && !(size & ~HSUSBD_DMACNT_DMACNT_Msk));
    HSUSBD_T *reg = m480_usbd_hs_get_reg(usbd_hs);

    reg->BUSINTEN |= HSUSBD_BUSINTEN_DMADONEIEN_Msk;
    reg->DMACTL = (reg->DMACTL & ~(HSUSBD_DMACTL_EPNUM_Msk | HSUSBD_DMACTL_DMARD_Msk | HSUSBD_DMACTL_SVINEP_Msk)) | (ep & 0x0F);
    reg->DMAADDR = (uint32_t)buffer;
    reg->DMACNT = size;
    reg->DMACTL |= HSUSBD_DMACTL_DMAEN_Msk;
    return VSF_ERR_NONE;
}

vsf_err_t m480_usbd_hs_ep_transfer_send(m480_usbd_hs_t *usbd_hs, uint_fast8_t ep, uint8_t *buffer, uint_fast32_t size, bool zlp)
{
    VSF_UNUSED_PARAM(zlp);
    VSF_HAL_ASSERT((ep & 0x80) && !(size & ~HSUSBD_DMACNT_DMACNT_Msk));
    HSUSBD_T *reg = m480_usbd_hs_get_reg(usbd_hs);

    reg->BUSINTEN |= HSUSBD_BUSINTEN_DMADONEIEN_Msk;
    reg->DMACTL = (reg->DMACTL & ~HSUSBD_DMACTL_EPNUM_Msk) | HSUSBD_DMACTL_DMARD_Msk | HSUSBD_DMACTL_SVINEP_Msk | (ep & 0x0F);
    reg->DMAADDR = (uint32_t)buffer;
    reg->DMACNT = size;
    reg->DMACTL |= HSUSBD_DMACTL_DMAEN_Msk;
    return VSF_ERR_NONE;
}

static void m480_usbd_hs_notify(m480_usbd_hs_t *usbd_hs, usb_evt_t evt, uint_fast8_t value)
{
    if (usbd_hs->callback.evthandler != NULL) {
        usbd_hs->callback.evthandler(usbd_hs->callback.param, evt, value);
    }
}

void m480_usbd_hs_irq(m480_usbd_hs_t *usbd_hs)
{
    HSUSBD_T *reg = m480_usbd_hs_get_reg(usbd_hs);
    uint_fast32_t gstatus, status;

    gstatus = reg->GINTSTS;
    gstatus &= reg->GINTEN;

    if (!gstatus) {
        return;
    }

    // USB interrupt
    if (gstatus & HSUSBD_GINTSTS_USBIF_Msk) {
        status = reg->BUSINTSTS;
        status &= reg->BUSINTEN;

        if (status & HSUSBD_BUSINTSTS_SOFIF_Msk) {
            status &= ~HSUSBD_BUSINTSTS_SOFIF_Msk;
            reg->BUSINTSTS = HSUSBD_BUSINTSTS_SOFIF_Msk;
            m480_usbd_hs_notify(usbd_hs, USB_ON_SOF, 0);
        }
        if (status & HSUSBD_BUSINTSTS_RSTIF_Msk) {
            status &= ~HSUSBD_BUSINTSTS_RSTIF_Msk;

            // reset dma
            reg->DMACNT = 0;
            reg->DMACTL = HSUSBD_DMACTL_DMARST_Msk;
            reg->DMACTL = 0;

            reg->BUSINTSTS = HSUSBD_BUSINTSTS_RSTIF_Msk;
            reg->CEPINTSTS = 0x1FFEul;
            m480_usbd_hs_notify(usbd_hs, USB_ON_RESET, 0);
        }
        if (status & HSUSBD_BUSINTSTS_RESUMEIF_Msk) {
            status &= ~HSUSBD_BUSINTSTS_RESUMEIF_Msk;
            reg->BUSINTEN = (reg->BUSINTEN & ~HSUSBD_BUSINTEN_RESUMEIEN_Msk) | HSUSBD_BUSINTEN_SUSPENDIEN_Msk;
            reg->BUSINTSTS = HSUSBD_BUSINTSTS_RESUMEIF_Msk;
            m480_usbd_hs_notify(usbd_hs, USB_ON_RESUME, 0);
        }
        if (status & HSUSBD_BUSINTSTS_SUSPENDIF_Msk) {
            status &= ~HSUSBD_BUSINTSTS_SUSPENDIF_Msk;
            reg->BUSINTEN = (reg->BUSINTEN & ~HSUSBD_BUSINTEN_SUSPENDIEN_Msk) | HSUSBD_BUSINTEN_RESUMEIEN_Msk;
            reg->BUSINTSTS = HSUSBD_BUSINTSTS_SUSPENDIF_Msk;
            m480_usbd_hs_notify(usbd_hs, USB_ON_SUSPEND, 0);
        }
        if (status & HSUSBD_BUSINTSTS_DMADONEIF_Msk) {
            uint_fast8_t ep = (reg->DMACTL & HSUSBD_DMACTL_EPNUM_Msk) >> HSUSBD_DMACTL_EPNUM_Pos;
            bool is_in = (reg->DMACTL & HSUSBD_DMACTL_SVINEP_Msk) != 0;
            status &= ~HSUSBD_BUSINTSTS_DMADONEIF_Msk;
            reg->BUSINTSTS = HSUSBD_BUSINTSTS_DMADONEIF_Msk;
            if (is_in) {
                m480_usbd_hs_notify(usbd_hs, USB_ON_IN, ep);
            } else {
                m480_usbd_hs_notify(usbd_hs, USB_ON_OUT, ep);
            }
        }
        if (status) {
            reg->BUSINTSTS = status;
        }
    }

    // CEP interrupt
    if (gstatus & HSUSBD_GINTSTS_CEPIF_Msk) {
        status = reg->CEPINTSTS;
        status &= reg->CEPINTEN;

        // IMPORTANT:
        //         the OUT ep0 of M480 has no flow control, so the order of
        //         checking the interrupt flag MUST be as follows:
        //         IN0 -->> STATUS -->> SETUP -->> OUT0
        // consider this:
        //         SETUP -->> IN0 -->> STATUS -->> SETUP -->> OUT0 -->> STATUS
        //                    ------------------------------------
        //        in some condition, the under line interrupt MAYBE in one routine
        if (status & HSUSBD_CEPINTSTS_TXPKIF_Msk) {
            reg->CEPINTSTS = HSUSBD_CEPINTSTS_TXPKIF_Msk;
            m480_usbd_hs_notify(usbd_hs, USB_ON_IN, 0);
        }

        if (status & HSUSBD_CEPINTSTS_STSDONEIF_Msk) {
            reg->CEPINTSTS = HSUSBD_CEPINTSTS_STSDONEIF_Msk;

            m480_usbd_hs_notify(usbd_hs, USB_ON_STATUS, 0);
        }

        if (status & HSUSBD_CEPINTSTS_SETUPPKIF_Msk) {
            reg->CEPINTSTS = HSUSBD_CEPINTSTS_SETUPPKIF_Msk;
            m480_usbd_hs_notify(usbd_hs, USB_ON_SETUP, 0);
        }

        if (status & HSUSBD_CEPINTSTS_RXPKIF_Msk) {
            reg->CEPINTSTS = HSUSBD_CEPINTSTS_RXPKIF_Msk;
            m480_usbd_hs_notify(usbd_hs, USB_ON_OUT, 0);
        }
    }

    // EP interrupt
    if (gstatus & (~3ul)) {
        uint8_t ep_num = usbd_hs->param->ep_num - 2;
        if (ep_num > M480_USBD_HS_EP_MAX) {
            ep_num = M480_USBD_HS_EP_MAX;
        }

        for (uint_fast8_t ep, idx = 0; idx < ep_num; idx++) {
            ep = reg->EP[idx].EPCFG;
            if (!(ep & USB_EP_CFG_VALID)) {
                continue;
            }
            ep = (ep >> 4) & 0x0F;

            if (gstatus & (1ul << (idx + 2))) {
                status = reg->EP[idx].EPINTSTS;
                status &= reg->EP[idx].EPINTEN;

                if (status & HSUSBD_EPINTSTS_TXPKIF_Msk) {
                    reg->EP[idx].EPINTSTS = HSUSBD_EPINTSTS_TXPKIF_Msk;

#if VSF_HAL_USBD_TRACE_EN == ENABLED
                    vsf_trace(0, "%ctxpkif%d: EPTXCNT=%d,EPDATCNT=%d\r\n",
                              (usbd_hs->ep_tx_mask & (1u << idx)) ? ' ' : '*',
                              idx,
                              reg->EP[idx].EPTXCNT,
                              reg->EP[idx].EPDATCNT & 0xFFFF);
#endif

#ifdef M480_USBD_HS_WROKAROUND_ISO
                    // ISO EP of M480 will issue interrupt even if ZLP is sent.
                    // and there is possibility that the EP handed even if TXCNT is written
                    // so if ep_tx_mask is enabled, and received 10 TXIF interrupt with no data sent
                    // re-write the EPTXCNT register
                    if (usbd_hs->ep_tx_mask & (1u << idx)) {
                        if (0 == (reg->EP[idx].EPDATCNT & 0xFFFFul)) {
                            usbd_hs->ep_tx_mask &= ~(uint16_t)(1u << idx);
                            m480_usbd_hs_notify(usbd_hs, USB_ON_IN, ep);
                        } else {
                            if (++usbd_hs->tx_retry_cnt[idx] > 2) {
                                usbd_hs->tx_retry_cnt[idx] = 0;
                                reg->EP[idx].EPTXCNT = usbd_hs->tx_size[idx];
                            }
                        }
                    }
#else
                    m480_usbd_hs_notify(usbd_hs, USB_ON_IN, ep);
#endif
                }
                if (status & HSUSBD_EPINTSTS_RXPKIF_Msk) {
                    reg->EP[idx].EPINTEN &= ~HSUSBD_EPINTEN_RXPKIEN_Msk;
                    reg->EP[idx].EPINTSTS = HSUSBD_EPINTSTS_RXPKIF_Msk;
                    m480_usbd_hs_notify(usbd_hs, USB_ON_OUT, ep);
                }
                if (status & HSUSBD_EPINTSTS_NAKIF_Msk) {
                    reg->EP[idx].EPINTSTS = HSUSBD_EPINTSTS_NAKIF_Msk;
                    m480_usbd_hs_notify(usbd_hs, USB_ON_NAK, ep);
                }
            }
        }
    }
}

#endif
