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

#ifndef __VSF_TEMPLATE_FLASH_H__
#define __VSF_TEMPLATE_FLASH_H__

/*============================ INCLUDES ======================================*/

#include "./vsf_template_hal_driver.h"
#include "hal/arch/vsf_arch.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/

/**
 * \~english
 * @brief Enable multi-class support by default for maximum availability.
 * @note May be called while transfers are in progress; poll until fsm_rt_cpl is returned.
 *       Once fsm_rt_cpl is returned, ongoing transfers are aborted without completion callbacks
 *       and transfer buffers may be safely released.
 *
 * \~chinese
 * @brief 默认启用多类支持，以获得最大可用性。
 */
#ifndef VSF_FLASH_CFG_MULTI_CLASS
#   define VSF_FLASH_CFG_MULTI_CLASS                        ENABLED
#endif

/**
 * \~english
 * @brief Define flash hardware mask if count is defined
 *
 * \~chinese
 * @brief 如果定义了flash硬件数量，则定义对应的掩码
 */
#if defined(VSF_HW_FLASH_COUNT) && !defined(VSF_HW_FLASH_MASK)
#   define VSF_HW_FLASH_MASK                                VSF_HAL_COUNT_TO_MASK(VSF_HW_FLASH_COUNT)
#endif

/**
 * \~english
 * @brief Define flash hardware count if mask is defined
 *
 * \~chinese
 * @brief 如果定义了flash硬件掩码，则定义对应的数量
 */
#if defined(VSF_HW_FLASH_MASK) && !defined(VSF_HW_FLASH_COUNT)
#   define VSF_HW_FLASH_COUNT                               VSF_HAL_MASK_TO_COUNT(VSF_HW_FLASH_MASK)
#endif

/**
 * \~english
 * @brief We can redefine VSF_FLASH_CFG_PREFIX to specify a prefix to call a
 *        specific driver directly in the application code.
 *
 * \~chinese
 * @brief 可以重定义 VSF_FLASH_CFG_PREFIX 来指定一个前缀，用于在应用代码中
 *        直接调用特定驱动。
 */
#ifndef VSF_FLASH_CFG_PREFIX
#   if VSF_FLASH_CFG_MULTI_CLASS == ENABLED
#       define VSF_FLASH_CFG_PREFIX                         vsf
#   elif defined(VSF_HW_FLASH_COUNT) && (VSF_HW_FLASH_COUNT != 0)
#       define VSF_FLASH_CFG_PREFIX                         vsf_hw
#   else
#       define VSF_FLASH_CFG_PREFIX                         vsf
#   endif
#endif

/**
 * \~english
 * @brief Disable VSF_FLASH_CFG_FUNCTION_RENAME to use the original function names
 *        (e.g., vsf_flash_init()).
 *
 * \~chinese
 * @brief 禁用 VSF_FLASH_CFG_FUNCTION_RENAME 以使用原始函数名
 *        (例如 vsf_flash_init())。
 */
#ifndef VSF_FLASH_CFG_FUNCTION_RENAME
#   define VSF_FLASH_CFG_FUNCTION_RENAME                    ENABLED
#endif

/**
 * \~english
 * @brief Enable option to reimplement interrupt mask type in specific hardware drivers.
 *
 * \~chinese
 * @brief 启用在特定硬件驱动中重新实现中断掩码类型的选项。
 */
#ifndef VSF_FLASH_CFG_REIMPLEMENT_TYPE_IRQ_MASK
#   define VSF_FLASH_CFG_REIMPLEMENT_TYPE_IRQ_MASK          DISABLED
#endif

/**
 * \~english
 * @brief Enable option to reimplement flash size type in specific hardware drivers.
 *
 * \~chinese
 * @brief 在具体硬件驱动中启用重新实现flash大小类型的选项。
 */
#ifndef VSF_FLASH_CFG_REIMPLEMENT_TYPE_FLASH_SIZE
#   define VSF_FLASH_CFG_REIMPLEMENT_TYPE_FLASH_SIZE        DISABLED
#endif

/**
 * \~english
 * @brief Enable option to reimplement status type in specific hardware drivers.
 *
 * \~chinese
 * @brief 在具体硬件驱动中启用重新实现状态类型的选项。
 */
#ifndef VSF_FLASH_CFG_REIMPLEMENT_TYPE_STATUS
#   define VSF_FLASH_CFG_REIMPLEMENT_TYPE_STATUS            DISABLED
#endif

/**
 * \~english
 * @brief Enable option to reimplement configuration type.
 * For compatibility, members should not be deleted when redefining.
 *
 * \~chinese
 * @brief 启用重新实现配置类型的选项。
 * 为保证兼容性，重新定义时不应删除成员。
 */
#ifndef VSF_FLASH_CFG_REIMPLEMENT_TYPE_CFG
#   define VSF_FLASH_CFG_REIMPLEMENT_TYPE_CFG               DISABLED
#endif

/**
 * \~english
 * @brief Enable option to reimplement capability type.
 * For compatibility, members should not be deleted when redefining.
 *
 * \~chinese
 * @brief 启用重新实现能力类型的选项。
 * 为保证兼容性，重新定义时不应删除成员。
 */
#ifndef VSF_FLASH_CFG_REIMPLEMENT_TYPE_CAPABILITY
#   define VSF_FLASH_CFG_REIMPLEMENT_TYPE_CAPABILITY        DISABLED
#endif

/**
 * \~english
 * @brief Enable inheriting HAL capability to reuse common capability definitions.
 *
 * \~chinese
 * @brief 启用继承HAL能力以重用通用能力定义。
 */
#ifndef VSF_FLASH_CFG_INHERIT_HAL_CAPABILITY
#   define VSF_FLASH_CFG_INHERIT_HAL_CAPABILITY              ENABLED
#endif

/**
 * \~english
 * @brief In specific hardware driver, enable macro
 * VSF_FLASH_CFG_REIMPLEMENT_TYPE_CTRL to redefine enum
 * @ref vsf_flash_ctrl_t.
 * \~chinese
 * @brief 在特定硬件驱动中，启用宏 VSF_FLASH_CFG_REIMPLEMENT_TYPE_CTRL
 * 来重新定义枚举 @ref vsf_flash_ctrl_t。
 */
#ifndef VSF_FLASH_CFG_REIMPLEMENT_TYPE_CTRL
#   define VSF_FLASH_CFG_REIMPLEMENT_TYPE_CTRL              DISABLED
#endif

