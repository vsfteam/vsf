/*****************************************************************************
 *   Copyright(C)2009-2026 by VSF Team                                       *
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

#include "hal/vsf_hal_cfg.h"
#include "soc/soc_caps.h"

#if SOC_USB_OTG_SUPPORTED && VSF_USE_USB_DEVICE == ENABLED && VSF_USBD_USE_DCD_DWCOTG == ENABLED

#include "vsf.h"
#include "./esp_usb_dcd.h"

#include "esp_intr_alloc.h"
#include "esp_private/usb_phy.h"
#include "hal/usb_dwc_ll.h"
#include "soc/usb_periph.h"

/*============================ TYPES =========================================*/

typedef struct vsf_hw_usb_t {
    usb_phy_handle_t    phy_handle;
    intr_handle_t       intr_handle;
    usb_ip_irqhandler_t irq_handler;
    void               *irq_param;
} vsf_hw_usb_t;

/*============================ LOCAL VARIABLES ===============================*/

static vsf_hw_usb_t __s_esp_usb;

/*============================ IMPLEMENTATION ================================*/

static void __esp_usb_isr(void *arg)
{
    VSF_UNUSED_PARAM(arg);
    __vsf_arch_irq_enter();
    if (__s_esp_usb.irq_handler != NULL) {
        __s_esp_usb.irq_handler(__s_esp_usb.irq_param);
    }
    __vsf_arch_irq_leave();
}

static vsf_err_t __esp_usbd_ensure_phy(void)
{
    if (NULL == __s_esp_usb.phy_handle) {
        const usb_phy_config_t phy_cfg = {
            .controller = USB_PHY_CTRL_OTG,
            .target     = USB_PHY_TARGET_INT,
            .otg_mode   = USB_OTG_MODE_DEVICE,
            .otg_speed  = USB_PHY_SPEED_FULL,
        };
        if (usb_new_phy(&phy_cfg, &__s_esp_usb.phy_handle) != ESP_OK) {
            return VSF_ERR_FAIL;
        }
    }
    return VSF_ERR_NONE;
}

static vsf_err_t __esp_usbd_ip_init(usb_dc_ip_cfg_t *cfg)
{
    if (__esp_usbd_ensure_phy() != VSF_ERR_NONE) {
        return VSF_ERR_FAIL;
    }

    __s_esp_usb.irq_handler = cfg->irqhandler;
    __s_esp_usb.irq_param   = cfg->param;

    if (NULL == __s_esp_usb.intr_handle) {
        if (esp_intr_alloc(usb_dwc_info.controllers[0].irq, ESP_INTR_FLAG_LOWMED,
                           __esp_usb_isr, NULL, &__s_esp_usb.intr_handle) != ESP_OK) {
            return VSF_ERR_FAIL;
        }
    }
    return VSF_ERR_NONE;
}

static void __esp_usbd_ip_fini(void)
{
    if (__s_esp_usb.intr_handle != NULL) {
        (void)esp_intr_free(__s_esp_usb.intr_handle);
        __s_esp_usb.intr_handle = NULL;
    }
    if (__s_esp_usb.phy_handle != NULL) {
        (void)usb_del_phy(__s_esp_usb.phy_handle);
        __s_esp_usb.phy_handle = NULL;
    }
    __s_esp_usb.irq_handler = NULL;
    __s_esp_usb.irq_param   = NULL;
}

static void __esp_usbd_ip_get_info(usb_dc_ip_info_t *info)
{
    vk_dwcotg_dc_ip_info_t *dwcotg_info = (vk_dwcotg_dc_ip_info_t *)info;
    VSF_HAL_ASSERT(dwcotg_info != NULL);
    (void)__esp_usbd_ensure_phy();

    usb_dwc_dev_t *hw = USB_DWC_LL_GET_HW(0);
    uint8_t ep_num = (uint8_t)((hw->ghwcfg2_reg.numdeveps + 1u) << 1);
    dwcotg_info->regbase          = (void *)hw;
    dwcotg_info->ep_num           = (uint8_t)vsf_min((uint_fast32_t)ep_num,
                                                     (uint_fast32_t)VSF_DWCOTG_DCD_CFG_EP_NUM);
    dwcotg_info->buffer_word_size = (uint16_t)usb_dwc_ll_ghwcfg_get_fifo_depth(hw);
    dwcotg_info->speed            = USB_SPEED_FULL;
    dwcotg_info->dma_en           = false;
    dwcotg_info->ulpi_en          = false;
    dwcotg_info->utmi_en          = false;
    dwcotg_info->vbus_en          = false;
}

static void __esp_usbd_ip_connect(void)
{
}

static void __esp_usbd_ip_disconnect(void)
{
}

static void __esp_usbd_ip_irq(void)
{
}

static void __esp_usbd_ip_irq_enable(void)
{
    if (__s_esp_usb.intr_handle != NULL) {
        (void)esp_intr_enable(__s_esp_usb.intr_handle);
    }
}

static void __esp_usbd_ip_irq_disable(void)
{
    if (__s_esp_usb.intr_handle != NULL) {
        (void)esp_intr_disable(__s_esp_usb.intr_handle);
    }
}

static const i_usb_dc_ip_t __s_esp_usbd_ip = {
    .Init       = __esp_usbd_ip_init,
    .Fini       = __esp_usbd_ip_fini,
    .GetInfo    = __esp_usbd_ip_get_info,
    .Connect    = __esp_usbd_ip_connect,
    .Disconnect = __esp_usbd_ip_disconnect,
    .Irq        = __esp_usbd_ip_irq,
    .IrqEnable  = __esp_usbd_ip_irq_enable,
    .IrqDisable = __esp_usbd_ip_irq_disable,
};

static const vk_dwcotg_dcd_param_t __s_esp_dwcotg_param = {
    .op    = &__s_esp_usbd_ip,
    .speed = USB_DC_SPEED_FULL,
};

// vsf-qa: allow-hal-mutable-static (singleton Espressif OTG0 DWC-OTG DCD instance)
vk_dwcotg_dcd_t g_esp_dwcotg_dcd = {
    .param = &__s_esp_dwcotg_param,
};

#endif /* SOC_USB_OTG_SUPPORTED && VSF_USE_USB_DEVICE == ENABLED && VSF_USBD_USE_DCD_DWCOTG == ENABLED */
