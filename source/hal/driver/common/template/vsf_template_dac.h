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

#ifndef __VSF_TEMPLATE_DAC_H__
#define __VSF_TEMPLATE_DAC_H__

/*============================ INCLUDES ======================================*/

#include "./vsf_template_hal_driver.h"
#include "hal/arch/vsf_arch.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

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
#ifndef VSF_DAC_CFG_MULTI_CLASS
#   define VSF_DAC_CFG_MULTI_CLASS                      ENABLED
#endif

/**
 * \~english
 * @brief Define DAC hardware mask if count is defined.
 *
 * \~chinese
 * @brief 如果定义了 DAC 硬件数量，则定义对应的掩码。
 */
#if defined(VSF_HW_DAC_COUNT) && !defined(VSF_HW_DAC_MASK)
#   define VSF_HW_DAC_MASK                              VSF_HAL_COUNT_TO_MASK(VSF_HW_DAC_COUNT)
#endif

/**
 * \~english
 * @brief Define DAC hardware count if mask is defined.
 *
 * \~chinese
 * @brief 如果定义了 DAC 硬件掩码，则定义对应的数量。
 */
#if defined(VSF_HW_DAC_MASK) && !defined(VSF_HW_DAC_COUNT)
#   define VSF_HW_DAC_COUNT                             VSF_HAL_MASK_TO_COUNT(VSF_HW_DAC_MASK)
#endif

/**
 * \~english
 * @brief We can redefine macro VSF_DAC_CFG_PREFIX to specify a prefix to call a
 *        specific driver directly in the application code.
 *
 * \~chinese
 * @brief 可以重定义宏 VSF_DAC_CFG_PREFIX，以在应用代码中直接调用特定的驱动程序。
 */
#ifndef VSF_DAC_CFG_PREFIX
#   if VSF_DAC_CFG_MULTI_CLASS == ENABLED
#       define VSF_DAC_CFG_PREFIX                       vsf
#   elif defined(VSF_HW_DAC_COUNT) && (VSF_HW_DAC_COUNT != 0)
#       define VSF_DAC_CFG_PREFIX                       vsf_hw
#   else
#       define VSF_DAC_CFG_PREFIX                       vsf
#   endif
#endif

/**
 * \~english
 * @brief Disable VSF_DAC_CFG_FUNCTION_RENAME to use the original function
 * names (e.g., vsf_dac_init()).
 *
 * \~chinese
 * @brief 禁用 VSF_DAC_CFG_FUNCTION_RENAME 以使用原始函数名
 * (例如 vsf_dac_init())。
 */
#ifndef VSF_DAC_CFG_FUNCTION_RENAME
#   define VSF_DAC_CFG_FUNCTION_RENAME                  ENABLED
#endif

/**
 * \~english
 * @brief Enable VSF_DAC_CFG_REIMPLEMENT_TYPE_IRQ_MASK to reimplement interrupt mask type @ref vsf_dac_irq_mask_t in specific hardware drivers
 *
 * \~chinese
 * @brief 在特定硬件驱动中，可启用宏 VSF_DAC_CFG_REIMPLEMENT_TYPE_IRQ_MASK 来重新定义中断掩码类型 @ref vsf_dac_irq_mask_t。
 */
#ifndef VSF_DAC_CFG_REIMPLEMENT_TYPE_IRQ_MASK
#   define VSF_DAC_CFG_REIMPLEMENT_TYPE_IRQ_MASK        DISABLED
#endif

/**
 * \~english
 * @brief Enable VSF_DAC_CFG_REIMPLEMENT_TYPE_CHANNEL_CFG to reimplement channel configuration type @ref vsf_dac_channel_cfg_t in specific hardware drivers.
 * For compatibility, do not delete members when redefining vsf_dac_channel_cfg_t
 *
 * \~chinese
 * @brief 在特定硬件驱动中，可启用宏 VSF_DAC_CFG_REIMPLEMENT_TYPE_CHANNEL_CFG 来重新定义通道配置类型 @ref vsf_dac_channel_cfg_t。
 * 为保证兼容性，重新定义vsf_dac_channel_cfg_t时不要删除成员
 */
#ifndef VSF_DAC_CFG_REIMPLEMENT_TYPE_CHANNEL_CFG
#   define VSF_DAC_CFG_REIMPLEMENT_TYPE_CHANNEL_CFG     DISABLED
#endif

