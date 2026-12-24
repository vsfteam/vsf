#define __VSF_EDA_CLASS_IMPLEMENT
#define __VSF_TGUI_CONTROLS_CONTROL_CLASS_INHERIT
#define __VSF_TGUI_CLASS_INHERIT
#include "kernel/vsf_kernel_cfg.h"
#include "kernel/vsf_kernel.h"
#include "kernel/vsf_os.h"
#include "component/ui/tgui/vsf_tgui.h"
#include "component/test/vsf_test/vsf_test.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern vsf_err_t vsf_kernel_start(void);
extern void vsf_kernel_init(const vsf_kernel_cfg_t *cfg_ptr);
extern vsf_evtq_t *__vsf_set_cur_evtq(vsf_evtq_t *new_ptr);
extern void tgui_unit_tick_set(uint64_t tick);
extern void tgui_unit_frames_reset(void);

void tgui_unit_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "VSF_ASSERT failed: %s at %s:%d\n", expr, file, line);
    abort();
}

#define UNIT_QUEUE_NUM 2
#define UNIT_Q_GUI     0
#define UNIT_Q_KERNEL  1

static vsf_evtq_t unit_evtqs[UNIT_QUEUE_NUM];
static vsf_evt_node_t unit_node_pool[128];
static vsf_evt_node_t *unit_node_free;
static bool unit_swi_pending[UNIT_QUEUE_NUM];

vsf_evtq_t *__vsf_os_evtq_get(vsf_prio_t priority)
{
    if ((priority >= 0) && (priority < UNIT_QUEUE_NUM)) {
        return &unit_evtqs[priority];
    }
    return NULL;
}

vsf_prio_t __vsf_os_evtq_get_priority(vsf_evtq_t *this_ptr)
{
    return (vsf_prio_t)(this_ptr - unit_evtqs);
}

