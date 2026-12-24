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

#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

/*============================ INCLUDES ======================================*/
/*============================ MACROS ========================================*/

#ifdef __WIN__
#   ifndef VSF_ARCH_CFG_FIBER_CPU
#       define VSF_ARCH_CFG_FIBER_CPU                   ENABLED
#   endif
#   define VSF_ARCH_CFG_LOW_LANTECY                     ENABLED
#   define VSF_ARCH_PRI_NUM                             64
#   define VSF_ARCH_SWI_NUM                             32
#   define VSF_OS_CFG_PRIORITY_NUM                      3
#else
#   define VSF_ARCH_CFG_THREAD_NUM                      16
#   define VSF_ARCH_CFG_IRQ_REQUEST_NUM                 32
#   define VSF_ARCH_PRI_NUM                             1
#   define VSF_ARCH_SWI_NUM                             0
#   define VSF_OS_CFG_PRIORITY_NUM                      1
#endif

#define VSF_USE_KERNEL                                  ENABLED
#define VSF_KERNEL_CFG_NON_STANDALONE                   ENABLED
#define VSF_OS_CFG_MAIN_MODE                            VSF_OS_CFG_MAIN_MODE_NONE
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE                     ENABLED
#define VSF_OS_CFG_EVTQ_POOL_SIZE                       256
#define VSF_KERNEL_CFG_ALLOW_KERNEL_BEING_PREEMPTED     ENABLED
#define VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY         ENABLED
#define VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE              ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER                ENABLED
#define VSF_KERNEL_CFG_CALLBACK_TIMER                   ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL             ENABLED
#define VSF_OS_CFG_EDA_FRAME_POOL_SIZE                  16
#define VSF_OS_CFG_EDA_FRAME_POOL_EXTRA_SIZE            64
#define VSF_KERNEL_CFG_SUPPORT_SYNC                     ENABLED
#define VSF_SYNC_CFG_SUPPORT_ISR                        ENABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD                   DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TASK                 ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_PT                   ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_FSM                  ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE         DISABLED
#define VSF_KERNEL_CFG_TRACE                            DISABLED
#define VSF_KERNEL_USE_SIMPLE_SHELL                     ENABLED

#define VSF_USE_HEAP                                    DISABLED
#define VSF_USE_TRACE                                   DISABLED
#define VSF_USE_POOL                                    ENABLED
#define VSF_USE_LINUX                                   DISABLED
#define VSF_USE_SIMPLE_STREAM                           DISABLED
#define VSF_USE_FIFO                                    DISABLED

#define VSF_USE_INPUT                                   ENABLED
#define VSF_INPUT_CFG_REGISTRATION_MECHANISM            ENABLED

#define VSF_USE_MSG_TREE                                ENABLED
#define VSF_MSG_TREE_CFG_SUPPORT_NAME_STRING            DISABLED
#define VSF_MSG_TREE_CFG_SUPPORT_DUAL_LIST              ENABLED

#define VSF_USE_UI                                      ENABLED
#define VSF_USE_TINY_GUI                                ENABLED
#define VSF_DISP_USE_FB                                 ENABLED
#define VSF_HAL_USE_FB                                  DISABLED