/**
 * \~english
 * @brief Enable VSF_DAC_CFG_REIMPLEMENT_TYPE_CFG to reimplement DAC configuration type @ref vsf_dac_cfg_t in specific hardware drivers.
 * For compatibility, do not delete members when redefining vsf_dac_cfg_t.
 * The vsf_dac_isr_handler_t type also needs to be redefined.
 *
 * \~chinese
 * @brief 在特定硬件驱动中，可启用宏 VSF_DAC_CFG_REIMPLEMENT_TYPE_CFG 来重新定义 DAC 配置类型 @ref vsf_dac_cfg_t。
 * 为保证兼容性，重新定义vsf_dac_cfg_t时不要删除成员。
 * 同时也需要重新定义vsf_dac_isr_handler_t类型。
 */
#ifndef VSF_DAC_CFG_REIMPLEMENT_TYPE_CFG
#   define VSF_DAC_CFG_REIMPLEMENT_TYPE_CFG             DISABLED
#endif

/**
 * \~english
 * @brief Enable VSF_DAC_CFG_REIMPLEMENT_TYPE_CAPABILITY to reimplement capability type @ref vsf_dac_capability_t in specific hardware drivers.
 * For compatibility, do not delete members when redefining vsf_dac_capability_t.
 *
 * \~chinese
 * @brief 在特定硬件驱动中，可启用宏 VSF_DAC_CFG_REIMPLEMENT_TYPE_CAPABILITY 来重新定义能力类型。
 * 为保证兼容性，重新定义vsf_dac_capability_t时不要删除成员
 */
#ifndef VSF_DAC_CFG_REIMPLEMENT_TYPE_CAPABILITY
#   define VSF_DAC_CFG_REIMPLEMENT_TYPE_CAPABILITY     DISABLED
#endif

/**
 * \~english
 * @brief Enable VSF_DAC_CFG_REIMPLEMENT_TYPE_STATUS to reimplement status type @ref
 * vsf_dac_status_t in specific hardware drivers
 * \~chinese
 * @brief 在特定硬件驱动中，可启用宏 VSF_DAC_CFG_REIMPLEMENT_TYPE_STATUS
 * 来重新定义结构体 @ref vsf_dac_status_t。
 */
#ifndef VSF_DAC_CFG_REIMPLEMENT_TYPE_STATUS
#   define VSF_DAC_CFG_REIMPLEMENT_TYPE_STATUS        DISABLED
#endif

/**
 * \~english
 * @brief In specific hardware driver, we can enable macro VSF_DAC_CFG_INHERIT_HAL_CAPABILITY to inherit structure @ref vsf_peripheral_capability_t.
 * \~chinese
 * @brief 在特定硬件驱动中，可启用宏 VSF_DAC_CFG_INHERIT_HAL_CAPABILITY 来继承结构体 @ref vsf_peripheral_capability_t。
 */
#ifndef VSF_DAC_CFG_INHERIT_HAL_CAPABILITY
#   define VSF_DAC_CFG_INHERIT_HAL_CAPABILITY            ENABLED
#endif

/**
 * \~english
 * @brief Enable macro VSF_DAC_CFG_REIMPLEMENT_TYPE_CTRL in specific hardware
 * drivers to redefine enum @ref vsf_dac_ctrl_t. This allows hardware-specific
 * control commands to be added to the control enumeration.
 * \~chinese
 * @brief 在特定硬件驱动中启用宏 VSF_DAC_CFG_REIMPLEMENT_TYPE_CTRL
 * 来重新定义枚举 @ref vsf_dac_ctrl_t。这允许在控制枚举中添加特定
 * 硬件的控制命令。
 */
#ifndef VSF_DAC_CFG_REIMPLEMENT_TYPE_CTRL
#   define VSF_DAC_CFG_REIMPLEMENT_TYPE_CTRL        DISABLED
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/

/**
 * \~english
 * @brief DAC API template, used to generate DAC type, specific prefix function declarations, etc.
 * @param[in] __prefix_name The prefix used for generating DAC functions.
 *
 * \~chinese
 * @brief DAC API 模板，用于生成 DAC 类型、特定前缀的函数声明等。
 * @param[in] __prefix_name 用于生成 DAC 函数的前缀。
 */