vsf_err_t __vsf_os_evtq_set_priority(vsf_evtq_t *this_ptr, vsf_prio_t priority)
{
    (void)this_ptr;
    (void)priority;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_os_evtq_init(vsf_evtq_t *this_ptr)
{
    (void)this_ptr;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_os_evtq_activate(vsf_evtq_t *this_ptr)
{
    int idx = (int)(this_ptr - unit_evtqs);
    if ((idx >= 0) && (idx < UNIT_QUEUE_NUM)) {
        unit_swi_pending[idx] = true;
    }
    return VSF_ERR_NONE;
}

vsf_evt_node_t *__vsf_os_alloc_evt_node(void)
{
    vsf_evt_node_t *node = unit_node_free;
    if (node != NULL) {
        unit_node_free = node->use_as__vsf_slist_node_t.next;
    }
    return node;
}

void __vsf_os_free_evt_node(vsf_evt_node_t *node)
{
    node->use_as__vsf_slist_node_t.next = unit_node_free;
    unit_node_free = node;
}

static void unit_pump(int prio)
{
    int guard = 256;
    while (unit_swi_pending[prio] && (guard-- > 0)) {
        unit_swi_pending[prio] = false;
        vsf_evtq_t *old = __vsf_set_cur_evtq(&unit_evtqs[prio]);
        vsf_evtq_poll(&unit_evtqs[prio]);
        __vsf_set_cur_evtq(old);
    }
}

static void unit_pump_all(void)
{
    int guard = 64;
    while ((unit_swi_pending[UNIT_Q_KERNEL] || unit_swi_pending[UNIT_Q_GUI]) && (guard-- > 0)) {
        unit_pump(UNIT_Q_KERNEL);
        unit_pump(UNIT_Q_GUI);
    }
}

static void unit_kernel_reset(void)
{
    tgui_unit_frames_reset();
    memset(unit_evtqs, 0, sizeof(unit_evtqs));
    memset(unit_node_pool, 0, sizeof(unit_node_pool));
    memset(unit_swi_pending, 0, sizeof(unit_swi_pending));
    unit_node_free = NULL;
    for (int i = 0; i < 128; i++) {
        unit_node_pool[i].use_as__vsf_slist_node_t.next = unit_node_free;
        unit_node_free = &unit_node_pool[i];
    }
    tgui_unit_tick_set(1);

    static vsf_kernel_cfg_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    for (int i = 0; i < UNIT_QUEUE_NUM; i++) {
        vsf_evtq_init(&unit_evtqs[i]);
    }
    vsf_kernel_init(&cfg);
    vsf_kernel_start();
    unit_pump_all();
}

static int g_ll_ready_mode = 0;
static int g_tiles_remaining = 0;
static int g_refresh_begin_calls = 0;
static int g_refresh_end_calls = 0;
static vsf_tgui_region_t g_last_refresh_region;

uint8_t vsf_tgui_font_get_char_height(const uint8_t font_index)
{
    (void)font_index;
    return 8;
}

uint8_t vsf_tgui_font_get_char_width(const uint8_t font_index, uint32_t char_u32)
{
    (void)font_index;
    (void)char_u32;
    return 8;
}

vsf_tgui_region_t *vsf_tgui_v_refresh_loop_begin(vsf_tgui_t *gui_ptr,
                                                 const vsf_tgui_region_t *planned)
{
    (void)gui_ptr;
    g_refresh_begin_calls++;
    if (g_ll_ready_mode == 1) {
        g_ll_ready_mode = 0;
        return NULL;
    }
    if (g_ll_ready_mode == 2) {
        g_ll_ready_mode = 0;
        return (vsf_tgui_region_t *)(intptr_t)-1;
    }
    if (planned != NULL) {
        g_last_refresh_region = *planned;
    }
    return &g_last_refresh_region;
}

bool vsf_tgui_v_refresh_loop_end(vsf_tgui_t *gui_ptr)
{
    (void)gui_ptr;
    g_refresh_end_calls++;
    if (g_tiles_remaining > 1) {
        g_tiles_remaining--;
        return true;
    }
    g_tiles_remaining = 0;
    return false;
}

def_tgui_panel(demo_panel_t,
    tgui_contains(
        vsf_tgui_button_t btnA;
        vsf_tgui_button_t btnB;
    )
)
end_def_tgui_panel(demo_panel_t)

static demo_panel_t g_panel0;
static demo_panel_t g_panel1;
static vsf_tgui_t g_gui;
static vsf_tgui_evt_t g_evt_buf[8];

static void init_demo_panel(demo_panel_t *p)
{
    memset(p, 0, sizeof(*p));
    vsf_tgui_panel_t *panel = &p->use_as__vsf_tgui_panel_t;
    vsf_msgt_container_t *mc = &panel->use_as__vsf_tgui_root_container_t.use_as__vsf_tgui_container_t.use_as__vsf_msgt_container_t;
    mc->use_as__vsf_msgt_node_t.id = VSF_TGUI_COMPONENT_ID_PANEL;
    mc->use_as__vsf_msgt_node_t.Attribute._.is_container = true;
    mc->use_as__vsf_msgt_node_t.Attribute._.is_top = true;
    mc->node_ptr = &p->btnA.use_as__vsf_tgui_label_t.use_as__vsf_tgui_control_t.use_as__vsf_msgt_node_t;
    panel->use_as__vsf_tgui_root_container_t.use_as__vsf_tgui_container_t.tRegion =
        (vsf_tgui_region_t){ .tLocation = { 0, 0 }, .tSize = { 100, 60 } };
    panel->use_as__vsf_tgui_root_container_t.use_as__vsf_tgui_container_t.Status.Values.bIsEnabled = true;
    panel->use_as__vsf_tgui_root_container_t.use_as__vsf_tgui_container_t.Status.Values.bIsVisible = true;

    vsf_tgui_control_t *a = &p->btnA.use_as__vsf_tgui_label_t.use_as__vsf_tgui_control_t;
    vsf_tgui_control_t *b = &p->btnB.use_as__vsf_tgui_label_t.use_as__vsf_tgui_control_t;
    a->use_as__vsf_msgt_node_t.id = VSF_TGUI_COMPONENT_ID_BUTTON;
    a->use_as__vsf_msgt_node_t.parent_ptr = mc;
    a->use_as__vsf_msgt_node_t.Offset.previous = 0;
    a->use_as__vsf_msgt_node_t.Offset.next = (int16_t)((uint8_t *)&b->use_as__vsf_msgt_node_t - (uint8_t *)&a->use_as__vsf_msgt_node_t);
    a->tRegion = (vsf_tgui_region_t){ .tLocation = { 0, 0 }, .tSize = { 50, 60 } };
    a->Status.Values.bIsEnabled = true;
    a->Status.Values.bIsVisible = true;

    b->use_as__vsf_msgt_node_t.id = VSF_TGUI_COMPONENT_ID_BUTTON;
    b->use_as__vsf_msgt_node_t.parent_ptr = mc;
    b->use_as__vsf_msgt_node_t.Offset.previous = (int16_t)((uint8_t *)&a->use_as__vsf_msgt_node_t - (uint8_t *)&b->use_as__vsf_msgt_node_t);
    b->use_as__vsf_msgt_node_t.Offset.next = 0;
    b->tRegion = (vsf_tgui_region_t){ .tLocation = { 50, 0 }, .tSize = { 50, 60 } };
    b->Status.Values.bIsEnabled = true;
    b->Status.Values.bIsVisible = true;
}

static void setup_gui(vsf_test_ctx_t *ctx, bool ignore_first_refresh)
{
    unit_kernel_reset();
    memset(&g_gui, 0, sizeof(g_gui));
    memset(g_evt_buf, 0, sizeof(g_evt_buf));
    g_ll_ready_mode = 0;
    g_tiles_remaining = 1;
    g_refresh_begin_calls = 0;
    g_refresh_end_calls = 0;
    init_demo_panel(&g_panel0);
    init_demo_panel(&g_panel1);

    const vsf_tgui_cfg_t cfg = {
        .evt_queue = {
            .ptr.obj_ptr = g_evt_buf,
            .s32_size = (int32_t)sizeof(g_evt_buf),
        },
        .root_node_ptr = &g_panel0.use_as__vsf_tgui_panel_t.use_as__vsf_tgui_root_container_t,
        .priority = (vsf_prio_t)UNIT_Q_GUI,
        .is_ignore_first_refresh = ignore_first_refresh,
    };
    VSF_TEST_ASSERT_EQ_CTX(ctx, vk_tgui_init(&g_gui, &cfg), VSF_ERR_NONE);
    unit_pump_all();
}

static void run_case_lifecycle_and_refresh(vsf_test_ctx_t *ctx)
{
    unit_kernel_reset();
    memset(&g_gui, 0, sizeof(g_gui));
    const vsf_tgui_cfg_t bad_cfg = {
        .evt_queue = { .ptr.obj_ptr = NULL, .s32_size = 0 },
        .priority = (vsf_prio_t)UNIT_Q_GUI,
    };
    VSF_TEST_ASSERT_EQ_CTX(ctx, vk_tgui_init(&g_gui, &bad_cfg), VSF_ERR_INVALID_PARAMETER);

    setup_gui(ctx, false);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_refresh_begin_calls, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_refresh_end_calls, 1);
    VSF_TEST_ASSERT_CTX(ctx, vsf_tgui_actived_control_get(&g_gui) ==
                             (const vsf_tgui_control_t *)&g_panel0.use_as__vsf_tgui_panel_t);
    VSF_TEST_ASSERT_EQ_CTX(ctx, VSF_TGUI_DEFAULT_FONT, VSF_TGUI_FONT_FT2);

    VSF_TEST_ASSERT_EQ_CTX(ctx,
        vk_tgui_set_root_container(&g_gui,
            &g_panel0.use_as__vsf_tgui_panel_t.use_as__vsf_tgui_root_container_t,
            false),
        VSF_ERR_ALREADY_EXISTS);

    g_ll_ready_mode = 1;
    g_tiles_remaining = 2;
    g_refresh_begin_calls = 0;
    g_refresh_end_calls = 0;
    VSF_TEST_ASSERT_CTX(ctx, vk_tgui_refresh_ex(&g_gui,
        (const vsf_tgui_control_t *)&g_panel0.btnA, NULL));
    unit_pump_all();
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_refresh_begin_calls, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_refresh_end_calls, 0);
    vsf_tgui_low_level_refresh_ready(&g_gui);
    unit_pump_all();
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_refresh_begin_calls, 3);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_refresh_end_calls, 2);

    g_ll_ready_mode = 2;
    g_refresh_begin_calls = 0;
    g_refresh_end_calls = 0;
    vk_tgui_refresh(&g_gui);
    unit_pump_all();
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_refresh_begin_calls, 1);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_refresh_end_calls, 0);

    g_refresh_begin_calls = 0;
    vk_tgui_refresh_ex(&g_gui, (const vsf_tgui_control_t *)&g_panel1.btnA, NULL);
    unit_pump_all();
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_refresh_begin_calls, 0);

    vsf_tgui_region_t r1 = { .tLocation = { 0, 0 }, .tSize = { 20, 20 } };
    vsf_tgui_region_t r2 = { .tLocation = { 10, 10 }, .tSize = { 20, 20 } };
    vsf_tgui_region_t out = { 0 };
    VSF_TEST_ASSERT_CTX(ctx, vsf_tgui_region_intersect(&out, &r1, &r2));
    VSF_TEST_ASSERT_EQ_CTX(ctx, out.iX, 10);
    VSF_TEST_ASSERT_EQ_CTX(ctx, out.iY, 10);
    VSF_TEST_ASSERT_EQ_CTX(ctx, out.iWidth, 10);
    VSF_TEST_ASSERT_EQ_CTX(ctx, out.iHeight, 10);
}