/**
 * \~english
 * @brief Enable standard optional features support.
 *
 * This macro controls the availability of standard optional features in the template.
 * Standard optional features include:
 * - Request pause/resume control commands (VSF_FLASH_CTRL_REQUEST_PAUSE, VSF_FLASH_CTRL_REQUEST_RESUME)
 * - Power management control commands (VSF_FLASH_CTRL_POWER_DOWN, VSF_FLASH_CTRL_POWER_UP)
 *
 * @note This macro is for testing purposes only. Users should NOT enable this macro.
 *       Standard optional features should be implemented directly in hardware drivers
 *       if the hardware supports them, rather than enabling this macro in the template.
 *       Enabling this macro may cause compilation errors or unexpected behavior.
 *
 * \~chinese
 * @brief 启用标准可选功能支持。
 *
 * 此宏控制模板中标准可选功能的可用性。标准可选功能包括：
 * - 请求暂停/恢复控制命令（VSF_FLASH_CTRL_REQUEST_PAUSE, VSF_FLASH_CTRL_REQUEST_RESUME）
 * - 电源管理控制命令（VSF_FLASH_CTRL_POWER_DOWN, VSF_FLASH_CTRL_POWER_UP）
 *
 * @note 此宏仅用于测试目的。用户不应启用此宏。
 *       如果硬件支持标准可选功能，应在硬件驱动中直接实现，而不是在模板中启用此宏。
 *       启用此宏可能导致编译错误或意外行为。
 */
#ifndef __VSF_FLASH_CFG_SUPPORT_STANDARD_OPTIONAL
#   define __VSF_FLASH_CFG_SUPPORT_STANDARD_OPTIONAL DISABLED
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/

#define VSF_FLASH_APIS(__prefix_name) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, vsf_err_t,              flash, init,                  VSF_MCONNECT(__prefix_name, _t) *flash_ptr, vsf_flash_cfg_t *cfg_ptr) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, void,                   flash, fini,                  VSF_MCONNECT(__prefix_name, _t) *flash_ptr) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, vsf_err_t,              flash, get_configuration,     VSF_MCONNECT(__prefix_name, _t) *flash_ptr, vsf_flash_cfg_t *cfg_ptr) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, fsm_rt_t,               flash, enable,                VSF_MCONNECT(__prefix_name, _t) *flash_ptr) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, fsm_rt_t,               flash, disable,               VSF_MCONNECT(__prefix_name, _t) *flash_ptr) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, vsf_flash_status_t,     flash, status,                VSF_MCONNECT(__prefix_name, _t) *flash_ptr) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, vsf_flash_capability_t, flash, capability,            VSF_MCONNECT(__prefix_name, _t) *flash_ptr) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, void,                   flash, irq_enable,            VSF_MCONNECT(__prefix_name, _t) *flash_ptr, vsf_flash_irq_mask_t irq_mask) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, void,                   flash, irq_disable,           VSF_MCONNECT(__prefix_name, _t) *flash_ptr, vsf_flash_irq_mask_t irq_mask) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, vsf_flash_irq_mask_t,   flash, irq_clear,              VSF_MCONNECT(__prefix_name, _t) *flash_ptr, vsf_flash_irq_mask_t irq_mask) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, vsf_err_t,              flash, erase_one_sector,      VSF_MCONNECT(__prefix_name, _t) *flash_ptr, vsf_flash_size_t offset_of_bytes) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, vsf_err_t,              flash, erase_multi_sector,    VSF_MCONNECT(__prefix_name, _t) *flash_ptr, vsf_flash_size_t offset_of_bytes, vsf_flash_size_t size_of_bytes) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, vsf_err_t,              flash, erase_all,             VSF_MCONNECT(__prefix_name, _t) *flash_ptr) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, vsf_err_t,              flash, write_one_sector,      VSF_MCONNECT(__prefix_name, _t) *flash_ptr, vsf_flash_size_t offset_of_bytes, uint8_t* buffer, vsf_flash_size_t size_of_bytes) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, vsf_err_t,              flash, write_multi_sector,    VSF_MCONNECT(__prefix_name, _t) *flash_ptr, vsf_flash_size_t offset_of_bytes, uint8_t* buffer, vsf_flash_size_t size_of_bytes) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, vsf_err_t,              flash, read_one_sector,       VSF_MCONNECT(__prefix_name, _t) *flash_ptr, vsf_flash_size_t offset_of_bytes, uint8_t* buffer, vsf_flash_size_t size_of_bytes) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, vsf_err_t,              flash, read_multi_sector,     VSF_MCONNECT(__prefix_name, _t) *flash_ptr, vsf_flash_size_t offset_of_bytes, uint8_t* buffer, vsf_flash_size_t size_of_bytes) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, vsf_err_t,              flash, ctrl,                  VSF_MCONNECT(__prefix_name, _t) *flash_ptr, vsf_flash_ctrl_t ctrl, void* param)

/*============================ TYPES =========================================*/

#if VSF_FLASH_CFG_REIMPLEMENT_TYPE_IRQ_MASK == DISABLED
/**
 * \~english
 * @brief Predefined VSF Flash interrupts that can be reimplemented in specific HAL drivers
 *
 * \~chinese
 * @brief 预定义的 VSF Flash 中断，可以在具体的 HAL 驱动重新实现
 */
typedef enum vsf_flash_irq_mask_t {
    VSF_FLASH_IRQ_ERASE_MASK        = (0x1ul << 0),  //!< \~english Erase operation complete \~chinese 擦除操作完成
    VSF_FLASH_IRQ_WRITE_MASK        = (0x1ul << 1),  //!< \~english Write operation complete \~chinese 写入操作完成
    VSF_FLASH_IRQ_READ_MASK         = (0x1ul << 2),  //!< \~english Read operation complete \~chinese 读取操作完成

    VSF_FLASH_IRQ_ERASE_ERROR_MASK  = (0x1ul << 3),  //!< \~english Erase operation error \~chinese 擦除操作错误
    VSF_FLASH_IRQ_WRITE_ERROR_MASK  = (0x1ul << 4),  //!< \~english Write operation error \~chinese 写入操作错误
    VSF_FLASH_IRQ_READ_ERROR_MASK   = (0x1ul << 5),  //!< \~english Read operation error \~chinese 读取操作错误
} vsf_flash_irq_mask_t;
#endif