#define VSF_DAC_APIS(__prefix_name) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, vsf_err_t,            dac, init,                 VSF_MCONNECT(__prefix_name, _t) *dac_ptr, vsf_dac_cfg_t *cfg_ptr) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, void,                 dac, fini,                 VSF_MCONNECT(__prefix_name, _t) *dac_ptr) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, vsf_err_t,            dac, get_configuration,    VSF_MCONNECT(__prefix_name, _t) *dac_ptr, vsf_dac_cfg_t *cfg_ptr) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, fsm_rt_t,             dac, enable,               VSF_MCONNECT(__prefix_name, _t) *dac_ptr) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, fsm_rt_t,             dac, disable,              VSF_MCONNECT(__prefix_name, _t) *dac_ptr) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, vsf_dac_status_t,     dac, status,               VSF_MCONNECT(__prefix_name, _t) *dac_ptr) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, vsf_dac_capability_t, dac, capability,           VSF_MCONNECT(__prefix_name, _t) *dac_ptr) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, void,                 dac, irq_enable,           VSF_MCONNECT(__prefix_name, _t) *dac_ptr, vsf_dac_irq_mask_t irq_mask) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, void,                 dac, irq_disable,          VSF_MCONNECT(__prefix_name, _t) *dac_ptr, vsf_dac_irq_mask_t irq_mask) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, vsf_dac_irq_mask_t,   dac, irq_clear,            VSF_MCONNECT(__prefix_name, _t) *dac_ptr, vsf_dac_irq_mask_t irq_mask) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, vsf_err_t,            dac, channel_request_once, VSF_MCONNECT(__prefix_name, _t) *dac_ptr, vsf_dac_channel_cfg_t *channel_cfg_ptr, uint_fast16_t value) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, vsf_err_t,            dac, channel_config,       VSF_MCONNECT(__prefix_name, _t) *dac_ptr, vsf_dac_channel_cfg_t *channel_cfgs_ptr, uint_fast8_t count) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, vsf_err_t,            dac, channel_request,      VSF_MCONNECT(__prefix_name, _t) *dac_ptr, void *buffer_ptr, uint_fast32_t count) \
    __VSF_HAL_TEMPLATE_API(__prefix_name, vsf_err_t,            dac, ctrl,                 VSF_MCONNECT(__prefix_name, _t) *dac_ptr, vsf_dac_ctrl_t ctrl, void* param)

/*============================ TYPES =========================================*/

#if VSF_DAC_CFG_REIMPLEMENT_TYPE_IRQ_MASK == DISABLED
/**
 * \~english
 * @brief Predefined VSF DAC interrupts that can be reimplemented in specific HAL drivers.
 * Even if the hardware doesn't support these features, these interrupts must be kept:
 * - VSF_DAC_IRQ_MASK_IDLE
 * - VSF_DAC_IRQ_MASK_CPL
 *
 * \~chinese
 * @brief 预定义的 VSF DAC 中断，可以在特定的 HAL 驱动中重新实现。
 * 即使硬件不支持这些中断，但是这些中断是必须实现的：
 * - VSF_DAC_IRQ_MASK_IDLE
 * - VSF_DAC_IRQ_MASK_CPL
 */
typedef enum vsf_dac_irq_mask_t {
    VSF_DAC_IRQ_MASK_IDLE = (0x01ul << 0),    //!< \~english DAC is idle \~chinese DAC 处于空闲状态
    VSF_DAC_IRQ_MASK_CPL  = (0x01ul << 1),    //!< \~english DAC transfer complete \~chinese DAC 传输完成
} vsf_dac_irq_mask_t;
#endif

enum {
    VSF_DAC_IRQ_COUNT               = 2,
    VSF_DAC_IRQ_ALL_BITS_MASK       = VSF_DAC_IRQ_MASK_IDLE | VSF_DAC_IRQ_MASK_CPL,
};

//! dac channel configuration
#if VSF_DAC_CFG_REIMPLEMENT_TYPE_CHANNEL_CFG == DISABLED
/**
 * \~english
 * @brief Configuration structure for DAC channel
 *
 * \~chinese
 * @brief DAC 通道的配置结构体
 */
typedef struct vsf_dac_channel_cfg_t {
    uint8_t channel;      //!< \~english Channel index \~chinese 通道索引
    uint8_t resolution;   //!< \~english Channel resolution \~chinese 通道分辨率
} vsf_dac_channel_cfg_t;
#endif

#if VSF_DAC_CFG_REIMPLEMENT_TYPE_CFG == DISABLED
typedef struct vsf_dac_t vsf_dac_t;

/**
 * \~english
 * @brief DAC interrupt handler function type.
 * @param[in] target_ptr User defined target pointer
 * @param[in] dac_ptr DAC instance pointer
 * @param[in] irq_mask Interrupt mask
 *
 * \~chinese
 * @brief DAC 中断处理函数类型
 * @param[in] target_ptr 用户定义的目标指针
 * @param[in] dac_ptr DAC 实例指针
 * @param[in] irq_mask 中断掩码
 */
