#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <stdint.h>

extern void tgui_sv_nc_assert_fail(const char *expr, const char *file, int line);

#define VSF_ASSERT(expr)                                                        \
    do {                                                                        \
        if (!(expr)) {                                                          \
            tgui_sv_nc_assert_fail(#expr, __FILE__, __LINE__);                  \
        }                                                                       \
    } while (0)

#define VSF_UI_ASSERT(expr)                     VSF_ASSERT(expr)
#define VSF_TGUI_ASSERT(expr)                   VSF_ASSERT(expr)

#ifndef VSF_DRIVER_HEADER
#   define VSF_DRIVER_HEADER                    <stddef.h>
#endif
#define VSF_ARCH_HEADER                         "./template/template_generic.h"
typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

#define VSF_USE_KERNEL                          ENABLED
#define VSF_USE_HEAP                            DISABLED
#define VSF_USE_TRACE                           DISABLED
#define VSF_USE_FIFO                            DISABLED
#define VSF_USE_POOL                            DISABLED
#define VSF_USE_SIMPLE_STREAM                   DISABLED
#define VSF_USE_INPUT                           DISABLED

#define VSF_ARCH_PRI_NUM                        2
#define VSF_ARCH_SWI_NUM                        0
#define VSF_DEV_SWI_NUM                         2
#define VSF_OS_CFG_PRIORITY_NUM                 2
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE             ENABLED
#define VSF_SYSTIMER_CFG_IMPL_MODE              VSF_SYSTIMER_IMPL_TICK_MODE
#define VSF_KERNEL_USE_SIMPLE_SHELL             ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC             DISABLED
#define VSF_KERNEL_CFG_SUPPORT_BITMAP_EVENT     DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE        DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE      DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER        ENABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER   ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL     ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TASK         ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_PT           ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_FSM          ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE DISABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD           DISABLED
#define VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE      ENABLED
#define VSF_KERNEL_CFG_ALLOW_KERNEL_BEING_PREEMPTED ENABLED
#define VSF_KERNEL_CFG_TRACE                    DISABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE            DISABLED
#define VSF_KERNEL_CFG_NON_STANDALONE           ENABLED
#define VSF_OS_CFG_MAIN_MODE                    VSF_OS_CFG_MAIN_MODE_NONE

#define VSF_USE_MSG_TREE                        ENABLED
#define VSF_MSG_TREE_CFG_SUPPORT_NAME_STRING    DISABLED
#define VSF_MSG_TREE_CFG_SUPPORT_DUAL_LIST      ENABLED

#define VSF_USE_UI                              ENABLED
#define VSF_USE_TINY_GUI                        ENABLED
#define VSF_TGUI_HOR_MAX                        240
#define VSF_TGUI_VER_MAX                        160
#define VSF_TGUI_CFG_RENDERING_TEMPLATE_SEL     VSF_TGUI_V_TEMPLATE_SIMPLE_VIEW
#define VSF_TGUI_CFG_COLOR_MODE                 VSF_TGUI_COLOR_ARGB_8888
#define VSF_TGUI_CFG_DISP_COLOR                 VSF_TGUI_COLOR_ARGB_8888
#define VSF_TGUI_CFG_REFRESH_SCHEME             VSF_TGUI_REFRESH_SCHEME_PRE_ORDER_TRAVERSAL
#define VSF_TGUI_CFG_V_SUPPORT_CORNER_TILE      DISABLED
#define VSF_TGUI_CFG_SUPPORT_TIMER              ENABLED
#define VSF_TGUI_CFG_SUPPORT_SLIDER             ENABLED
#define VSF_TGUI_CFG_V_SUPPORT_FLUXIBLE_BACKGROUND_COLOR ENABLED
#define VSF_TGUI_SV_CFG_COLOR_HAS_ALPHA         ENABLED
#define VSF_TGUI_CFG_SUPPORT_TILE_TRANSPARENCY DISABLED
#define VSF_TGUI_CFG_SV_REFRESH_RATE            DISABLED
#define VSF_TGUI_CFG_SUPPORT_NAME_STRING        DISABLED
#define VSF_TGUI_CFG_FONT_USE_FREETYPE          ENABLED
#define VSF_TGUI_CFG_FONT_USE_LVGL              DISABLED
#define VSF_TGUI_FONTS                          TGUI_FONT_DEF(VSF_TGUI_FONT_SYS_8X8, 8)
#define VSF_TGUI_LOG(...)

#ifndef VSF_USE_TEST
#   define VSF_USE_TEST                         ENABLED
#endif
#define VSF_TEST_CFG_PORT_STDIO                 ENABLED
#define VSF_TEST_CFG_EMIT_MARKERS               DISABLED

#endif