enum {
    VSF_FLASH_IRQ_COUNT             = 6,
    VSF_FLASH_IRQ_ALL_BITS_MASK     = VSF_FLASH_IRQ_ERASE_MASK       |
                                      VSF_FLASH_IRQ_WRITE_MASK       |
                                      VSF_FLASH_IRQ_READ_MASK        |
                                      VSF_FLASH_IRQ_ERASE_ERROR_MASK |
                                      VSF_FLASH_IRQ_WRITE_ERROR_MASK |
                                      VSF_FLASH_IRQ_READ_ERROR_MASK,
};

#if VSF_FLASH_CFG_REIMPLEMENT_TYPE_FLASH_SIZE == DISABLED
typedef uint_fast32_t vsf_flash_size_t;
#endif

#if VSF_FLASH_CFG_REIMPLEMENT_TYPE_CFG == DISABLED
/**
 * \~english
 * @brief Flash structure and related types for configuration
 *
 * \~chinese
 * @brief Flash 结构体和配置相关类型
 */
typedef struct vsf_flash_t vsf_flash_t;
typedef void vsf_flash_isr_handler_t(void *target_ptr, vsf_flash_t *flash_ptr,
                                     vsf_flash_irq_mask_t mask);
typedef struct vsf_flash_isr_t {
    vsf_flash_isr_handler_t *handler_fn;  //!< \~english Interrupt handler function \~chinese 中断处理函数
    void                    *target_ptr;  //!< \~english User target pointer \~chinese 用户目标指针
    vsf_arch_prio_t          prio;        //!< \~english Interrupt priority \~chinese 中断优先级
} vsf_flash_isr_t;
typedef struct vsf_flash_cfg_t {
    vsf_flash_isr_t isr;                  //!< \~english Interrupt configuration \~chinese 中断配置
} vsf_flash_cfg_t;
#endif

#if VSF_FLASH_CFG_REIMPLEMENT_TYPE_STATUS == DISABLED
/**
 * \~english
 * @brief Flash status structure that can be reimplemented in specific HAL drivers
 *
 * \~chinese
 * @brief 可在具体 HAL 驱动中重新实现的 Flash 状态结构体
 */
typedef struct vsf_flash_status_t {
    union {
        inherit(vsf_peripheral_status_t)
        struct {
            uint32_t is_busy : 1;         //!< \~english Flash is busy \~chinese Flash 处于忙状态
        };
    };
} vsf_flash_status_t;
#endif

#if VSF_FLASH_CFG_REIMPLEMENT_TYPE_CAPABILITY == DISABLED
typedef struct vsf_flash_capability_t {
#if VSF_FLASH_CFG_INHERIT_HAL_CAPABILITY == ENABLED
    inherit(vsf_peripheral_capability_t)
#endif
    vsf_flash_irq_mask_t irq_mask;

    vsf_flash_size_t base_address;
    vsf_flash_size_t max_size;
    vsf_flash_size_t erase_sector_size;
    vsf_flash_size_t write_sector_size;
    struct {
        // Some flash allow only full sectors to be write or read
        uint8_t none_sector_aligned_write : 1;
        uint8_t none_sector_aligned_read  : 1;
    };
} vsf_flash_capability_t;
#endif

#if VSF_FLASH_CFG_REIMPLEMENT_TYPE_CTRL == DISABLED
/**
 * \~english
 * @brief Predefined VSF Flash control commands that can be reimplemented in specific HAL drivers.
 * @note Used as the 'ctrl' parameter (second parameter) in vsf_flash_ctrl(vsf_flash_t *flash_ptr, vsf_flash_ctrl_t ctrl, void *param) function
 * @note The 'param' parameter (third parameter) type depends on the specific control command
 * \~chinese
 * @brief 预定义的 VSF Flash 控制命令，可以在特定的 HAL 驱动中重新实现。
 * @note 作为 vsf_flash_ctrl(vsf_flash_t *flash_ptr, vsf_flash_ctrl_t ctrl, void *param) 函数中的 'ctrl' 参数（第二个参数）
 * @note 'param' 参数（第三个参数）的类型取决于具体的控制命令
 *
 * \~english
 * Optional control commands require one or more enumeration options and a macro with the same
 * name to determine if they are supported at runtime. If the feature supports more than
 * one option, it is recommended to provide the corresponding MASK option, so that the
 * user can check for supported features at compile-time.
 *
 * Feature Classification:
 * - Mandatory: None (only __VSF_FLASH_CTRL_DUMMY is defined by default)
 * - Standard Optional: VSF_FLASH_CTRL_REQUEST_PAUSE, VSF_FLASH_CTRL_REQUEST_RESUME,
 *                      VSF_FLASH_CTRL_POWER_DOWN, VSF_FLASH_CTRL_POWER_UP
 *                      (protected by __VSF_FLASH_CFG_SUPPORT_STANDARD_OPTIONAL, should not be enabled)
 *
 * \~chinese
 * 可选控制命令需要提供一个或多个枚举选项，还需要提供同名的宏，以便用户在运行时判断是否支持。
 * 如果该功能支持多个选项，建议提供相应的 MASK 选项，以便用户在编译时检查支持的功能。
 *
 * 功能分类：
 * - 必选：无（默认仅定义 __VSF_FLASH_CTRL_DUMMY）
 * - 标准可选：VSF_FLASH_CTRL_REQUEST_PAUSE, VSF_FLASH_CTRL_REQUEST_RESUME,
 *            VSF_FLASH_CTRL_POWER_DOWN, VSF_FLASH_CTRL_POWER_UP
 *            （由 __VSF_FLASH_CFG_SUPPORT_STANDARD_OPTIONAL 宏保护，不应被开启）
 */
