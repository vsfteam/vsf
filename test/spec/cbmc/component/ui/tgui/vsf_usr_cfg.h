#ifndef VSF_TGUI_CBMC_CFG_H
#define VSF_TGUI_CBMC_CFG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define VSF_DRIVER_HEADER                       "tgui_cbmc_driver.h"
#define VSF_ARCH_HEADER                         "./template/template_generic.h"
#define VSF_SYSTIMER_CFG_IMPL_MODE              VSF_SYSTIMER_IMPL_NONE

typedef uint32_t vsf_gint_state_t;
typedef uint64_t vsf_systimer_tick_t;

#define VSF_ASSERT(c)                           __CPROVER_assert((c), #c)
#define VSF_UI_ASSERT(c)                        VSF_ASSERT(c)
#define VSF_TGUI_ASSERT(c)                      VSF_ASSERT(c)

#define VSF_USE_KERNEL                          ENABLED
#define VSF_USE_HEAP                            DISABLED
#define VSF_USE_TRACE                           DISABLED
#define VSF_USE_FIFO                            DISABLED
#define VSF_USE_POOL                            DISABLED
#define VSF_USE_SIMPLE_STREAM                   DISABLED
#define VSF_USE_INPUT                           DISABLED

#define VSF_ARCH_PRI_NUM                        1
#define VSF_ARCH_SWI_NUM                        0
#define VSF_OS_CFG_PRIORITY_NUM                 1
#define VSF_OS_CFG_ADD_EVTQ_TO_IDLE             ENABLED
#define VSF_KERNEL_CFG_SUPPORT_SYNC             DISABLED
#define VSF_KERNEL_CFG_SUPPORT_BITMAP_EVENT     DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EDA_QUEUE        DISABLED
#define VSF_KERNEL_CFG_SUPPORT_SLIST_QUEUE      DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER        ENABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER   ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL     DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TASK         ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_PT           ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE DISABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD           DISABLED
#define VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY DISABLED
#define VSF_KERNEL_CFG_SUPPORT_EVT_MESSAGE      ENABLED
#define VSF_KERNEL_CFG_TRACE                    DISABLED
#define VSF_KERNEL_CFG_EDA_CPU_USAGE            DISABLED
#define VSF_KERNEL_USE_SIMPLE_SHELL             DISABLED

#define VSF_USE_MSG_TREE                        ENABLED
#define VSF_MSG_TREE_CFG_SUPPORT_NAME_STRING    DISABLED
#define VSF_MSG_TREE_CFG_SUPPORT_DUAL_LIST      ENABLED

#define VSF_USE_UI                              ENABLED
#define VSF_USE_TINY_GUI                        ENABLED
#define VSF_TGUI_CFG_RENDERING_TEMPLATE_SEL     VSF_TGUI_V_TEMPLATE_EXAMPLE
#define VSF_TGUI_CFG_REFRESH_SCHEME             VSF_TGUI_REFRESH_SCHEME_PRE_ORDER_TRAVERSAL
#define VSF_TGUI_CFG_SUPPORT_DIRTY_REGION       DISABLED
#define VSF_TGUI_CFG_SUPPORT_TRANSPARENT_CONTROL DISABLED
#define VSF_TGUI_CFG_SUPPORT_MOUSE_LIKE_EVENTS  ENABLED
#define VSF_TGUI_CFG_SUPPORT_MOUSE_MOVE_HANDLING DISABLED
#define VSF_TGUI_CFG_SUPPORT_KEY_EVENTS         DISABLED
#define VSF_TGUI_CFG_SUPPORT_TIMER              ENABLED
#define VSF_TGUI_CFG_FONT_USE_FREETYPE          DISABLED
#define VSF_TGUI_CFG_FONT_USE_LVGL              DISABLED
#define VSF_TGUI_CFG_DYNAMIC                    DISABLED
#define VSF_TGUI_CFG_SUPPORT_NAME_STRING        DISABLED
#define VSF_TGUI_CFG_SUPPORT_CONSTRUCTOR_SCHEME DISABLED
#define VSF_TGUI_CFG_SUPPORT_DESTRUCTOR_SCHEME  ENABLED
#define VSF_TGUI_CFG_SHOW_LOG                   DISABLED
#define VSF_TGUI_LOG(...)
#define __vk_tgui_label_v_get_font(__p)         ((uint8_t)0)

#define VSF_DISP_USE_FB                         DISABLED
#define VSF_USE_DISP                            DISABLED
#define VSF_HAL_USE_FB                          DISABLED

#define __OOC_DEBUG__                           1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___

#endif
