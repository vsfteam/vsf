#define __VSF_TGUI_CONTROLS_CONTROL_CLASS_INHERIT
#define __VSF_TGUI_CONTROLS_BUTTON_CLASS_INHERIT
#include "kernel/vsf_kernel_cfg.h"
#include "kernel/vsf_kernel.h"
#include "component/ui/tgui/vsf_tgui.h"
#include "component/ui/tgui/view/simple_view/vsf_tgui_sv_control.h"
#include "component/test/vsf_test/vsf_test.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if VSF_TGUI_CFG_V_SUPPORT_CORNER_TILE != DISABLED
#   error "This regression test must compile with VSF_TGUI_CFG_V_SUPPORT_CORNER_TILE == DISABLED"
#endif

void tgui_sv_nc_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "TGUI_SV_NC ASSERT FAIL %s:%d: %s\n", file, line, expr);
    abort();
}

static struct {
    uint32_t            draw_rect_calls;
    vsf_tgui_t         *last_gui;
    const vsf_tgui_control_t *last_ctrl;
    const vsf_tgui_region_t  *last_dirty;
    vsf_tgui_region_t   last_rect;
    vsf_tgui_v_color_t  last_color;
    uint32_t            draw_tile_calls;
    vsf_tgui_t         *last_tile_gui;
} g_spy;

void vsf_tgui_control_v_draw_rect(vsf_tgui_t *gui_ptr,
                                  const vsf_tgui_control_t *control_ptr,
                                  const vsf_tgui_region_t *dirty_region_ptr,
                                  const vsf_tgui_region_t *ptRectRegion,
                                  const vsf_tgui_v_color_t color)
{
    g_spy.draw_rect_calls++;
    g_spy.last_gui = gui_ptr;
    g_spy.last_ctrl = control_ptr;
    g_spy.last_dirty = dirty_region_ptr;
    g_spy.last_rect = *ptRectRegion;
    g_spy.last_color = color;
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
    (void)control_ptr; (void)dirty_region_ptr; (void)tile_ptr; (void)mode;
    (void)trans_rate; (void)ptPlacedRegion; (void)color; (void)bg_color;
    g_spy.draw_tile_calls++;
    g_spy.last_tile_gui = gui_ptr;
}

void vsf_tgui_control_v_draw_text(vsf_tgui_t *gui_ptr,
                                  const vsf_tgui_control_t *control_ptr,
                                  const vsf_tgui_region_t *dirty_region_ptr,
                                  vsf_tgui_text_info_t *ptStringInfo,
                                  const uint8_t font_index,
                                  const vsf_tgui_v_color_t color,
                                  const vsf_tgui_align_mode_t mode)
{
    (void)gui_ptr; (void)control_ptr; (void)dirty_region_ptr; (void)ptStringInfo;
    (void)font_index; (void)color; (void)mode;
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

static void run_case_draw_rect_passes_gui_ptr(vsf_test_ctx_t *ctx)
{
    memset(&g_spy, 0, sizeof(g_spy));
    vsf_tgui_t gui;
    memset(&gui, 0, sizeof(gui));

    vsf_tgui_button_t btn;
    memset(&btn, 0, sizeof(btn));
    vsf_tgui_control_t *ctrl = &btn.use_as__vsf_tgui_label_t.use_as__vsf_tgui_control_t;
    ctrl->use_as__vsf_msgt_node_t.id = VSF_TGUI_COMPONENT_ID_BUTTON;
    ctrl->tRegion = (vsf_tgui_region_t){ .tLocation = { 10, 20 }, .tSize = { 80, 40 } };
    ctrl->background_color = VSF_TGUI_COLOR_RED;

    vsf_tgui_region_t dirty = { .tLocation = { 0, 0 }, .tSize = { 80, 40 } };
    fsm_rt_t rt = vsf_tgui_control_v_render(&gui, ctrl, &dirty, VSF_TGUI_CONTROL_REFRESHED_DIRECTLY_BY_USER);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rt, fsm_rt_cpl);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_spy.draw_rect_calls, 1u);
    VSF_TEST_ASSERT_CTX(ctx, g_spy.last_gui == &gui);
    VSF_TEST_ASSERT_CTX(ctx, g_spy.last_ctrl == ctrl);
    VSF_TEST_ASSERT_CTX(ctx, g_spy.last_dirty == &dirty);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_spy.last_rect.tLocation.iX, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_spy.last_rect.tLocation.iY, 0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_spy.last_rect.tSize.iWidth, 80);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_spy.last_rect.tSize.iHeight, 40);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_spy.last_color.value, VSF_TGUI_COLOR_RED.value);

    /* Checked button still routes via gui_ptr with mixed color. */
    btn._.bIsChecked = true;
    rt = vsf_tgui_control_v_render(&gui, ctrl, &dirty, VSF_TGUI_CONTROL_REFRESHED_DIRECTLY_BY_USER);
    VSF_TEST_ASSERT_EQ_CTX(ctx, rt, fsm_rt_cpl);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_spy.draw_rect_calls, 2u);
    VSF_TEST_ASSERT_CTX(ctx, g_spy.last_gui == &gui);
    VSF_TEST_ASSERT_CTX(ctx, g_spy.last_color.value != VSF_TGUI_COLOR_RED.value);
}

static void run_case_skip_and_transparent_guards(vsf_test_ctx_t *ctx)
{
    memset(&g_spy, 0, sizeof(g_spy));
    vsf_tgui_t gui;
    memset(&gui, 0, sizeof(gui));

    vsf_tgui_control_t ctrl;
    memset(&ctrl, 0, sizeof(ctrl));
    ctrl.use_as__vsf_msgt_node_t.id = VSF_TGUI_COMPONENT_ID_CONTROL;
    ctrl.tRegion = (vsf_tgui_region_t){ .tLocation = { 0, 0 }, .tSize = { 50, 30 } };
    ctrl.background_color = VSF_TGUI_COLOR_BLUE;
    vsf_tgui_region_t dirty = { .tLocation = { 0, 0 }, .tSize = { 50, 30 } };

    ctrl.Status.Values.__skip_render_frame = true;
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_tgui_control_v_render(&gui, &ctrl, &dirty, VSF_TGUI_CONTROL_REFRESHED_BY_PARENT), fsm_rt_cpl);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_spy.draw_rect_calls, 0u);

    ctrl.Status.Values.__skip_render_frame = false;
    ctrl.background_color.alpha = 0u;
    vsf_tgui_tile_t tile = { 0 };
    ctrl.tBackground.ptTile = &tile;
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_tgui_control_v_render(&gui, &ctrl, &dirty, VSF_TGUI_CONTROL_REFRESHED_BY_PARENT), fsm_rt_cpl);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_spy.draw_rect_calls, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_spy.draw_tile_calls, 1u);
    VSF_TEST_ASSERT_CTX(ctx, g_spy.last_tile_gui == &gui);
}

static void __test_sv_nc_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    (void)inst;
    (void)kv;
    if (case_idx == 0u) {
        run_case_draw_rect_passes_gui_ptr(ctx);
    } else if (case_idx == 1u) {
        run_case_skip_and_transparent_guards(ctx);
    } else {
        VSF_TEST_ASSERT_CTX(ctx, false);
    }
}

const vsf_test_suite_t vsf_test_ui_tgui_sv_no_corner = {
    .name          = "ui.unit.tgui_sv_no_corner",
    .tags          = "unit,ui,tgui",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 2u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __test_sv_nc_run,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_ui_tgui_sv_no_corner);