typedef void vsf_dac_isr_handler_t(void *target_ptr, vsf_dac_t *dac_ptr, vsf_dac_irq_mask_t irq_mask);

/**
 * \~english
 * @brief DAC interrupt configuration structure
 *
 * \~chinese
 * @brief DAC 中断配置结构体
 */
typedef struct vsf_dac_isr_t {
    vsf_dac_isr_handler_t  *handler_fn;    //!< \~english Interrupt handler \~chinese 中断处理函数
    void                   *target_ptr;    //!< \~english User target pointer \~chinese 用户目标指针
    vsf_arch_prio_t         prio;          //!< \~english Interrupt priority \~chinese 中断优先级
} vsf_dac_isr_t;

/**
 * \~english
 * @brief DAC configuration structure
 *
 * \~chinese
 * @brief DAC 配置结构体
 */
typedef struct vsf_dac_cfg_t {
    vsf_dac_isr_t   isr;    //!< \~english Interrupt configuration \~chinese 中断配置
} vsf_dac_cfg_t;
#endif

#if VSF_DAC_CFG_REIMPLEMENT_TYPE_STATUS == DISABLED
/**
 * \~english
 * @brief DAC status structure that can be reimplemented in specific HAL drivers
 *
 * \~chinese
 * @brief 可在具体 HAL 驱动中重新实现的 DAC 状态结构体
 */
typedef struct vsf_dac_status_t {
    union {
        inherit(vsf_peripheral_status_t)
        struct {
            uint32_t is_busy : 1;    //!< \~english DAC is busy \~chinese DAC 处于忙状态
        };
    };
} vsf_dac_status_t;
#endif

#if VSF_DAC_CFG_REIMPLEMENT_TYPE_CAPABILITY == DISABLED
/**
 * \~english
 * @brief DAC capability structure that can be reimplemented in specific HAL drivers
 *
 * \~chinese
 * @brief 可在具体 HAL 驱动中重新实现的 DAC 能力结构体
 */
typedef struct vsf_dac_capability_t {
#if VSF_DAC_CFG_INHERIT_HAL_CAPABILITY == ENABLED
    inherit(vsf_peripheral_capability_t)
#endif
    vsf_dac_irq_mask_t irq_mask;           //!< \~english Supported interrupts \~chinese 支持的中断
    uint8_t max_resolution_bits;           //!< \~english Maximum resolution bits \~chinese 最大分辨率位数
    uint8_t min_resolution_bits;           //!< \~english Minimum resolution bits \~chinese 最小分辨率位数
    uint8_t channel_count;                 //!< \~english Number of channels \~chinese 通道数量
} vsf_dac_capability_t;
#endif

#if VSF_DAC_CFG_REIMPLEMENT_TYPE_CTRL == DISABLED
/**
 * \~english
 * @brief DAC control commands for hardware-specific operations
 * @note These commands provide additional control beyond basic DAC operations
 * \~chinese
 * @brief DAC 控制命令，用于硬件特定操作
 * @note 这些命令提供了基本 DAC 操作之外的额外控制功能
 */
typedef enum vsf_dac_ctrl_t {
    //! \~english
    //! @brief Dummy value for compilation, required when no actual control commands are defined.
    //! @note This value is needed only when using the template default enum definition
    //!       (VSF_DAC_CFG_REIMPLEMENT_TYPE_CTRL == DISABLED) and all optional control
    //!       commands are commented out. It ensures the enum has at least one member
    //!       to avoid compilation errors with some C compilers that don't allow empty enums.
    //! @note If you enable any control commands below (uncomment them), or if you
    //!       redefine the enum in a specific hardware driver (VSF_DAC_CFG_REIMPLEMENT_TYPE_CTRL == ENABLED),
    //!       you can remove this DUMMY value as long as at least one actual command is defined.
    //! \~chinese
    //! @brief 编译占位值，当没有定义实际控制命令时需要。
    //! @note 此值仅在以下情况需要：使用模板默认枚举定义
    //!       (VSF_DAC_CFG_REIMPLEMENT_TYPE_CTRL == DISABLED) 且所有可选控制命令都被注释掉时。
    //!       它确保枚举至少有一个成员，以避免某些不允许空枚举的 C 编译器报错。
    //! @note 如果启用了以下任何控制命令（取消注释），或者在特定硬件驱动中重新定义了枚举
    //!       (VSF_DAC_CFG_REIMPLEMENT_TYPE_CTRL == ENABLED)，只要定义了至少一个实际命令，
    //!       就可以删除此 DUMMY 值。
    __VSF_DAC_CTRL_DUMMY = 0,
} vsf_dac_ctrl_t;
#endif

