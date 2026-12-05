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

#ifndef __VSF_SPI_NOR_FLASH_H__
#define __VSF_SPI_NOR_FLASH_H__

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"

#if (VSF_HAL_USE_FLASH == ENABLED) && (VSF_HAL_USE_SPI == ENABLED)               \
        && (VSF_HAL_USE_GPIO == ENABLED) && (VSF_HAL_USE_SPI_NOR == ENABLED)

#include "hal/driver/common/template/vsf_template_spi.h"
#include "hal/driver/common/template/vsf_template_gpio.h"
#include "hal/driver/common/template/vsf_template_flash.h"

#include "kernel/vsf_kernel.h"

#if VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER != ENABLED
#   error "vsf_spi_nor_flash needs VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER == ENABLED"
#endif

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#ifndef VSF_SPI_NOR_FLASH_CFG_MULTI_CLASS
#   define VSF_SPI_NOR_FLASH_CFG_MULTI_CLASS            VSF_FLASH_CFG_MULTI_CLASS
#endif

#if !defined(VSF_SPI_NOR_FLASH_COUNT) && !defined(VSF_SPI_NOR_FLASH_MASK)
#   define VSF_SPI_NOR_FLASH_COUNT                      1
#endif

//! \~english RDSR polling period in ms while a program/erase cycle is in progress
//! \~chinese 编程/擦除在途时 RDSR 轮询的间隔（毫秒）
#ifndef VSF_SPI_NOR_FLASH_CFG_BUSY_POLL_MS
#   define VSF_SPI_NOR_FLASH_CFG_BUSY_POLL_MS           20
#endif

//! \~english total wait budget in ms for one program/erase cycle, error mask reports on expiry
//! \~chinese 单次编程/擦除的总等待预算（毫秒），超时经错误掩码上报
#ifndef VSF_SPI_NOR_FLASH_CFG_BUSY_TIMEOUT_MS
#   define VSF_SPI_NOR_FLASH_CFG_BUSY_TIMEOUT_MS        5000
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef enum vsf_spi_nor_flash_op_t {
    VSF_SPI_NOR_FLASH_OP_NONE = 0,
    VSF_SPI_NOR_FLASH_OP_JEDEC,
    VSF_SPI_NOR_FLASH_OP_ERASE,
    VSF_SPI_NOR_FLASH_OP_WRITE,
    VSF_SPI_NOR_FLASH_OP_READ,
} vsf_spi_nor_flash_op_t;

typedef enum vsf_spi_nor_flash_fsm_t {
    VSF_SPI_NOR_FLASH_FSM_IDLE = 0,
    VSF_SPI_NOR_FLASH_FSM_JEDEC_CMD,
    VSF_SPI_NOR_FLASH_FSM_JEDEC_DATA,
    VSF_SPI_NOR_FLASH_FSM_WREN,
    VSF_SPI_NOR_FLASH_FSM_WAIT_BUSY,
    VSF_SPI_NOR_FLASH_FSM_RDSR_CMD,
    VSF_SPI_NOR_FLASH_FSM_RDSR_DATA,
    VSF_SPI_NOR_FLASH_FSM_READ_CMD,
    VSF_SPI_NOR_FLASH_FSM_READ_DATA,
    VSF_SPI_NOR_FLASH_FSM_PP_CMD,
    VSF_SPI_NOR_FLASH_FSM_PP_DATA,
    VSF_SPI_NOR_FLASH_FSM_SE_CMD,
} vsf_spi_nor_flash_fsm_t;

typedef struct vsf_spi_nor_flash_t {
#if VSF_SPI_NOR_FLASH_CFG_MULTI_CLASS == ENABLED
    vsf_flash_t             vsf_flash;
#endif

    //! \~english configuration members, all must be filled before
    //!          vsf_spi_nor_flash_init(); the SPI instance is owned by the
    //!          caller and used exclusively by the driver. Capacity is in bytes
    //!          (up to 16 MiB); the sector erase command erases 4096 bytes.
    //! \~chinese 配置成员，须在 vsf_spi_nor_flash_init() 之前全部填好；
    //!          SPI 实例归调用者所有，由驱动独占。容量单位为字节，最大 16 MiB，擦除扇区为 4096 字节。
    vsf_spi_t               *spi;
    vsf_gpio_t              *cs_port;
    vsf_gpio_pin_mask_t     cs_pin_mask;
    uint32_t                clock_hz;
    vsf_flash_size_t        capacity;
    vsf_flash_size_t        page_size;
    vsf_flash_size_t        sector_size;

    //! \~english implementation state, do not touch outside the driver
    //! \~chinese 实现状态，驱动外不得触碰
    vsf_flash_isr_t         isr;
    vsf_flash_irq_mask_t    irq_mask;
    vsf_callback_timer_t    timer;
    vsf_spi_nor_flash_op_t  op;
    vsf_spi_nor_flash_fsm_t fsm;
    vsf_flash_size_t        addr;
    uint8_t                 *buffer;
    vsf_flash_size_t        remain;
    vsf_flash_size_t        chunk;
    uint32_t                busy_start_ms;
    uint8_t                 cmd[4];
    uint8_t                 sr;
    uint8_t                 jedec_id[3];
    uint_fast8_t            callbacks;
    bool                    enabled;
    bool                    jedec_valid;
} vsf_spi_nor_flash_t;

/*============================ GLOBAL VARIABLES ==============================*/

#define VSF_FLASH_CFG_DEC_PREFIX                        vsf_spi_nor
#define VSF_FLASH_CFG_DEC_UPCASE_PREFIX                 VSF_SPI_NOR
#include "hal/driver/common/flash/flash_template.h"

/*============================ PROTOTYPES ====================================*/

/** \~english
 *  @brief Fetch the cached JEDEC ID, or start an asynchronous probe when idle.
 *  @param[in] flash_ptr: a pointer to structure @ref vsf_spi_nor_flash_t
 *  @param[out] jedec_id: 3 bytes, manufacturer / memory type / capacity
 *  @return true if the probe has completed and jedec_id holds the device ID;
 *          the probe result is advisory only, read/erase/write do not depend
 *          on it because geometry comes from the configuration members
 *  \~chinese
 *  @brief 读取缓存的 JEDEC ID。尚未探测时，在总线空闲时发起异步探测。
 *  @param[in] flash_ptr: 指向结构体 @ref vsf_spi_nor_flash_t 的指针
 *  @param[out] jedec_id: 3 字节，厂商 / 存储类型 / 容量
 *  @return 探测已完成时返回 true 且 jedec_id 有效；探测结果仅供参考，
 *          读/擦/写不依赖它 —— 几何参数来自配置成员
 */
extern bool vsf_spi_nor_flash_get_jedec_id(vsf_spi_nor_flash_t *flash_ptr,
        uint8_t jedec_id[3]);

#ifdef __cplusplus
}
#endif

#endif      // VSF_HAL_USE_FLASH && VSF_HAL_USE_SPI && VSF_HAL_USE_GPIO && VSF_HAL_USE_SPI_NOR
#endif      // __VSF_SPI_NOR_FLASH_H__
