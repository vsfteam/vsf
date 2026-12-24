/* @acsl-json {"unit": "component_ui_tgui_sv_no_corner", "description": "SimpleView non-corner control render passes gui_ptr to vsf_tgui_control_v_draw_rect", "mode": "wp", "cpp_args": ["-include", "test/unit/component/ui/tgui_sv_no_corner/vsf_usr_cfg.h", "-Itest/unit/component/ui/tgui_sv_no_corner", "-Isource/component/ui/tgui/view", "-D__OOC_DEBUG__=1", "-DPLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___"], "wp_args": ["-acsl-import", "test/spec/acsl/component/ui/tgui_sv_no_corner/vsf_tgui_sv_no_corner.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["vsf_tgui_control_v_render"], "provers": "qed,alt-ergo,z3", "timeout": 15, "mutants": [{"name": "draw_rect_null_gui", "file": "source/component/ui/tgui/view/simple_view/vsf_tgui_sv_control.c", "old": "#if VSF_TGUI_CFG_V_SUPPORT_CORNER_TILE != ENABLED\n        vsf_tgui_control_v_draw_rect(gui_ptr, control_ptr, dirty_region_ptr, &region, color);", "new": "#if VSF_TGUI_CFG_V_SUPPORT_CORNER_TILE != ENABLED\n        vsf_tgui_control_v_draw_rect(NULL, control_ptr, dirty_region_ptr, &region, color);"}]} */
#define __VSF_TGUI_CONTROLS_CONTROL_CLASS_INHERIT
#define __VSF_TGUI_CONTROLS_BUTTON_CLASS_INHERIT
#include "kernel/vsf_kernel_cfg.h"
#include "kernel/vsf_kernel.h"
#include "component/ui/tgui/vsf_tgui.h"
#include "component/ui/tgui/view/simple_view/vsf_tgui_sv_control.h"

/*@ ghost vsf_tgui_t * vsf_acsl_sv_last_gui; */
/*@ ghost const vsf_tgui_control_t * vsf_acsl_sv_last_ctrl; */
/*@ ghost const vsf_tgui_region_t * vsf_acsl_sv_last_dirty; */
/*@ ghost uint32_t vsf_acsl_sv_draw_rect_calls; */

/*@
    requires \valid(gui_ptr);
    requires \valid_read(control_ptr);
    requires \valid_read(dirty_region_ptr);
    requires \valid_read(ptRectRegion);
    assigns vsf_acsl_sv_draw_rect_calls, vsf_acsl_sv_last_gui, vsf_acsl_sv_last_ctrl, vsf_acsl_sv_last_dirty;
    ensures vsf_acsl_sv_draw_rect_calls == \old(vsf_acsl_sv_draw_rect_calls) + 1;
    ensures vsf_acsl_sv_last_gui == gui_ptr;
    ensures vsf_acsl_sv_last_ctrl == control_ptr;
    ensures vsf_acsl_sv_last_dirty == dirty_region_ptr;
*/
extern void vsf_tgui_control_v_draw_rect(vsf_tgui_t *gui_ptr,
                                         const vsf_tgui_control_t *control_ptr,
                                         const vsf_tgui_region_t *dirty_region_ptr,
                                         const vsf_tgui_region_t *ptRectRegion,
                                         const vsf_tgui_v_color_t color);

/*@
    assigns \nothing;
*/
extern void vsf_tgui_control_v_draw_tile(vsf_tgui_t *gui_ptr,
                                         const vsf_tgui_control_t *control_ptr,
                                         const vsf_tgui_region_t *dirty_region_ptr,
                                         const vsf_tgui_tile_t *tile_ptr,
                                         const vsf_tgui_align_mode_t mode,
                                         const uint8_t trans_rate,
                                         vsf_tgui_region_t *ptPlacedRegion,
                                         vsf_tgui_v_color_t color,
                                         vsf_tgui_v_color_t bg_color);

/*@
    requires \valid_read(control_ptr);
    assigns \nothing;
    ensures \valid_read(\result);
*/
extern vsf_tgui_size_t *vsf_tgui_control_get_size(const vsf_tgui_control_t *control_ptr);

#include "component/ui/tgui/view/simple_view/vsf_tgui_sv_control.c"