typedef struct vsf_dac_op_t {
/// @cond
#undef  __VSF_HAL_TEMPLATE_API
#define __VSF_HAL_TEMPLATE_API VSF_HAL_TEMPLATE_API_FP
/// @endcond

    VSF_DAC_APIS(vsf_dac)
} vsf_dac_op_t;

#if VSF_DAC_CFG_MULTI_CLASS == ENABLED
struct vsf_dac_t  {
    const vsf_dac_op_t * op;
};
#endif

/*============================ PROTOTYPES ====================================*/

/**
 \~english
 @brief Initialize a DAC instance
 @param[in] dac_ptr: a pointer to structure @ref vsf_dac_t
 @param[in] cfg_ptr: a pointer to structure @ref vsf_dac_cfg_t
 @return vsf_err_t: VSF_ERR_NONE if the initialization was successful, otherwise returns error code

 @note It is not necessary to call vsf_dac_fini() to deinitialize.
      vsf_dac_init() should be called before any other DAC API except vsf_dac_capability().

 \~chinese
 @brief 初始化一个 DAC 实例
 @param[in] dac_ptr: 指向结构体 @ref vsf_dac_t 的指针
 @param[in] cfg_ptr: 指向结构体 @ref vsf_dac_cfg_t 的指针
 @return vsf_err_t: 如果初始化成功返回 VSF_ERR_NONE，否则返回错误码

 @note 初始化失败后不需要调用 vsf_dac_fini() 进行反初始化。
       vsf_dac_init() 应该在除 vsf_dac_capability() 之外的其他 DAC API 之前调用。
 */
extern vsf_err_t vsf_dac_init(vsf_dac_t *dac_ptr, vsf_dac_cfg_t *cfg_ptr);

/**
 \~english
 @brief Finalize a DAC instance
 @param[in] dac_ptr: a pointer to structure @ref vsf_dac_t
 @return none

 \~chinese
 @brief 终止一个 DAC 实例
 @param[in] dac_ptr: 指向结构体 @ref vsf_dac_t 的指针
 @return 无
 */
extern void vsf_dac_fini(vsf_dac_t *dac_ptr);

/**
 * \~english
 * @brief Get current configuration of a DAC instance
 * @param[in] dac_ptr Pointer to DAC instance
 * @param[out] cfg_ptr Pointer to DAC configuration structure to store current settings
 * @return vsf_err_t VSF_ERR_NONE if successful, otherwise an error code
 *
 * @note This function retrieves the current configuration of the DAC instance
 *
 * \~chinese
 * @brief 获取 DAC 实例的当前配置
 * @param[in] dac_ptr DAC 实例指针
 * @param[out] cfg_ptr 用于存储当前设置的 DAC 配置结构体指针
 * @return vsf_err_t 成功返回 VSF_ERR_NONE，否则返回错误码
 *
 * @note 此函数获取 DAC 实例的当前配置
 */
extern vsf_err_t vsf_dac_get_configuration(vsf_dac_t *dac_ptr, vsf_dac_cfg_t *cfg_ptr);

/**
 \~english
 @brief Enable a DAC instance
 @param[in] dac_ptr: a pointer to structure @ref vsf_dac_t
 @return fsm_rt_t: fsm_rt_cpl if DAC was enabled, fsm_rt_on_going if DAC is still enabling

 \~chinese
 @brief 启用一个 DAC 实例
 @param[in] dac_ptr: 指向结构体 @ref vsf_dac_t 的指针
 @return fsm_rt_t: 如果 DAC 实例已启用返回 fsm_rt_cpl，如果 DAC 实例正在启用过程中返回 fsm_rt_on_going
 */
extern fsm_rt_t vsf_dac_enable(vsf_dac_t *dac_ptr);

/**
 \~english
 @brief Disable a DAC instance
 @param[in] dac_ptr: a pointer to structure @ref vsf_dac_t
 @return fsm_rt_t: fsm_rt_cpl if DAC was disabled, fsm_rt_on_going if DAC is still disabling

 \~chinese
 @brief 禁用一个 DAC 实例
 @param[in] dac_ptr: 指向结构体 @ref vsf_dac_t 的指针
 @return fsm_rt_t: 如果 DAC 实例已禁用返回 fsm_rt_cpl，如果 DAC 实例正在禁用过程中返回 fsm_rt_on_going
 * @note 允许在传输进行中调用；返回 fsm_rt_on_going 时需继续调用直至返回 fsm_rt_cpl。
 *       返回 fsm_rt_cpl 后，在途传输已中止且不触发完成回调，缓冲区可安全释放。
 */