#define VSF_TGUI_HOR_MAX                                240
#define VSF_TGUI_VER_MAX                                160
#define VSF_TGUI_CFG_RENDERING_TEMPLATE_SEL             VSF_TGUI_V_TEMPLATE_SIMPLE_VIEW
#define VSF_TGUI_CFG_COLOR_MODE                         VSF_TGUI_COLOR_ARGB_8888
#define VSF_TGUI_CFG_DISP_COLOR                         VSF_TGUI_COLOR_ARGB_8888
#define VSF_TGUI_CFG_REFRESH_SCHEME                     VSF_TGUI_REFRESH_SCHEME_PRE_ORDER_TRAVERSAL
#define VSF_TGUI_CFG_SUPPORT_DIRTY_REGION               ENABLED
#define VSF_TGUI_CFG_SUPPORT_TRANSPARENT_CONTROL        DISABLED
#define VSF_TGUI_CFG_SUPPORT_MOUSE_LIKE_EVENTS          ENABLED
#define VSF_TGUI_CFG_SUPPORT_MOUSE_MOVE_HANDLING        ENABLED
#define VSF_TGUI_CFG_SUPPORT_KEY_EVENTS                 ENABLED
#define VSF_TGUI_KEY_OK                                 0x0028u
#define VSF_TGUI_KEY_CANCEL                             0x0029u
#define VSF_TGUI_KEY_RIGHT                              0x004Fu
#define VSF_TGUI_KEY_LEFT                               0x0050u
#define VSF_TGUI_KEY_DOWN                               0x0051u
#define VSF_TGUI_KEY_UP                                 0x0052u
#define VSF_TGUI_CFG_SUPPORT_TIMER                      ENABLED
#define VSF_TGUI_CFG_SUPPORT_TEXT_LIST                  ENABLED
#define VSF_TGUI_CFG_SUPPORT_LIST                       ENABLED
#define VSF_TGUI_CFG_FONT_USE_FREETYPE                  DISABLED
#define VSF_TGUI_CFG_FONT_USE_LVGL                      DISABLED
#define VSF_TGUI_FONTS                                  TGUI_FONT_DEF(VSF_TGUI_FONT_SYS_8X8, 8)
#define VSF_TGUI_CFG_SV_DRAW_IMMEDIATELY                DISABLED
#define VSF_TGUI_CFG_SV_DRAW_DOUBLE_BUFFER              ENABLED
#define VSF_TGUI_CFG_SV_REFRESH_RATE                    DISABLED
#define VSF_TGUI_CFG_V_SUPPORT_CORNER_TILE              ENABLED
#define VSF_TGUI_CFG_DYNAMIC                            DISABLED
#define VSF_TGUI_CFG_SUPPORT_NAME_STRING                DISABLED
#define VSF_TGUI_CFG_SUPPORT_CONSTRUCTOR_SCHEME         ENABLED
#define VSF_TGUI_CFG_SUPPORT_DESTRUCTOR_SCHEME          ENABLED
#define VSF_TGUI_CFG_SHOW_LOG                           DISABLED
#define VSF_TGUI_LOG(...)

#define VSF_USE_TEST                                    ENABLED
#define VSF_TEST_CFG_PORT_STDIO                         ENABLED
#define VSF_TEST_CFG_EMIT_MARKERS                       DISABLED

#define VSF_HAL_USE_GPIO                                DISABLED
#define VSF_HAL_USE_USART                               DISABLED
#define VSF_HAL_USE_SPI                                 DISABLED
#define VSF_HAL_USE_I2C                                 DISABLED
#define VSF_HAL_USE_ADC                                 DISABLED
#define VSF_HAL_USE_FLASH                               DISABLED
#define VSF_HAL_USE_USBH                                DISABLED
#define VSF_HAL_USE_USBD                                DISABLED

/*============================ MACROFIED FUNCTIONS ===========================*/

#define VSF_ASSERT(...)                                                         \
    do {                                                                        \
        if (!(__VA_ARGS__)) {                                                   \
            tgui_sys_assert_fail(#__VA_ARGS__, __FILE__, __LINE__);             \
        }                                                                       \
    } while (0)

#define VSF_KERNEL_ASSERT(...)                          VSF_ASSERT(__VA_ARGS__)
#define VSF_UI_ASSERT(...)                              VSF_ASSERT(__VA_ARGS__)
#define VSF_TGUI_ASSERT(...)                            VSF_ASSERT(__VA_ARGS__)
#define VSF_INPUT_ASSERT(...)                           VSF_ASSERT(__VA_ARGS__)
#define VSF_COMPONENT_ASSERT(...)                       VSF_ASSERT(__VA_ARGS__)

/*============================ PROTOTYPES ====================================*/

#if defined(__clang__) || defined(__GNUC__)
__attribute__((noreturn))
#elif defined(_MSC_VER)
__declspec(noreturn)
#endif
extern void tgui_sys_assert_fail(const char *expr, const char *file, int line);

#endif /* __VSF_USR_CFG_H__ */