typedef enum vsf_flash_ctrl_t {
    //! \~english
    //! @brief Dummy value for compilation, required when no actual control commands are defined.
    //! @note This value is needed only when using the template default enum definition
    //!       (VSF_FLASH_CFG_REIMPLEMENT_TYPE_CTRL == DISABLED) and all optional control
    //!       commands are commented out. It ensures the enum has at least one member
    //!       to avoid compilation errors with some C compilers that don't allow empty enums.
    //! @note If you enable any control commands below (uncomment them), or if you
    //!       redefine the enum in a specific hardware driver (VSF_FLASH_CFG_REIMPLEMENT_TYPE_CTRL == ENABLED),
    //!       you can remove this DUMMY value as long as at least one actual command is defined.
    //! \~chinese
    //! @brief 编译占位值，当没有定义实际控制命令时需要。
    //! @note 此值仅在以下情况需要：使用模板默认枚举定义
    //!       (VSF_FLASH_CFG_REIMPLEMENT_TYPE_CTRL == DISABLED) 且所有可选控制命令都被注释掉时。
    //!       它确保枚举至少有一个成员，以避免某些不允许空枚举的 C 编译器报错。
    //! @note 如果启用了以下任何控制命令（取消注释），或者在特定硬件驱动中重新定义了枚举
    //!       (VSF_FLASH_CFG_REIMPLEMENT_TYPE_CTRL == ENABLED)，只要定义了至少一个实际命令，
    //!       就可以删除此 DUMMY 值。
    __VSF_FLASH_CTRL_DUMMY = 0,

    /**
     * \~english
     * @brief Standard optional control commands for pause/resume functionality
     * Note: These are standard optional features. This macro should NOT be enabled in template.
     * \~chinese
     * @brief 标准可选的暂停/恢复控制命令
     * 注意：这些是标准可选功能。此宏不应在模板中开启。
     */
#if __VSF_FLASH_CFG_SUPPORT_STANDARD_OPTIONAL
    VSF_FLASH_CTRL_REQUEST_PAUSE  = (0x1ul << 0),    //!< \~english Request to pause Flash operation \~chinese 请求暂停 Flash 操作
#   define VSF_FLASH_CTRL_REQUEST_PAUSE VSF_FLASH_CTRL_REQUEST_PAUSE
    VSF_FLASH_CTRL_REQUEST_RESUME = (0x1ul << 1),    //!< \~english Request to resume Flash operation \~chinese 请求恢复 Flash 操作
#   define VSF_FLASH_CTRL_REQUEST_RESUME VSF_FLASH_CTRL_REQUEST_RESUME

    /**
     * \~english
     * @brief Standard optional control commands for power management
     * Note: These are standard optional features. This macro should NOT be enabled in template.
     * \~chinese
     * @brief 标准可选的电源管理控制命令
     * 注意：这些是标准可选功能。此宏不应在模板中开启。
     */
    VSF_FLASH_CTRL_POWER_DOWN    = (0x1ul << 2),    //!< \~english Put Flash into power down mode \~chinese 使 Flash 进入掉电模式
#   define VSF_FLASH_CTRL_POWER_DOWN VSF_FLASH_CTRL_POWER_DOWN
    VSF_FLASH_CTRL_POWER_UP      = (0x1ul << 3),    //!< \~english Wake Flash from power down mode \~chinese 从掉电模式唤醒 Flash
#   define VSF_FLASH_CTRL_POWER_UP VSF_FLASH_CTRL_POWER_UP
#endif
} vsf_flash_ctrl_t;
#endif

typedef struct vsf_flash_op_t {
/// @cond
#undef __VSF_HAL_TEMPLATE_API
#define __VSF_HAL_TEMPLATE_API VSF_HAL_TEMPLATE_API_FP
/// @endcond

    VSF_FLASH_APIS(vsf_flash)
} vsf_flash_op_t;

#if VSF_FLASH_CFG_MULTI_CLASS == ENABLED
struct vsf_flash_t {
    const vsf_flash_op_t * op;
};
#endif

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ PROTOTYPES ====================================*/

/**
 \~english
 @brief Initialize a FLASH instance
 @param[in] flash_ptr: a pointer to structure @ref vsf_flash_t
 @param[in] cfg_ptr: a pointer to configuration structure @ref vsf_flash_cfg_t
 @return vsf_err_t: VSF_ERR_NONE if initialization successful, otherwise returns error code

 @note It is not necessary to call vsf_flash_fini() to deinitialization.
 @note vsf_flash_init() should be called before any other FLASH API except vsf_flash_capability().

 \~chinese
 @brief 初始化一个 FLASH 实例
 @param[in] flash_ptr: 指向结构体 @ref vsf_flash_t 的指针
 @param[in] cfg_ptr: 指向配置结构体 @ref vsf_flash_cfg_t 的指针
 @return vsf_err_t: 如果初始化成功返回 VSF_ERR_NONE，否则返回错误码

 @note 初始化失败后不需要调用 vsf_flash_fini() 进行反初始化。
 @note vsf_flash_init() 应该在除 vsf_flash_capability() 之外的其他 FLASH API 之前调用。
 */
extern vsf_err_t vsf_flash_init(vsf_flash_t *flash_ptr, vsf_flash_cfg_t *cfg_ptr);

/**
 \~english
 @brief Finalize a FLASH instance
 @param[in] flash_ptr: a pointer to structure @ref vsf_flash_t
 @return none

 \~chinese
 @brief 终止一个 FLASH 实例
 @param[in] flash_ptr: 指向结构体 @ref vsf_flash_t 的指针
 @return 无
 */
extern void vsf_flash_fini(vsf_flash_t *flash_ptr);

/**
 * \~english
 * @brief Get current configuration of a FLASH instance
 * @param[in] flash_ptr Pointer to FLASH instance
 * @param[out] cfg_ptr Pointer to FLASH configuration structure to store current settings
 * @return vsf_err_t VSF_ERR_NONE if successful, otherwise an error code
 *
 * @note This function retrieves the current configuration of the FLASH instance
 *
 * \~chinese
 * @brief 获取 FLASH 实例的当前配置
 * @param[in] flash_ptr FLASH 实例指针
 * @param[out] cfg_ptr 用于存储当前设置的 FLASH 配置结构体指针
 * @return vsf_err_t 成功返回 VSF_ERR_NONE，否则返回错误码
 *
 * @note 此函数获取 FLASH 实例的当前配置
 */
extern vsf_err_t vsf_flash_get_configuration(vsf_flash_t *flash_ptr, vsf_flash_cfg_t *cfg_ptr);

/**
 \~english
 @brief Enable a FLASH instance
 @param[in] flash_ptr: a pointer to structure @ref vsf_flash_t
 @return fsm_rt_t: fsm_rt_cpl if FLASH was enabled, fsm_rt_on_going if FLASH is still enabling

 \~chinese
 @brief 启用一个 FLASH 实例
 @param[in] flash_ptr: 指向结构体 @ref vsf_flash_t 的指针
 @return fsm_rt_t: 如果 FLASH 实例已启用返回 fsm_rt_cpl，如果 FLASH 实例正在启用过程中返回 fsm_rt_on_going
 */
extern fsm_rt_t vsf_flash_enable(vsf_flash_t *flash_ptr);