extern fsm_rt_t vsf_dac_disable(vsf_dac_t *dac_ptr);

/**
 \~english
 @brief Enable interrupt masks of DAC instance
 @param[in] dac_ptr: a pointer to structure @ref vsf_dac_t
 @param[in] irq_mask: one or more value of enum vsf_dac_irq_mask_t, @ref vsf_dac_irq_mask_t
 @return none
 @note All pending interrupts should be cleared before interrupts are enabled

 \~chinese
 @brief 启用 DAC 实例的中断
 @param[in] dac_ptr: 指向结构体 @ref vsf_dac_t 的指针
 @param[in] irq_mask: 一个或者多个枚举 vsf_dac_irq_mask_t 的值的按位或，@ref vsf_dac_irq_mask_t
 @return 无
 @note 在中断启用之前，应该清除所有挂起的中断
 */
extern void vsf_dac_irq_enable(vsf_dac_t *dac_ptr, vsf_dac_irq_mask_t irq_mask);

/**
 \~english
 @brief Disable interrupt masks of DAC instance
 @param[in] dac_ptr: a pointer to structure @ref vsf_dac_t
 @param[in] irq_mask: one or more value of enum vsf_dac_irq_mask_t, @ref vsf_dac_irq_mask_t
 @return none

 \~chinese
 @brief 禁用 DAC 实例的中断
 @param[in] dac_ptr: 指向结构体 @ref vsf_dac_t 的指针
 @param[in] irq_mask: 一个或者多个枚举 vsf_dac_irq_mask_t 的值的按位或，@ref vsf_dac_irq_mask_t
 @return 无
 */
extern void vsf_dac_irq_disable(vsf_dac_t *dac_ptr, vsf_dac_irq_mask_t irq_mask);

/**
 * \~english
 * @brief Clear interrupt flags of DAC instance and return previous state
 * @param[in] dac_ptr: a pointer to structure @ref vsf_dac_t
 * @param[in] irq_mask: one or more values of enum @ref vsf_dac_irq_mask_t to clear
 * @return vsf_dac_irq_mask_t: the interrupt mask state before clearing (0 if no flags were set)
 *
 * @note This function attempts to clear the specified interrupt flags if they are set,
 *       and returns the state of those flags before clearing. This is useful for
 *       polling operations and determining if interrupts occurred.
 *       Note that if interrupts are enabled and an interrupt handler is active,
 *       the interrupt handler may clear the interrupt flags automatically.
 *       In such cases, this function will return 0 even if interrupts occurred.
 *
 * \~chinese
 * @brief 清除 DAC 实例的中断标志并返回之前的状态
 * @param[in] dac_ptr: 指向结构体 @ref vsf_dac_t 的指针
 * @param[in] irq_mask: 要清除的一个或多个枚举 vsf_dac_irq_mask_t 值的按位或
 * @return vsf_dac_irq_mask_t: 清除前的中断掩码状态（如果没有标志被设置则返回0）
 *
 * @note 此函数尝试清除指定的中断标志（如果它们已设置），并返回清除前这些标志的状态。
 *       这对于轮询操作和确定是否发生了中断很有用。
 *       注意：如果中断已启用且中断处理函数处于活动状态，中断处理函数可能会自动清除中断标志。
 *       在这种情况下，即使发生了中断，此函数也会返回0。
 */
extern vsf_dac_irq_mask_t vsf_dac_irq_clear(vsf_dac_t *dac_ptr, vsf_dac_irq_mask_t irq_mask);

/**
 \~english
 @brief Get the status of DAC instance
 @param[in] dac_ptr: a pointer to structure @ref vsf_dac_t
 @return vsf_dac_status_t: All status of current DAC

 \~chinese
 @brief 获取 DAC 实例的状态
 @param[in] dac_ptr: 指向结构体 @ref vsf_dac_t 的指针
 @return vsf_dac_status_t: 返回当前 DAC 的所有状态
 */
extern vsf_dac_status_t vsf_dac_status(vsf_dac_t *dac_ptr);

/**
 \~english
 @brief Get the capability of DAC instance
 @param[in] dac_ptr: a pointer to structure @ref vsf_dac_t
 @return vsf_dac_capability_t: All capability of current DAC @ref vsf_dac_capability_t

 \~chinese
 @brief 获取 DAC 实例的能力
 @param[in] dac_ptr: 指向结构体 @ref vsf_dac_t 的指针
 @return vsf_dac_capability_t: 返回当前 DAC 的所有能力 @ref vsf_dac_capability_t
 */