static void run_case_pointer_down_and_queue(vsf_test_ctx_t *ctx)
{
    setup_gui(ctx, true);

    /* BUG-TGUI-1 regression: direct touch down at (70,20) with no prior POINTER_MOVE
     * must update input.current[0] before __vk_tgui_update_focus() so btnB activates. */
    vsf_tgui_location_t locB = { .iX = 70, .iY = 20 };
    vsf_tgui_send_touch_evt(&g_gui, 0, locB, true, 0);
    unit_pump_all();
    VSF_TEST_ASSERT_CTX(ctx, vsf_tgui_actived_control_get(&g_gui) ==
                             (const vsf_tgui_control_t *)&g_panel0.btnB);
    VSF_TEST_ASSERT_CTX(ctx, vsf_tgui_pointed_control_get(&g_gui) ==
                             (const vsf_tgui_control_t *)&g_panel0.btnB);
    const vsf_tgui_location_t *cur0 = vsf_tgui_get_pointer_location(&g_gui, 0);
    VSF_TEST_ASSERT_CTX(ctx, (cur0 != NULL) && (cur0->iX == 70) && (cur0->iY == 20));
    vsf_tgui_send_touch_evt(&g_gui, 0, locB, false, 10);
    unit_pump_all();

    /* Touch down at (10,20) without prior move activates btnA and updates input.current[0]. */
    vsf_tgui_location_t locA = { .iX = 10, .iY = 20 };
    vsf_tgui_send_touch_evt(&g_gui, 0, locA, true, 0);
    unit_pump_all();
    VSF_TEST_ASSERT_CTX(ctx, vsf_tgui_actived_control_get(&g_gui) ==
                             (const vsf_tgui_control_t *)&g_panel0.btnA);
    cur0 = vsf_tgui_get_pointer_location(&g_gui, 0);
    VSF_TEST_ASSERT_CTX(ctx, (cur0 != NULL) && (cur0->iX == 10) && (cur0->iY == 20));
    vsf_tgui_send_touch_evt(&g_gui, 0, locA, false, 10);
    unit_pump_all();

    /* Pointer move to btnB then touch down on btnB. */
    vsf_tgui_set_pointer_location(&g_gui, 0, &locB);
    unit_pump_all();
    VSF_TEST_ASSERT_CTX(ctx, vsf_tgui_pointed_control_get(&g_gui) ==
                             (const vsf_tgui_control_t *)&g_panel0.btnB);
    vsf_tgui_send_touch_evt(&g_gui, 0, locB, true, 0);
    unit_pump_all();
    VSF_TEST_ASSERT_CTX(ctx, vsf_tgui_actived_control_get(&g_gui) ==
                             (const vsf_tgui_control_t *)&g_panel0.btnB);
    vsf_tgui_send_touch_evt(&g_gui, 0, locB, false, 10);
    unit_pump_all();

    /* Switch root to panel1 and exercise event queue backpressure & drain. */
    VSF_TEST_ASSERT_EQ_CTX(ctx,
        vk_tgui_set_root_container(&g_gui,
            &g_panel1.use_as__vsf_tgui_panel_t.use_as__vsf_tgui_root_container_t,
            true),
        VSF_ERR_NONE);
    unit_pump_all();
    VSF_TEST_ASSERT_CTX(ctx, vsf_tgui_actived_control_get(&g_gui) ==
                             (const vsf_tgui_control_t *)&g_panel1.use_as__vsf_tgui_panel_t);

    int sent = 0;
    for (int i = 0; i < 32; i++) {
        if (vk_tgui_update(&g_gui, (const vsf_tgui_control_t *)&g_panel1.btnA)) {
            sent++;
        } else {
            break;
        }
    }
    VSF_TEST_ASSERT_CTX(ctx, (sent > 0) && (sent < 32));
    unit_pump_all();
    VSF_TEST_ASSERT_CTX(ctx, vk_tgui_update(&g_gui, (const vsf_tgui_control_t *)&g_panel1.btnA));
    unit_pump_all();
}

