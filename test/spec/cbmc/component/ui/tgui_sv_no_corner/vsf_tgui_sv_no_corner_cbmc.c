/* @cbmc-json {"name": "vsf_tgui_sv_no_corner", "group": "component", "sources": ["source/component/ui/tgui/view/simple_view/vsf_tgui_sv_control.c", "source/component/ui/tgui/view/simple_view/vsf_tgui_sv_color.c"], "defines": ["__OOC_DEBUG__=1", "PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___"], "flags": ["-Isource/component/ui/tgui/view", "-std=gnu11"], "unwind": 4, "cfg_dir": "test/unit/component/ui/tgui_sv_no_corner", "lower_plooc": true, "mutants": [{"name": "draw_rect_null_gui", "file": "source/component/ui/tgui/view/simple_view/vsf_tgui_sv_control.c", "find": "#if VSF_TGUI_CFG_V_SUPPORT_CORNER_TILE != ENABLED\n        vsf_tgui_control_v_draw_rect(gui_ptr, control_ptr, dirty_region_ptr, &region, color);", "replace": "#if VSF_TGUI_CFG_V_SUPPORT_CORNER_TILE != ENABLED\n        vsf_tgui_control_v_draw_rect(NULL, control_ptr, dirty_region_ptr, &region, color);"}]} */
#define __VSF_TGUI_CONTROLS_CONTROL_CLASS_INHERIT
#define __VSF_TGUI_CONTROLS_BUTTON_CLASS_INHERIT
#include "kernel/vsf_kernel_cfg.h"
#include "kernel/vsf_kernel.h"
#include "component/ui/tgui/vsf_tgui.h"
#include "component/ui/tgui/view/simple_view/vsf_tgui_sv_control.h"

#include <stdbool.h>
#include <stdint.h>

static uint32_t g_draw_calls = 0u;
static vsf_tgui_t *g_seen_gui = NULL;
static const vsf_tgui_control_t *g_seen_ctrl = NULL;
static const vsf_tgui_region_t *g_seen_dirty = NULL;
static vsf_tgui_region_t g_seen_rect;
static vsf_tgui_v_color_t g_seen_color;

void tgui_sv_nc_assert_fail(const char *expr, const char *file, int line)
{
    (void)expr; (void)file; (void)line;
    __CPROVER_assert(false, "tgui_sv_nc_assert_fail");
}

void vsf_tgui_control_v_draw_rect(vsf_tgui_t *gui_ptr,
                                  const vsf_tgui_control_t *control_ptr,
                                  const vsf_tgui_region_t *dirty_region_ptr,
                                  const vsf_tgui_region_t *ptRectRegion,
                                  const vsf_tgui_v_color_t color)
{
    g_draw_calls++;
    g_seen_gui = gui_ptr;
    g_seen_ctrl = control_ptr;
    g_seen_dirty = dirty_region_ptr;
    g_seen_rect = *ptRectRegion;
    g_seen_color = color;
}

void vsf_tgui_control_v_draw_tile(vsf_tgui_t *gui_ptr,
                                  const vsf_tgui_control_t *control_ptr,
                                  const vsf_tgui_region_t *dirty_region_ptr,
                                  const vsf_tgui_tile_t *tile_ptr,
                                  const vsf_tgui_align_mode_t mode,
                                  const uint8_t trans_rate,
                                  vsf_tgui_region_t *ptPlacedRegion,
                                  vsf_tgui_v_color_t color,
                                  vsf_tgui_v_color_t bg_color)
{
    (void)gui_ptr; (void)control_ptr; (void)dirty_region_ptr; (void)tile_ptr;
    (void)mode; (void)trans_rate; (void)ptPlacedRegion; (void)color; (void)bg_color;
}

vsf_tgui_tile_t *vsf_tgui_tile_get_root(const vsf_tgui_tile_t *tile_ptr, vsf_tgui_region_t *region_ptr)
{
    (void)tile_ptr; (void)region_ptr;
    return NULL;
}

uint8_t vsf_tgui_font_get_char_width(const uint8_t font_index, uint32_t char_u32)
{
    (void)font_index; (void)char_u32;
    return 8u;
}

uint8_t vsf_tgui_font_get_char_height(const uint8_t font_index)
{
    (void)font_index;
    return 8u;
}

vsf_tgui_control_t *vsf_tgui_control_get_parent(const vsf_tgui_control_t *control_ptr)
{
    return (vsf_tgui_control_t *)control_ptr->use_as__vsf_msgt_node_t.parent_ptr;
}

vsf_tgui_size_t *vsf_tgui_control_get_size(const vsf_tgui_control_t *control_ptr)
{
    return (vsf_tgui_size_t *)&control_ptr->tRegion.tSize;
}

static uint32_t nondet_u32(void)
{
    uint32_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static int16_t nondet_i16(void)
{
    int16_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

int main(void)
{
    vsf_tgui_t gui = { 0 };
    vsf_tgui_control_t ctrl = { 0 };
    ctrl.use_as__vsf_msgt_node_t.id = VSF_TGUI_COMPONENT_ID_CONTROL;
    ctrl.tRegion.tSize.iWidth = nondet_i16();
    ctrl.tRegion.tSize.iHeight = nondet_i16();
    __CPROVER_assume((ctrl.tRegion.tSize.iWidth > 0) && (ctrl.tRegion.tSize.iHeight > 0));
    ctrl.background_color.value = nondet_u32();
    ctrl.background_color.alpha = (uint8_t)(1u + (nondet_u32() % 255u));

    vsf_tgui_region_t dirty = { .tLocation = { 0, 0 }, .tSize = ctrl.tRegion.tSize };
    fsm_rt_t rt = vsf_tgui_control_v_render(&gui, &ctrl, &dirty, VSF_TGUI_CONTROL_REFRESHED_DIRECTLY_BY_USER);
    __CPROVER_assert(rt == fsm_rt_cpl, "render returns complete");
    __CPROVER_assert(g_draw_calls == 1u, "draw_rect invoked once when corner tile disabled and alpha > 0");
    __CPROVER_assert(g_seen_gui == &gui, "gui_ptr passed accurately");
    __CPROVER_assert(g_seen_ctrl == &ctrl, "control_ptr passed accurately");
    __CPROVER_assert(g_seen_dirty == &dirty, "dirty_region_ptr passed accurately");
    __CPROVER_assert((g_seen_rect.tSize.iWidth == ctrl.tRegion.tSize.iWidth)
                  && (g_seen_rect.tSize.iHeight == ctrl.tRegion.tSize.iHeight), "rect size matches control");
    return 0;
}