/**
 \~english
 @brief Disable a FLASH instance
 @param[in] flash_ptr: a pointer to structure @ref vsf_flash_t
 @return fsm_rt_t: fsm_rt_cpl if FLASH was disabled, fsm_rt_on_going if FLASH is still disabling

 \~chinese
 @brief 禁用一个 FLASH 实例
 @param[in] flash_ptr: 指向结构体 @ref vsf_flash_t 的指针
 @return fsm_rt_t: 如果 FLASH 实例已禁用返回 fsm_rt_cpl，如果 FLASH 实例正在禁用过程中返回 fsm_rt_on_going
 * @note 允许在传输进行中调用；返回 fsm_rt_on_going 时需继续调用直至返回 fsm_rt_cpl。
 *       返回 fsm_rt_cpl 后，在途传输已中止且不触发完成回调，缓冲区可安全释放。
 */
extern fsm_rt_t vsf_flash_disable(vsf_flash_t *flash_ptr);

/**
 \~english
 @brief Get the status of FLASH instance
 @param[in] flash_ptr: a pointer to structure @ref vsf_flash_t
 @return vsf_flash_status_t: All status of current FLASH @ref vsf_flash_status_t

 \~chinese
 @brief 获取 FLASH 实例的状态
 @param[in] flash_ptr: 指向结构体 @ref vsf_flash_t 的指针
 @return vsf_flash_status_t: 返回当前 FLASH 的所有状态 @ref vsf_flash_status_t
 */
extern vsf_flash_status_t vsf_flash_status(vsf_flash_t *flash_ptr);

/**
 \~english
 @brief Get the capabilities of FLASH instance
 @param[in] flash_ptr: a pointer to structure @ref vsf_flash_t
 @return vsf_flash_capability_t: All capabilities of current FLASH @ref vsf_flash_capability_t

 \~chinese
 @brief 获取 FLASH 实例的能力
 @param[in] flash_ptr: 指向结构体 @ref vsf_flash_t 的指针
 @return vsf_flash_capability_t: 返回当前 FLASH 的所有能力 @ref vsf_flash_capability_t
 */
extern vsf_flash_capability_t vsf_flash_capability(vsf_flash_t *flash_ptr);


/**
 \~english
 @brief Enable interrupt masks of FLASH instance
 @param[in] flash_ptr: a pointer to structure @ref vsf_flash_t
 @param[in] irq_mask: one or more value of enum @ref vsf_flash_irq_mask_t
 @return none
 @note All pending interrupts should be cleared before interrupts are enabled.

 \~chinese
 @brief 启用 FLASH 实例的中断
 @param[in] flash_ptr: 指向结构体 @ref vsf_flash_t 的指针
 @param[in] irq_mask: 一个或多个枚举 vsf_flash_irq_mask_t 的值的按位或，@ref vsf_flash_irq_mask_t
 @return 无
 @note 在中断启用之前，应该清除所有挂起的中断。
 */
extern void vsf_flash_irq_enable(vsf_flash_t *flash_ptr, vsf_flash_irq_mask_t irq_mask);

/**
 \~english
 @brief Disable interrupt masks of FLASH instance
 @param[in] flash_ptr: a pointer to structure @ref vsf_flash_t
 @param[in] irq_mask: one or more value of enum vsf_flash_irq_mask_t, @ref vsf_flash_irq_mask_t
 @return none

 \~chinese
 @brief 禁用 FLASH 实例的中断
 @param[in] flash_ptr: 指向结构体 @ref vsf_flash_t 的指针
 @param[in] irq_mask: 一个或多个枚举 vsf_flash_irq_mask_t 的值的按位或，@ref vsf_flash_irq_mask_t
 @return 无
 */
extern void vsf_flash_irq_disable(vsf_flash_t *flash_ptr, vsf_flash_irq_mask_t irq_mask);

/**
 * \~english
 * @brief Clear interrupt flags of FLASH instance and return previous state
 * @param[in] flash_ptr: a pointer to structure @ref vsf_flash_t
 * @param[in] irq_mask: one or more values of enum @ref vsf_flash_irq_mask_t to clear
 * @return vsf_flash_irq_mask_t: the interrupt mask state before clearing (0 if no flags were set)
 *
 * @note This function attempts to clear the specified interrupt flags if they are set,
 *       and returns the state of those flags before clearing. This is useful for
 *       polling operations and determining if interrupts occurred.
 *       Note that if interrupts are enabled and an interrupt handler is active,
 *       the interrupt handler may clear the interrupt flags automatically.
 *       In such cases, this function will return 0 even if interrupts occurred.
 *
 * \~chinese
 * @brief 清除 FLASH 实例的中断标志并返回之前的状态
 * @param[in] flash_ptr: 指向结构体 @ref vsf_flash_t 的指针
 * @param[in] irq_mask: 要清除的一个或多个枚举 vsf_flash_irq_mask_t 值的按位或
 * @return vsf_flash_irq_mask_t: 清除前的中断掩码状态（如果没有标志被设置则返回0）
 *
 * @note 此函数尝试清除指定的中断标志（如果它们已设置），并返回清除前这些标志的状态。
 *       这对于轮询操作和确定是否发生了中断很有用。
 *       注意：如果中断已启用且中断处理函数处于活动状态，中断处理函数可能会自动清除中断标志。
 *       在这种情况下，即使发生了中断，此函数也会返回0。
 */
extern vsf_flash_irq_mask_t vsf_flash_irq_clear(vsf_flash_t *flash_ptr, vsf_flash_irq_mask_t irq_mask);

/**
 \~english
 @brief FLASH erase one sector
 @param[in] flash_ptr: a pointer to structure @ref vsf_flash_t
 @param[in] offset_of_bytes: The address of the sector to be erased,
            needs to be an integer multiple of the smallest erasable sector size
 @return vsf_err_t: VSF_ERR_NONE if the erase request was successfully submitted, otherwise returns error code

 @note This is an asynchronous API. It only starts the erase and returns immediately;
       a VSF_ERR_NONE return means the request was accepted, NOT that the erase has
       completed. Do not access the sector until completion is signaled.
 @note Completion is signaled through the ISR callback registered in cfg.isr (see
       vsf_flash_init) via the VSF_FLASH_IRQ_MASK_ERASE interrupt.

 \~chinese
 @brief FLASH 擦除一块扇区
 @param[in] flash_ptr: 指向结构体 @ref vsf_flash_t 的指针
 @param[in] offset_of_bytes: 被擦除扇区的地址，需要是最小可擦除扇区的整数倍
 @return  如果擦除请求成功提交返回 VSF_ERR_NONE，否则返回错误码

 @note 这是一个异步 API。它仅启动擦除后立即返回；返回 VSF_ERR_NONE 只表示请求已被接受，
       并不代表擦除已经完成。在完成通知之前不要访问该扇区。
 @note 完成通过在 cfg.isr 中注册的回调（参见 vsf_flash_init）经 VSF_FLASH_IRQ_MASK_ERASE 中断通知。
 */