static void run_case_depose_clears_focus(vsf_test_ctx_t *ctx)
{
    setup_gui(ctx, true);

    /* Activate btnA then btnB so both current_ptr and previous_ptr are non-NULL. */
    vsf_tgui_location_t locA = { .iX = 10, .iY = 20 };
    vsf_tgui_location_t locB = { .iX = 70, .iY = 20 };
    vsf_tgui_send_touch_evt(&g_gui, 0, locA, true, 0);
    unit_pump_all();
    vsf_tgui_send_touch_evt(&g_gui, 0, locA, false, 10);
    unit_pump_all();
    vsf_tgui_send_touch_evt(&g_gui, 0, locB, true, 0);
    unit_pump_all();
    vsf_tgui_send_touch_evt(&g_gui, 0, locB, false, 10);
    unit_pump_all();
    VSF_TEST_ASSERT_CTX(ctx, vsf_tgui_actived_control_get(&g_gui) ==
                             (const vsf_tgui_control_t *)&g_panel0.btnB);
    VSF_TEST_ASSERT_CTX(ctx, vsf_tgui_pointed_control_get(&g_gui) ==
                             (const vsf_tgui_control_t *)&g_panel0.btnB);

    /* BUG-TGUI-2 regression: closing root container must clear Activated and pointer_above. */
    VSF_TEST_ASSERT_EQ_CTX(ctx, vk_tgui_close_root_container(&g_gui), VSF_ERR_NONE);
    unit_pump_all();
    VSF_TEST_ASSERT_CTX(ctx, vsf_tgui_actived_control_get(&g_gui) == NULL);
    VSF_TEST_ASSERT_CTX(ctx, vsf_tgui_pointed_control_get(&g_gui) == NULL);
    /* Re-opening panel0 must succeed (root_node_ptr was cleared to NULL). */
    VSF_TEST_ASSERT_EQ_CTX(ctx,
        vk_tgui_set_root_container(&g_gui,
            &g_panel0.use_as__vsf_tgui_panel_t.use_as__vsf_tgui_root_container_t,
            false),
        VSF_ERR_NONE);
    unit_pump_all();
    VSF_TEST_ASSERT_CTX(ctx, vsf_tgui_actived_control_get(&g_gui) ==
                             (const vsf_tgui_control_t *)&g_panel0.use_as__vsf_tgui_panel_t);
}

