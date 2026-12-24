#ifndef VSF_TGUI_UNIT_CFG_H
#define VSF_TGUI_UNIT_CFG_H

#include <stdint.h>

extern void tgui_unit_assert_fail(const char *expr, const char *file, int line);

#define VSF_ASSERT(expr)                                                        \
    do {                                                                        \
        if (!(expr)) {                                                          \
            tgui_unit_assert_fail(#expr, __FILE__, __LINE__);                   \
        }                                                                       \
    } while (0)

#define VSF_UI_ASSERT(expr)                     VSF_ASSERT(expr)
#define VSF_TGUI_ASSERT(expr)                   VSF_ASSERT(expr)

#define VSF_ARCH_HEADER                         "./template/template_generic.h"
typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

#define VSF_USE_KERNEL                          ENABLED
#define VSF_USE_HEAP                            DISABLED
#define VSF_USE_TRACE                           DISABLED

#define VSF_KERNEL_USE_SIMPLE_SHELL             ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC             ENABLED
#define VSF_KERNEL_CFG_SUPPORT_BITMAP_EVENT     DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE        DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE      DISABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD           DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL     ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TASK         ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_PT           ENABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE            DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER        ENABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER   ENABLED
#define VSF_KERNEL_CFG_KERNEL_TASK_PRIORITY     1

#define VSF_SYSTIMER_CFG_IMPL_MODE              VSF_SYSTIMER_IMPL_TICK_MODE
#define VSF_ARCH_PRI_NUM                        2
#define VSF_ARCH_SWI_NUM                        0
#define VSF_DEV_SWI_NUM                         2
#define VSF_OS_CFG_PRIORITY_NUM                 2

#define VSF_USE_MSG_TREE                        ENABLED
#define VSF_MSG_TREE_CFG_SUPPORT_NAME_STRING    ENABLED
#define VSF_MSG_TREE_CFG_SUPPORT_DUAL_LIST      ENABLED

#define VSF_USE_UI                              ENABLED
#define VSF_USE_TINY_GUI                        ENABLED
#define VSF_TGUI_CFG_RENDERING_TEMPLATE_SEL     VSF_TGUI_V_TEMPLATE_EXAMPLE
#define VSF_TGUI_CFG_REFRESH_SCHEME             VSF_TGUI_REFRESH_SCHEME_PRE_ORDER_TRAVERSAL
#define VSF_TGUI_CFG_SUPPORT_DIRTY_REGION       ENABLED
#define VSF_TGUI_CFG_SUPPORT_TRANSPARENT_CONTROL ENABLED
#define VSF_TGUI_CFG_SUPPORT_MOUSE_LIKE_EVENTS  ENABLED
#define VSF_TGUI_CFG_SUPPORT_MOUSE_MOVE_HANDLING DISABLED
#define VSF_TGUI_CFG_SUPPORT_KEY_EVENTS         DISABLED
#define VSF_TGUI_CFG_SUPPORT_TIMER              ENABLED
#define VSF_TGUI_CFG_FONT_USE_FREETYPE          ENABLED
#define VSF_TGUI_CFG_DYNAMIC                    DISABLED
#define VSF_TGUI_LOG(...)
#define __vk_tgui_label_v_get_font(__p)         ((uint8_t)0)
#define VSF_TGUI_CFG_SUPPORT_NAME_STRING        ENABLED
#define VSF_TGUI_CFG_SHOW_LOG                   DISABLED
#define VSF_TGUI_CFG_SHOW_REFRESH_EVT_LOG       DISABLED
#define VSF_TGUI_CFG_SHOW_USER_INPUT_LOG        DISABLED
#define VSF_TGUI_CFG_SHOW_SYSTEM_EVT_LOG        DISABLED
#define VSF_TGUI_CFG_SHOW_ON_TIME_EVT_LOG       DISABLED
#define VSF_TGUI_CFG_SHOW_UPDATE_EVT_LOG        DISABLED
#define VSF_TGUI_CFG_SHOW_ON_LOAD_EVT_LOG       DISABLED
#define VSF_TGUI_CFG_SHOW_ON_DEPOSE_EVT_LOG     DISABLED
#define VSF_TGUI_CFG_SHOW_POINTER_EVT_LOG       DISABLED
#define VSF_TGUI_CFG_SHOW_KEY_EVT_LOG           DISABLED
#define VSF_TGUI_CFG_SHOW_GESTURE_EVT_LOG       DISABLED
#define VSF_TGUI_CFG_SHOW_CONTROL_SPECIFIC_EVT_LOG DISABLED

#define VSF_DISP_USE_FB                         DISABLED
#define VSF_USE_DISP                            DISABLED
#define VSF_HAL_USE_FB                          DISABLED

#define VSF_USE_TEST                            ENABLED
#define VSF_TEST_CFG_PORT_STDIO                 ENABLED
#define VSF_TEST_CFG_EMIT_MARKERS               DISABLED

#endif