extern vsf_dac_capability_t vsf_dac_capability(vsf_dac_t *dac_ptr);


/**
 \~english
 @brief DAC request convert once
 @param[in] dac_ptr: a pointer to structure @ref vsf_dac_t
 @param[in] channel_cfg_ptr: a pointer to convert channel configuration
 @param[in] value: the value to be converted (passed by value, output to the DAC)
 @return vsf_err_t: VSF_ERR_NONE if the request was successfully submitted, otherwise returns error code

 @note This is an asynchronous API. It only submits the conversion request and returns
       immediately; a VSF_ERR_NONE return means the request was accepted, NOT that the
       conversion has completed.
 @note Completion is signaled through the ISR callback registered in cfg.isr (see
       vsf_dac_init) via the VSF_DAC_IRQ_MASK_CPL interrupt.

 \~chinese
 @brief DAC 请求转换一次
 @param[in] dac_ptr: 指向结构体 @ref vsf_dac_t 的指针
 @param[in] channel_cfg_ptr: 转换通道配置的指针
 @param[in] value: 待转换的值（按值传递，输出到 DAC）
 @return vsf_err_t: 如果请求成功提交返回 VSF_ERR_NONE，否则返回错误码

 @note 这是一个异步 API。它仅提交转换请求后立即返回；返回 VSF_ERR_NONE 只表示请求已被接受，
       并不代表转换已经完成。
 @note 完成通过在 cfg.isr 中注册的回调（参见 vsf_dac_init）经 VSF_DAC_IRQ_MASK_CPL 中断通知。
 */
extern vsf_err_t vsf_dac_channel_request_once(vsf_dac_t *dac_ptr,
                                              vsf_dac_channel_cfg_t *channel_cfg_ptr,
                                              uint_fast16_t value);

/**
 \~english
 @brief DAC channel configuration
 @param[in] dac_ptr: a pointer to structure @ref vsf_dac_t
 @param[in] channel_cfgs_ptr: convert channel configuration array
 @param[in] count: the length of convert channel configuration array
 @return vsf_err_t: VSF_ERR_NONE if the configuration was successful, otherwise returns error code

 \~chinese
 @brief DAC 通道配置
 @param[in] dac_ptr: 指向结构体 @ref vsf_dac_t 的指针
 @param[in] channel_cfgs_ptr: 转换通道配置数组
 @param[in] count: 转换通道配置数组的长度
 @return vsf_err_t: 如果配置成功返回 VSF_ERR_NONE，否则返回错误码
 */
extern vsf_err_t vsf_dac_channel_config(vsf_dac_t *dac_ptr,
                                        vsf_dac_channel_cfg_t *channel_cfgs_ptr,
                                        uint_fast8_t count);

/**
 \~english
 @brief DAC channel request
 @param[in] dac_ptr: a pointer to structure @ref vsf_dac_t
 @param[in] buffer_ptr: array of channel data to be output to the DAC
 @param[in] count: the length of the convert channel data array
 @return vsf_err_t: VSF_ERR_NONE if the request was successfully submitted, otherwise returns error code

 @note This is an asynchronous API. It only submits the request and returns immediately;
       a VSF_ERR_NONE return means the request was accepted, NOT that the conversions
       have completed.
 @note Completion is signaled through the ISR callback registered in cfg.isr (see
       vsf_dac_init) via the VSF_DAC_IRQ_MASK_CPL interrupt.
 @note buffer_ptr must remain valid until the completion callback is invoked (the data
       may be fetched by DMA during the transfer) and must not be modified or reused
       before completion.

 \~chinese
 @brief DAC 通道请求
 @param[in] dac_ptr: 指向结构体 @ref vsf_dac_t 的指针
 @param[in] buffer_ptr: 要输出到 DAC 的通道数据数组
 @param[in] count: 转换通道数据数组的长度
 @return vsf_err_t: 如果请求成功提交返回 VSF_ERR_NONE，否则返回错误码

 @note 这是一个异步 API。它仅提交请求后立即返回；返回 VSF_ERR_NONE 只表示请求已被接受，
       并不代表转换已经完成。
 @note 完成通过在 cfg.isr 中注册的回调（参见 vsf_dac_init）经 VSF_DAC_IRQ_MASK_CPL 中断通知。
 @note buffer_ptr 在完成回调被调用之前必须保持有效（传输期间数据可能由 DMA 读取），
       且在完成前不可修改或复用。
 */
extern vsf_err_t vsf_dac_channel_request(vsf_dac_t *dac_ptr,
                                         void *buffer_ptr,
                                         uint_fast32_t count);

