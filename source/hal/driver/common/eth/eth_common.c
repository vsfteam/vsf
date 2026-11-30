/*****************************************************************************
 *   Copyright(C)2009-2019 by VSF Team                                       *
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

#define VSF_ETH_CFG_FUNCTION_RENAME DISABLED

#include "hal/driver/driver.h"

#if VSF_HAL_USE_ETH == ENABLED

/*============================ ETHROS ========================================*/
/*============================ ETHROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/

/*============================ IMPLEMENTATION ================================*/

#if VSF_ETH_CFG_MULTI_CLASS == ENABLED

vsf_err_t vsf_eth_init(vsf_eth_t *eth_ptr, vsf_eth_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(eth_ptr != NULL);
    VSF_HAL_ASSERT(eth_ptr->op != NULL);
    VSF_HAL_ASSERT(eth_ptr->op->init != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);

    return eth_ptr->op->init(eth_ptr, cfg_ptr);
}

void vsf_eth_fini(vsf_eth_t *eth_ptr)
{
    VSF_HAL_ASSERT(eth_ptr != NULL);
    VSF_HAL_ASSERT(eth_ptr->op != NULL);
    VSF_HAL_ASSERT(eth_ptr->op->fini != NULL);

    eth_ptr->op->fini(eth_ptr);
}

vsf_err_t vsf_eth_get_configuration(vsf_eth_t *eth_ptr, vsf_eth_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(eth_ptr != NULL);
    VSF_HAL_ASSERT(eth_ptr->op != NULL);
    VSF_HAL_ASSERT(eth_ptr->op->get_configuration != NULL);
    VSF_HAL_ASSERT(cfg_ptr != NULL);

    return eth_ptr->op->get_configuration(eth_ptr, cfg_ptr);
}

fsm_rt_t vsf_eth_enable(vsf_eth_t *eth_ptr)
{
    VSF_HAL_ASSERT(eth_ptr != NULL);
    VSF_HAL_ASSERT(eth_ptr->op != NULL);
    VSF_HAL_ASSERT(eth_ptr->op->enable != NULL);

    return eth_ptr->op->enable(eth_ptr);
}

fsm_rt_t vsf_eth_disable(vsf_eth_t *eth_ptr)
{
    VSF_HAL_ASSERT(eth_ptr != NULL);
    VSF_HAL_ASSERT(eth_ptr->op != NULL);
    VSF_HAL_ASSERT(eth_ptr->op->disable != NULL);

    return eth_ptr->op->disable(eth_ptr);
}

void vsf_eth_irq_enable(vsf_eth_t *eth_ptr, vsf_eth_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(eth_ptr != NULL);
    VSF_HAL_ASSERT(eth_ptr->op != NULL);
    VSF_HAL_ASSERT(eth_ptr->op->irq_enable != NULL);

    eth_ptr->op->irq_enable(eth_ptr, irq_mask);
}

void vsf_eth_irq_disable(vsf_eth_t *eth_ptr, vsf_eth_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(eth_ptr != NULL);
    VSF_HAL_ASSERT(eth_ptr->op != NULL);
    VSF_HAL_ASSERT(eth_ptr->op->irq_disable != NULL);

    eth_ptr->op->irq_disable(eth_ptr, irq_mask);
}

vsf_err_t vsf_eth_send_request(vsf_eth_t *eth_ptr, vsf_eth_send_buf_desc_t *buf_ptr)
{
    VSF_HAL_ASSERT(eth_ptr != NULL);
    VSF_HAL_ASSERT(eth_ptr->op != NULL);
    VSF_HAL_ASSERT(eth_ptr->op->send_request != NULL);
    VSF_HAL_ASSERT(buf_ptr != NULL);

    return eth_ptr->op->send_request(eth_ptr, buf_ptr);
}

vsf_err_t vsf_eth_recv_request(vsf_eth_t *eth_ptr, vsf_eth_recv_buf_desc_t *buf_ptr)
{
    VSF_HAL_ASSERT(eth_ptr != NULL);
    VSF_HAL_ASSERT(eth_ptr->op != NULL);
    VSF_HAL_ASSERT(eth_ptr->op->recv_request != NULL);
    VSF_HAL_ASSERT(buf_ptr != NULL);

    return eth_ptr->op->recv_request(eth_ptr, buf_ptr);
}

vsf_err_t vsf_eth_send_sg_request(vsf_eth_t *eth_ptr, vsf_eth_send_sg_buf_desc_t *buf_ptr, uint32_t sg_count)
{
    VSF_HAL_ASSERT(eth_ptr != NULL);
    VSF_HAL_ASSERT(eth_ptr->op != NULL);
    VSF_HAL_ASSERT(eth_ptr->op->send_sg_request != NULL);
    VSF_HAL_ASSERT(buf_ptr != NULL);

    return eth_ptr->op->send_sg_request(eth_ptr, buf_ptr, sg_count);
}