extern vsf_err_t vsf_flash_erase_one_sector(vsf_flash_t *flash_ptr,
                                            vsf_flash_size_t offset_of_bytes);

/**
 \~english
 @brief Flash erase a continuous range
 @param[in] flash_ptr: a pointer to structure @ref vsf_flash_t
 @param[in] offset_of_bytes: The address of the sector to be erased,
            needs to be an integer multiple of the smallest erasable sector size
 @param[in] size_of_bytes: Size in bytes to erase, needs to be an integer multiple of the
            smallest erasable sector size
 @return vsf_err_t: VSF_ERR_NONE if the erase request was successfully submitted, or a negative error code

 @note This is an asynchronous API. It only starts the erase and returns immediately;
       a VSF_ERR_NONE return means the request was accepted, NOT that the erase has
       completed. Do not access the range until completion is signaled.
 @note Completion is signaled through the ISR callback registered in cfg.isr (see
       vsf_flash_init) via the VSF_FLASH_IRQ_MASK_ERASE interrupt.

 \~chinese
 @brief flash 擦除连续区域
 @param[in] flash_ptr: 指向结构体 @ref vsf_flash_t 的指针
 @param[in] offset_of_bytes: 被擦除扇区的地址，需要是最小可擦除扇区大小的整数倍
 @param[in] size_of_bytes: 被擦除区域的大小，需要是最小可擦除扇区大小的整数倍
 @return  如果擦除请求成功提交返回 VSF_ERR_NONE，否则返回负数

 @note 这是一个异步 API。它仅启动擦除后立即返回；返回 VSF_ERR_NONE 只表示请求已被接受，
       并不代表擦除已经完成。在完成通知之前不要访问该区域。
 @note 完成通过在 cfg.isr 中注册的回调（参见 vsf_flash_init）经 VSF_FLASH_IRQ_MASK_ERASE 中断通知。
 */
extern vsf_err_t vsf_flash_erase_multi_sector(vsf_flash_t *flash_ptr,
                                              vsf_flash_size_t offset_of_bytes,
                                              vsf_flash_size_t size_of_bytes);

/**
 \~english
 @brief Flash chip erase
 @param[in] flash_ptr: a pointer to structure @ref vsf_flash_t
 @return vsf_err_t: VSF_ERR_NONE if the chip-erase request was successfully submitted, or a negative error code

 @note This is an asynchronous API. It only starts the erase and returns immediately;
       a VSF_ERR_NONE return means the request was accepted, NOT that the erase has
       completed.
 @note Completion is signaled through the ISR callback registered in cfg.isr (see
       vsf_flash_init) via the VSF_FLASH_IRQ_MASK_ERASE interrupt.

 \~chinese
 @brief flash 整片擦除
 @param[in] flash_ptr: 指向结构体 @ref vsf_flash_t 的指针
 @return  如果整片擦除请求成功提交返回 VSF_ERR_NONE，否则返回负数

 @note 这是一个异步 API。它仅启动擦除后立即返回；返回 VSF_ERR_NONE 只表示请求已被接受，
       并不代表擦除已经完成。
 @note 完成通过在 cfg.isr 中注册的回调（参见 vsf_flash_init）经 VSF_FLASH_IRQ_MASK_ERASE 中断通知。
 */
extern vsf_err_t vsf_flash_erase_all(vsf_flash_t *flash_ptr);


/**
 \~english
 @brief Flash write one sector
 @param[in] flash_ptr: a pointer to structure @ref vsf_flash_t
 @param[in] offset_of_bytes: Address of the sector to be written,
                some flash requires an integer multiple of the smallest writable sector size
 @param[in] buffer: pointer to the source data to be written to flash
 @param[in] size_of_bytes: size in bytes to write
 @return vsf_err_t: VSF_ERR_NONE if the write request was successfully submitted, or a negative error code

 @note This is an asynchronous API. It only starts the write and returns immediately;
       a VSF_ERR_NONE return means the request was accepted, NOT that the write has
       completed.
 @note Completion is signaled through the ISR callback registered in cfg.isr (see
       vsf_flash_init) via the VSF_FLASH_IRQ_MASK_WRITE interrupt.
 @note buffer must remain valid and unmodified until completion is signaled.

 \~chinese
 @brief flash 写一个扇区
 @param[in] flash_ptr: 指向结构体 @ref vsf_flash_t 的指针
 @param[in] offset_of_bytes: 被写入扇区的地址, 部分 flash 需要是最小可写入扇区大小的整数倍
 @param[in] buffer: 指向要写入 flash 的源数据的指针
 @param[in] size_of_bytes: 要写入的字节数
 @return  如果写入请求成功提交返回 VSF_ERR_NONE，否则返回负数

 @note 这是一个异步 API。它仅启动写入后立即返回；返回 VSF_ERR_NONE 只表示请求已被接受，
       并不代表写入已经完成。
 @note 完成通过在 cfg.isr 中注册的回调（参见 vsf_flash_init）经 VSF_FLASH_IRQ_MASK_WRITE 中断通知。
 @note buffer 在完成通知之前必须保持有效且不被修改。
 */
extern vsf_err_t vsf_flash_write_one_sector(vsf_flash_t *flash_ptr,
                                            vsf_flash_size_t offset_of_bytes,
                                            uint8_t* buffer,
                                            vsf_flash_size_t size_of_bytes);