/**
 * \~english
 * @brief Calls the specified DAC command
 * @param[in] dac_ptr: a pointer to structure @ref vsf_dac_t
 * @param[in] ctrl: DAC control command @ref vsf_dac_ctrl_t
 * @param[in,out] param: the parameter of the command, its use is determined by the command
 * @return vsf_err_t: returns VSF_ERR_NONE if successful, or a negative error code
 *
 * \~chinese
 * @brief 调用指定的 DAC 命令
 * @param[in] dac_ptr: 结构体 @ref vsf_dac_t 的指针
 * @param[in] ctrl: DAC 控制命令，参考 @ref vsf_dac_ctrl_t
 * @param[in,out] param: 命令的参数，其用途由命令决定
 * @return vsf_err_t: 成功返回 VSF_ERR_NONE，否则返回负数
 */
extern vsf_err_t vsf_dac_ctrl(vsf_dac_t *dac_ptr, vsf_dac_ctrl_t ctrl, void * param);

/*============================ MACROFIED FUNCTIONS ===========================*/

/// @cond
#if VSF_DAC_CFG_FUNCTION_RENAME == ENABLED
#   define __vsf_dac_t                              VSF_MCONNECT(VSF_DAC_CFG_PREFIX, _dac_t)
#   define vsf_dac_init(__DAC, ...)                 VSF_MCONNECT(VSF_DAC_CFG_PREFIX, _dac_init)                 ((__vsf_dac_t *)(__DAC), ##__VA_ARGS__)
#   define vsf_dac_fini(__DAC)                      VSF_MCONNECT(VSF_DAC_CFG_PREFIX, _dac_fini)                 ((__vsf_dac_t *)(__DAC))
#   define vsf_dac_get_configuration(__DAC, ...)    VSF_MCONNECT(VSF_DAC_CFG_PREFIX, _dac_get_configuration)    ((__vsf_dac_t *)(__DAC), ##__VA_ARGS__)
#   define vsf_dac_enable(__DAC)                    VSF_MCONNECT(VSF_DAC_CFG_PREFIX, _dac_enable)               ((__vsf_dac_t *)(__DAC))
#   define vsf_dac_disable(__DAC)                   VSF_MCONNECT(VSF_DAC_CFG_PREFIX, _dac_disable)              ((__vsf_dac_t *)(__DAC))
#   define vsf_dac_status(__DAC)                    VSF_MCONNECT(VSF_DAC_CFG_PREFIX, _dac_status)               ((__vsf_dac_t *)(__DAC))
#   define vsf_dac_capability(__DAC)                VSF_MCONNECT(VSF_DAC_CFG_PREFIX, _dac_capability)           ((__vsf_dac_t *)(__DAC))
#   define vsf_dac_irq_enable(__DAC, ...)           VSF_MCONNECT(VSF_DAC_CFG_PREFIX, _dac_irq_enable)           ((__vsf_dac_t *)(__DAC), ##__VA_ARGS__)
#   define vsf_dac_irq_disable(__DAC, ...)          VSF_MCONNECT(VSF_DAC_CFG_PREFIX, _dac_irq_disable)          ((__vsf_dac_t *)(__DAC), ##__VA_ARGS__)
#   define vsf_dac_irq_clear(__DAC, ...)            VSF_MCONNECT(VSF_DAC_CFG_PREFIX, _dac_irq_clear)             ((__vsf_dac_t *)(__DAC), ##__VA_ARGS__)
#   define vsf_dac_channel_request_once(__DAC, ...) VSF_MCONNECT(VSF_DAC_CFG_PREFIX, _dac_channel_request_once) ((__vsf_dac_t *)(__DAC), ##__VA_ARGS__)
#   define vsf_dac_channel_config(__DAC, ...)       VSF_MCONNECT(VSF_DAC_CFG_PREFIX, _dac_channel_config)       ((__vsf_dac_t *)(__DAC), ##__VA_ARGS__)
#   define vsf_dac_channel_request(__DAC, ...)      VSF_MCONNECT(VSF_DAC_CFG_PREFIX, _dac_channel_request)      ((__vsf_dac_t *)(__DAC), ##__VA_ARGS__)
#   define vsf_dac_ctrl(__DAC, ...)                 VSF_MCONNECT(VSF_DAC_CFG_PREFIX, _dac_ctrl)                 ((__vsf_dac_t *)(__DAC), ##__VA_ARGS__)
#endif
/// @endcond

#ifdef __cplusplus
}
#endif

#endif  /*__VSF_TEMPLATE_DAC_H__*/