vsf_err_t vsf_eth_recv_sg_request(vsf_eth_t *eth_ptr, vsf_eth_recv_sg_buf_desc_t *buf_ptr, uint32_t sg_count)
{
    VSF_HAL_ASSERT(eth_ptr != NULL);
    VSF_HAL_ASSERT(eth_ptr->op != NULL);
    VSF_HAL_ASSERT(eth_ptr->op->recv_sg_request != NULL);
    VSF_HAL_ASSERT(buf_ptr != NULL);

    return eth_ptr->op->recv_sg_request(eth_ptr, buf_ptr, sg_count);
}

vsf_err_t vsf_eth_ctrl(vsf_eth_t *eth_ptr, vsf_eth_ctrl_t ctrl, void *param)
{
    VSF_HAL_ASSERT(eth_ptr != NULL);
    VSF_HAL_ASSERT(eth_ptr->op != NULL);
    VSF_HAL_ASSERT(eth_ptr->op->ctrl != NULL);

    return eth_ptr->op->ctrl(eth_ptr, ctrl, param);
}

vsf_eth_status_t vsf_eth_status(vsf_eth_t *eth_ptr)
{
    VSF_HAL_ASSERT(eth_ptr != NULL);
    VSF_HAL_ASSERT(eth_ptr->op != NULL);
    VSF_HAL_ASSERT(eth_ptr->op->status != NULL);

    return eth_ptr->op->status(eth_ptr);
}

vsf_eth_capability_t vsf_eth_capability(vsf_eth_t *eth_ptr)
{
    VSF_HAL_ASSERT(eth_ptr != NULL);
    VSF_HAL_ASSERT(eth_ptr->op != NULL);
    VSF_HAL_ASSERT(eth_ptr->op->capability != NULL);

    return eth_ptr->op->capability(eth_ptr);
}


vsf_eth_irq_mask_t vsf_eth_irq_clear(vsf_eth_t *eth_ptr, vsf_eth_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(eth_ptr != NULL);
    VSF_HAL_ASSERT(eth_ptr->op != NULL);
    VSF_HAL_ASSERT(eth_ptr->op->irq_clear != NULL);

    return eth_ptr->op->irq_clear(eth_ptr, irq_mask);
}

vsf_err_t vsf_eth_phy_read_reg(vsf_eth_t *eth_ptr, uint16_t reg_addr, uint32_t *value_ptr)
{
    VSF_HAL_ASSERT(eth_ptr != NULL);
    VSF_HAL_ASSERT(eth_ptr->op != NULL);
    VSF_HAL_ASSERT(eth_ptr->op->phy_read_reg != NULL);
    VSF_HAL_ASSERT(value_ptr != NULL);

    return eth_ptr->op->phy_read_reg(eth_ptr, reg_addr, value_ptr);
}

vsf_err_t vsf_eth_phy_write_reg(vsf_eth_t *eth_ptr, uint16_t reg_addr, uint32_t value)
{
    VSF_HAL_ASSERT(eth_ptr != NULL);
    VSF_HAL_ASSERT(eth_ptr->op != NULL);
    VSF_HAL_ASSERT(eth_ptr->op->phy_write_reg != NULL);

    return eth_ptr->op->phy_write_reg(eth_ptr, reg_addr, value);
}

vsf_err_t vsf_eth_phy_set_mode(vsf_eth_t *eth_ptr, vsf_eth_phy_mode_t mode)
{
    VSF_HAL_ASSERT(eth_ptr != NULL);
    VSF_HAL_ASSERT(eth_ptr->op != NULL);
    VSF_HAL_ASSERT(eth_ptr->op->phy_set_mode != NULL);

    return eth_ptr->op->phy_set_mode(eth_ptr, mode);
}

vsf_err_t vsf_eth_phy_get_link_status(vsf_eth_t *eth_ptr, vsf_eth_phy_mode_t *phy_mode_ptr)
{
    VSF_HAL_ASSERT(eth_ptr != NULL);
    VSF_HAL_ASSERT(eth_ptr->op != NULL);
    VSF_HAL_ASSERT(eth_ptr->op->phy_get_link_status != NULL);
    VSF_HAL_ASSERT(phy_mode_ptr != NULL);

    return eth_ptr->op->phy_get_link_status(eth_ptr, phy_mode_ptr);
}

#endif /* VSF_ETH_CFG_MULTI_CLASS == ENABLED */

#endif /* VSF_HAL_USE_ETH == ENABLED */