static void run_case_bounds_and_cycle_stress(vsf_test_ctx_t *ctx)
{
    setup_gui(ctx, true);

    vsf_tgui_location_t in_a = { .iX = 15, .iY = 25 };
    vsf_tgui_send_touch_evt(&g_gui, 0, in_a, true, 0);
    unit_pump_all();
    VSF_TEST_ASSERT_CTX(ctx, vsf_tgui_actived_control_get(&g_gui) ==
                             (const vsf_tgui_control_t *)&g_panel0.btnA);
    vsf_tgui_send_touch_evt(&g_gui, 0, in_a, false, 10);
    unit_pump_all();

    /* Out-of-bounds / negative pointer coordinates must not crash or steal activation. */
    vsf_tgui_location_t neg_loc = { .iX = -50, .iY = -30 };
    vsf_tgui_location_t oob_loc = { .iX = 250, .iY = 200 };
    vsf_tgui_send_touch_evt(&g_gui, 0, neg_loc, true, 0);
    unit_pump_all();
    VSF_TEST_ASSERT_CTX(ctx, vsf_tgui_actived_control_get(&g_gui) ==
                             (const vsf_tgui_control_t *)&g_panel0.btnA);
    vsf_tgui_send_touch_evt(&g_gui, 0, neg_loc, false, 10);
    unit_pump_all();
    vsf_tgui_send_touch_evt(&g_gui, 0, oob_loc, true, 0);
    unit_pump_all();
    VSF_TEST_ASSERT_CTX(ctx, vsf_tgui_actived_control_get(&g_gui) ==
                             (const vsf_tgui_control_t *)&g_panel0.btnA);
    vsf_tgui_send_touch_evt(&g_gui, 0, oob_loc, false, 10);
    unit_pump_all();

    /* Out-of-range pointer indices must be safely ignored without OOB input.current write. */
    const vsf_tgui_location_t before0 = *vsf_tgui_get_pointer_location(&g_gui, 0);
    const vsf_tgui_location_t before1 = *vsf_tgui_get_pointer_location(&g_gui, 1);
    vsf_tgui_evt_t oob_down = {
        .PointerEvt = {
            .msg = VSF_TGUI_EVT_POINTER_DOWN,
            .use_as__vsf_tgui_location_t = in_a,
            .idx = 5,
        },
    };
    vsf_tgui_evt_t oob_move = {
        .PointerEvt = {
            .msg = VSF_TGUI_EVT_POINTER_MOVE,
            .use_as__vsf_tgui_location_t = in_a,
            .idx = 5,
        },
    };
    vk_tgui_send_message(&g_gui, oob_down);
    vk_tgui_send_message(&g_gui, oob_move);
    unit_pump_all();
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_tgui_get_pointer_location(&g_gui, 0)->iX, before0.iX);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_tgui_get_pointer_location(&g_gui, 0)->iY, before0.iY);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_tgui_get_pointer_location(&g_gui, 1)->iX, before1.iX);
    VSF_TEST_ASSERT_EQ_CTX(ctx, vsf_tgui_get_pointer_location(&g_gui, 1)->iY, before1.iY);
    VSF_TEST_ASSERT_CTX(ctx, vsf_tgui_get_pointer_location(&g_gui, 5) == NULL);

    /* Gesture dispatch & repeated open/activate/close/update/refresh cycles. */
    for (int cyc = 0; cyc < 10; cyc++) {
        demo_panel_t *target = ((cyc & 1) == 0) ? &g_panel1 : &g_panel0;
        VSF_TEST_ASSERT_EQ_CTX(ctx,
            vk_tgui_set_root_container(&g_gui,
                &target->use_as__vsf_tgui_panel_t.use_as__vsf_tgui_root_container_t,
                true),
            VSF_ERR_NONE);
        unit_pump_all();
        vsf_tgui_send_touch_evt(&g_gui, 0, (vsf_tgui_location_t){ 70, 20 }, true, 0);
        vsf_tgui_evt_t gevt = {
            .tGestureEvt = {
                .msg = VSF_TGUI_EVT_GESTURE_SLIDE,
                .delta = {
                    .use_as__vsf_tgui_location_t = { 12, -4 },
                    .ms = 15,
                },
                .idx = 0,
            },
        };
        vk_tgui_send_message(&g_gui, gevt);
        vsf_tgui_send_touch_evt(&g_gui, 0, (vsf_tgui_location_t){ 70, 20 }, false, 10);
        unit_pump_all();
        VSF_TEST_ASSERT_CTX(ctx, vsf_tgui_actived_control_get(&g_gui) ==
                                 (const vsf_tgui_control_t *)&target->btnB);
        VSF_TEST_ASSERT_EQ_CTX(ctx, vk_tgui_close_root_container(&g_gui), VSF_ERR_NONE);
        unit_pump_all();
        VSF_TEST_ASSERT_CTX(ctx, vsf_tgui_actived_control_get(&g_gui) == NULL);
        VSF_TEST_ASSERT_CTX(ctx, vsf_tgui_pointed_control_get(&g_gui) == NULL);
    }
}

static void __test_tgui_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    (void)inst;
    (void)kv;

    switch (case_idx) {
    case 0:
        run_case_lifecycle_and_refresh(ctx);
        break;
    case 1:
        run_case_pointer_down_and_queue(ctx);
        break;
    case 2:
        run_case_depose_clears_focus(ctx);
        break;
    case 3:
        run_case_bounds_and_cycle_stress(ctx);
        break;
    default:
        VSF_TEST_ASSERT_CTX(ctx, false);
        break;
    }
}

static void __test_tgui_teardown(vsf_test_ctx_t *ctx, const void *inst)
{
    (void)ctx;
    (void)inst;
    tgui_unit_frames_reset();
}

const vsf_test_suite_t vsf_test_ui_tgui = {
    .name          = "ui.unit.tgui",
    .tags          = "unit,ui,tgui",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 4u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __test_tgui_run,
    .teardown      = __test_tgui_teardown,
};
VSF_TEST_SUITE_REGISTER(vsf_test_ui_tgui);