/**
 \~english
 @brief Flash write multi sector
 @param[in] flash_ptr: a pointer to structure @ref vsf_flash_t
 @param[in] offset_of_bytes: Address of the sector to be written,
                some flash requires an integer multiple of the smallest writable sector size
 @param[in] buffer: pointer to the source data to be written to flash
 @param[in] size_of_bytes: size of data to write
 @return vsf_err_t: VSF_ERR_NONE if the write request was successfully submitted, or a negative error code

 @note This is an asynchronous API. It only starts the write and returns immediately;
       a VSF_ERR_NONE return means the request was accepted, NOT that the write has
       completed.
 @note Completion is signaled through the ISR callback registered in cfg.isr (see
       vsf_flash_init) via the VSF_FLASH_IRQ_MASK_WRITE interrupt.
 @note buffer must remain valid and unmodified until completion is signaled.

 \~chinese
 @brief flash 写多个扇区
 @param[in] flash_ptr: 指向结构体 @ref vsf_flash_t 的指针
 @param[in] offset_of_bytes: 被写入扇区的地址, 部分 flash 需要是最小可擦除扇区大小的整数倍
 @param[in] buffer: 指向要写入 flash 的源数据的指针
 @param[in] size_of_bytes: 被写入扇区的长度，部分 flash 需要是最小可擦除扇区大小的整数倍
 @return  如果写入请求成功提交返回 VSF_ERR_NONE，否则返回负数

 @note 这是一个异步 API。它仅启动写入后立即返回；返回 VSF_ERR_NONE 只表示请求已被接受，
       并不代表写入已经完成。
 @note 完成通过在 cfg.isr 中注册的回调（参见 vsf_flash_init）经 VSF_FLASH_IRQ_MASK_WRITE 中断通知。
 @note buffer 在完成通知之前必须保持有效且不被修改。
 */
extern vsf_err_t vsf_flash_write_multi_sector(vsf_flash_t *flash_ptr,
                                              vsf_flash_size_t offset_of_bytes,
                                              uint8_t* buffer,
                                              vsf_flash_size_t size_of_bytes);

/**
 \~english
 @brief flash read one sector
 @param[in] flash_ptr: a pointer to structure @ref vsf_flash_t
 @param[in] offset_of_bytes: Address of the sector to be read,
                some flash requires an integer multiple of the smallest readable sector size
 @param[out] buffer: pointer to the buffer that receives the data read from flash
 @param[in] size_of_bytes: size in bytes to read
 @return vsf_err_t: VSF_ERR_NONE if the read request was successfully submitted, or a negative error code

 @note This is an asynchronous API. It only starts the read and returns immediately;
       a VSF_ERR_NONE return means the request was accepted, NOT that the read has
       completed. Do not read buffer until completion is signaled.
 @note Completion is signaled through the ISR callback registered in cfg.isr (see
       vsf_flash_init) via the VSF_FLASH_IRQ_MASK_READ interrupt. The data is written
       into buffer asynchronously by the driver.
 @note buffer must remain valid until completion is signaled.

 \~chinese
 @brief flash 读一个扇区
 @param[in] flash_ptr: 指向结构体 @ref vsf_flash_t 的指针
 @param[in] offset_of_bytes: 被读入扇区的地址, 部分 flash 需要是最小可读入扇区大小的整数倍
 @param[out] buffer: 用于接收从 flash 读出数据的缓冲区指针
 @param[in] size_of_bytes: 要读取的字节数
 @return  如果读取请求成功提交返回 VSF_ERR_NONE , 否则返回负数。

 @note 这是一个异步 API。它仅启动读取后立即返回；返回 VSF_ERR_NONE 只表示请求已被接受，
       并不代表读取已经完成。在完成通知之前不要读取 buffer。
 @note 完成通过在 cfg.isr 中注册的回调（参见 vsf_flash_init）经 VSF_FLASH_IRQ_MASK_READ 中断通知。
       数据由驱动异步写入 buffer。
 @note buffer 在完成通知之前必须保持有效。
 */
extern vsf_err_t vsf_flash_read_one_sector(vsf_flash_t *flash_ptr,
                                           vsf_flash_size_t offset_of_bytes,
                                           uint8_t* buffer,
                                           vsf_flash_size_t size_of_bytes);

/**
 \~english
 @brief flash read multi sector
 @param[in] flash_ptr: a pointer to structure @ref vsf_flash_t
 @param[in] offset_of_bytes: Address of the sector to be read,
                some flash requires an integer multiple of the smallest readable sector size
 @param[out] buffer: pointer to the buffer that receives the data read from flash
 @param[in] size_of_bytes: size in bytes to read
 @return vsf_err_t: VSF_ERR_NONE if the read request was successfully submitted, or a negative error code

 @note This is an asynchronous API. It only starts the read and returns immediately;
       a VSF_ERR_NONE return means the request was accepted, NOT that the read has
       completed. Do not read buffer until completion is signaled.
 @note Completion is signaled through the ISR callback registered in cfg.isr (see
       vsf_flash_init) via the VSF_FLASH_IRQ_MASK_READ interrupt. The data is written
       into buffer asynchronously by the driver.
 @note buffer must remain valid until completion is signaled.

 \~chinese
 @brief flash 读多个扇区
 @param[in] flash_ptr: 指向结构体 @ref vsf_flash_t 的指针
 @param[in] offset_of_bytes: 被读入扇区的地址, 部分 flash 需要是最小可读入扇区大小的整数倍
 @param[out] buffer: 用于接收从 flash 读出数据的缓冲区指针
 @param[in] size_of_bytes: 要读取的字节数
 @return  如果读取请求成功提交返回 VSF_ERR_NONE , 否则返回负数。

 @note 这是一个异步 API。它仅启动读取后立即返回；返回 VSF_ERR_NONE 只表示请求已被接受，
       并不代表读取已经完成。在完成通知之前不要读取 buffer。
 @note 完成通过在 cfg.isr 中注册的回调（参见 vsf_flash_init）经 VSF_FLASH_IRQ_MASK_READ 中断通知。
       数据由驱动异步写入 buffer。
 @note buffer 在完成通知之前必须保持有效。
 */
extern vsf_err_t vsf_flash_read_multi_sector(vsf_flash_t *flash_ptr,
                                             vsf_flash_size_t offset_of_bytes,
                                             uint8_t* buffer,
                                             vsf_flash_size_t size_of_bytes);

/**
 * \~english
 * @brief Execute a control command on the Flash instance
 * @param[in,out] flash_ptr: Pointer to Flash instance structure @ref vsf_flash_t
 * @param[in] ctrl: Control command from @ref vsf_flash_ctrl_t enumeration
 * @param[in] param: Command-specific parameter (can be NULL depending on command)
 * @return vsf_err_t: VSF_ERR_NONE if command executed successfully,
 *                    VSF_ERR_NOT_SUPPORT if command is not supported,
 *                    other error codes defined by vsf_err_t for specific failures
 * @note Available commands and their parameters are hardware-dependent
 * @note Some commands may not be supported on all hardware platforms
 * \~chinese
 * @brief 对 Flash 实例执行控制命令
 * @param[in,out] flash_ptr: 指向 Flash 实例结构体 @ref vsf_flash_t 的指针
 * @param[in] ctrl: 控制命令，取值来自 @ref vsf_flash_ctrl_t 枚举
 * @param[in] param: 命令专用参数（根据命令类型可为 NULL）
 * @return vsf_err_t: 命令执行成功返回 VSF_ERR_NONE，
 *                    命令不支持返回 VSF_ERR_NOT_SUPPORT，
 *                    其他特定失败返回 vsf_err_t 定义的错误码
 * @note 可用命令及其参数依赖于具体硬件
 * @note 某些命令可能并非所有硬件平台都支持
 */
extern vsf_err_t vsf_flash_ctrl(vsf_flash_t *flash_ptr, vsf_flash_ctrl_t ctrl, void *param);

/*============================ MACROFIED FUNCTIONS ===========================*/

/// @cond
#if VSF_FLASH_CFG_FUNCTION_RENAME == ENABLED
#   define __vsf_flash_t                              VSF_MCONNECT(VSF_FLASH_CFG_PREFIX, _flash_t)
#   define vsf_flash_init(__FLASH, ...)               VSF_MCONNECT(VSF_FLASH_CFG_PREFIX, _flash_init)               ((__vsf_flash_t *)(__FLASH), ##__VA_ARGS__)
#   define vsf_flash_fini(__FLASH)                    VSF_MCONNECT(VSF_FLASH_CFG_PREFIX, _flash_fini)               ((__vsf_flash_t *)(__FLASH))
#   define vsf_flash_get_configuration(__FLASH, ...)  VSF_MCONNECT(VSF_FLASH_CFG_PREFIX, _flash_get_configuration)  ((__vsf_flash_t *)(__FLASH), ##__VA_ARGS__)
#   define vsf_flash_enable(__FLASH)                  VSF_MCONNECT(VSF_FLASH_CFG_PREFIX, _flash_enable)             ((__vsf_flash_t *)(__FLASH))
#   define vsf_flash_disable(__FLASH)                 VSF_MCONNECT(VSF_FLASH_CFG_PREFIX, _flash_disable)            ((__vsf_flash_t *)(__FLASH))
#   define vsf_flash_capability(__FLASH)              VSF_MCONNECT(VSF_FLASH_CFG_PREFIX, _flash_capability)         ((__vsf_flash_t *)(__FLASH))
#   define vsf_flash_status(__FLASH)                  VSF_MCONNECT(VSF_FLASH_CFG_PREFIX, _flash_status)             ((__vsf_flash_t *)(__FLASH))
#   define vsf_flash_irq_enable(__FLASH, ...)         VSF_MCONNECT(VSF_FLASH_CFG_PREFIX, _flash_irq_enable)         ((__vsf_flash_t *)(__FLASH), ##__VA_ARGS__)
#   define vsf_flash_irq_disable(__FLASH, ...)        VSF_MCONNECT(VSF_FLASH_CFG_PREFIX, _flash_irq_disable)        ((__vsf_flash_t *)(__FLASH), ##__VA_ARGS__)
#   define vsf_flash_irq_clear(__FLASH, ...)          VSF_MCONNECT(VSF_FLASH_CFG_PREFIX, _flash_irq_clear)           ((__vsf_flash_t *)(__FLASH), ##__VA_ARGS__)
#   define vsf_flash_erase_one_sector(__FLASH, ...)   VSF_MCONNECT(VSF_FLASH_CFG_PREFIX, _flash_erase_one_sector)   ((__vsf_flash_t *)(__FLASH), ##__VA_ARGS__)
#   define vsf_flash_erase_multi_sector(__FLASH, ...) VSF_MCONNECT(VSF_FLASH_CFG_PREFIX, _flash_erase_multi_sector) ((__vsf_flash_t *)(__FLASH), ##__VA_ARGS__)
#   define vsf_flash_erase(__FLASH, ...)              VSF_MCONNECT(VSF_FLASH_CFG_PREFIX, _flash_erase_multi_sector) ((__vsf_flash_t *)(__FLASH), ##__VA_ARGS__)
#   define vsf_flash_erase_all(__FLASH, ...)          VSF_MCONNECT(VSF_FLASH_CFG_PREFIX, _flash_erase_all)          ((__vsf_flash_t *)(__FLASH), ##__VA_ARGS__)
#   define vsf_flash_write_one_sector(__FLASH, ...)   VSF_MCONNECT(VSF_FLASH_CFG_PREFIX, _flash_write_one_sector)   ((__vsf_flash_t *)(__FLASH), ##__VA_ARGS__)
#   define vsf_flash_write_multi_sector(__FLASH, ...) VSF_MCONNECT(VSF_FLASH_CFG_PREFIX, _flash_write_multi_sector) ((__vsf_flash_t *)(__FLASH), ##__VA_ARGS__)
#   define vsf_flash_write(__FLASH, ...)              VSF_MCONNECT(VSF_FLASH_CFG_PREFIX, _flash_write_multi_sector) ((__vsf_flash_t *)(__FLASH), ##__VA_ARGS__)
#   define vsf_flash_read_one_sector(__FLASH, ...)    VSF_MCONNECT(VSF_FLASH_CFG_PREFIX, _flash_read_one_sector)    ((__vsf_flash_t *)(__FLASH), ##__VA_ARGS__)
#   define vsf_flash_read_multi_sector(__FLASH, ...)  VSF_MCONNECT(VSF_FLASH_CFG_PREFIX, _flash_read_multi_sector)  ((__vsf_flash_t *)(__FLASH), ##__VA_ARGS__)
#   define vsf_flash_read(__FLASH, ...)               VSF_MCONNECT(VSF_FLASH_CFG_PREFIX, _flash_read_multi_sector)  ((__vsf_flash_t *)(__FLASH), ##__VA_ARGS__)
#   define vsf_flash_ctrl(__FLASH, ...)               VSF_MCONNECT(VSF_FLASH_CFG_PREFIX, _flash_ctrl)               ((__vsf_flash_t *)(__FLASH), ##__VA_ARGS__)
#endif
/// @endcond

#ifdef __cplusplus
}
#endif

#endif  /*__VSF_TEMPLATE_FLASH_H__*/
