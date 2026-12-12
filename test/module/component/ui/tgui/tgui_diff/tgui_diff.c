#define __VSF_EDA_CLASS_IMPLEMENT
#define __VSF_TGUI_CONTROLS_CONTROL_CLASS_INHERIT
#define __VSF_TGUI_CLASS_INHERIT
#include "kernel/vsf_kernel_cfg.h"
#include "kernel/vsf_kernel.h"
#include "kernel/vsf_os.h"
#include "component/ui/tgui/vsf_tgui.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern vsf_err_t vsf_kernel_start(void);
extern void vsf_kernel_init(const vsf_kernel_cfg_t *cfg_ptr);
extern vsf_evtq_t *__vsf_set_cur_evtq(vsf_evtq_t *new_ptr);
extern void diff_tick_set(uint64_t tick);

void tgui_diff_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "VSF_ASSERT failed: %s at %s:%d\n", expr, file, line);
    abort();
}

#define DIFF_QUEUE_NUM 2
#define DIFF_Q_GUI     0
#define DIFF_Q_KERNEL  1

static vsf_evtq_t diff_evtqs[DIFF_QUEUE_NUM];
static vsf_evt_node_t diff_node_pool[128];
static vsf_evt_node_t *diff_node_free;
static bool diff_swi_pending[DIFF_QUEUE_NUM];

vsf_evtq_t *__vsf_os_evtq_get(vsf_prio_t priority)
{
    if ((priority >= 0) && (priority < DIFF_QUEUE_NUM)) {
        return &diff_evtqs[priority];
    }
    return NULL;
}

vsf_prio_t __vsf_os_evtq_get_priority(vsf_evtq_t *this_ptr)
{
    return (vsf_prio_t)(this_ptr - diff_evtqs);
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
    int idx = (int)(this_ptr - diff_evtqs);
    if ((idx >= 0) && (idx < DIFF_QUEUE_NUM)) {
        diff_swi_pending[idx] = true;
    }
    return VSF_ERR_NONE;
}

vsf_evt_node_t *__vsf_os_alloc_evt_node(void)
{
    vsf_evt_node_t *node = diff_node_free;
    if (node != NULL) {
        diff_node_free = node->use_as__vsf_slist_node_t.next;
    }
    return node;
}

void __vsf_os_free_evt_node(vsf_evt_node_t *node)
{
    node->use_as__vsf_slist_node_t.next = diff_node_free;
    diff_node_free = node;
}

static void diff_pump_all(void);

static void diff_kernel_reset(void)
{
    memset(diff_evtqs, 0, sizeof(diff_evtqs));
    memset(diff_node_pool, 0, sizeof(diff_node_pool));
    memset(diff_swi_pending, 0, sizeof(diff_swi_pending));
    diff_node_free = NULL;
    for (int i = 0; i < 128; i++) {
        diff_node_pool[i].use_as__vsf_slist_node_t.next = diff_node_free;
        diff_node_free = &diff_node_pool[i];
    }
    diff_tick_set(1);

    static vsf_kernel_cfg_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    for (int i = 0; i < DIFF_QUEUE_NUM; i++) {
        vsf_evtq_init(&diff_evtqs[i]);
    }
    vsf_kernel_init(&cfg);
    vsf_kernel_start();
    diff_pump_all();
}

static void diff_pump(int prio)
{
    int guard = 256;
    while (diff_swi_pending[prio] && (guard-- > 0)) {
        diff_swi_pending[prio] = false;
        vsf_evtq_t *old = __vsf_set_cur_evtq(&diff_evtqs[prio]);
        vsf_evtq_poll(&diff_evtqs[prio]);
        __vsf_set_cur_evtq(old);
    }
}

static void diff_pump_all(void)
{
    int guard = 64;
    while ((diff_swi_pending[DIFF_Q_KERNEL] || diff_swi_pending[DIFF_Q_GUI]) && (guard-- > 0)) {
        diff_pump(DIFF_Q_KERNEL);
        diff_pump(DIFF_Q_GUI);
    }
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

static vsf_tgui_t g_gui;
static vsf_tgui_evt_t g_evt_buf[8];

static void setup_gui(bool ignore_first_refresh)
{
    diff_kernel_reset();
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
        .priority = (vsf_prio_t)DIFF_Q_GUI,
        .is_ignore_first_refresh = ignore_first_refresh,
    };
    if (vk_tgui_init(&g_gui, &cfg) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL vk_tgui_init\n");
        exit(1);
    }
    diff_pump_all();
}

static int run_diff_suite(void)
{
    diff_kernel_reset();
    memset(&g_gui, 0, sizeof(g_gui));
    const vsf_tgui_cfg_t bad_cfg = {
        .evt_queue = { .ptr.obj_ptr = NULL, .s32_size = 0 },
        .priority = (vsf_prio_t)DIFF_Q_GUI,
    };
    if (vk_tgui_init(&g_gui, &bad_cfg) != VSF_ERR_INVALID_PARAMETER) {
        fprintf(stderr, "FAIL bad_cfg not rejected\n");
        return 1;
    }

    setup_gui(false);
    if (g_refresh_begin_calls != 1 || g_refresh_end_calls != 1) {
        fprintf(stderr, "FAIL initial refresh: begin=%d end=%d\n",
                g_refresh_begin_calls, g_refresh_end_calls);
        return 1;
    }
    if (vsf_tgui_actived_control_get(&g_gui) !=
        (const vsf_tgui_control_t *)&g_panel0.use_as__vsf_tgui_panel_t) {
        fprintf(stderr, "FAIL initial active control\n");
        return 1;
    }

    if (vk_tgui_set_root_container(&g_gui,
            &g_panel0.use_as__vsf_tgui_panel_t.use_as__vsf_tgui_root_container_t,
            false) != VSF_ERR_ALREADY_EXISTS) {
        fprintf(stderr, "FAIL duplicate set_root\n");
        return 1;
    }

    g_ll_ready_mode = 1;
    g_tiles_remaining = 2;
    g_refresh_begin_calls = 0;
    g_refresh_end_calls = 0;
    if (!vk_tgui_refresh_ex(&g_gui,
            (const vsf_tgui_control_t *)&g_panel0.btnA, NULL)) {
        fprintf(stderr, "FAIL refresh_ex enqueue\n");
        return 1;
    }
    diff_pump_all();
    if (g_refresh_begin_calls != 1 || g_refresh_end_calls != 0) {
        fprintf(stderr, "FAIL async ll_ready wait: begin=%d end=%d\n",
                g_refresh_begin_calls, g_refresh_end_calls);
        return 1;
    }
    vsf_tgui_low_level_refresh_ready(&g_gui);
    diff_pump_all();
    if (g_refresh_begin_calls != 3 || g_refresh_end_calls != 2) {
        fprintf(stderr, "FAIL multi-tile refresh: begin=%d end=%d\n",
                g_refresh_begin_calls, g_refresh_end_calls);
        return 1;
    }

    g_ll_ready_mode = 2;
    g_refresh_begin_calls = 0;
    g_refresh_end_calls = 0;
    vk_tgui_refresh(&g_gui);
    diff_pump_all();
    if (g_refresh_begin_calls != 1 || g_refresh_end_calls != 0) {
        fprintf(stderr, "FAIL refresh abort (-1): begin=%d end=%d\n",
                g_refresh_begin_calls, g_refresh_end_calls);
        return 1;
    }

    g_refresh_begin_calls = 0;
    vk_tgui_refresh_ex(&g_gui, (const vsf_tgui_control_t *)&g_panel1.btnA, NULL);
    diff_pump_all();
    if (g_refresh_begin_calls != 0) {
        fprintf(stderr, "FAIL cross-root refresh not ignored: begin=%d\n",
                g_refresh_begin_calls);
        return 1;
    }

    vsf_tgui_location_t locB = { .iX = 70, .iY = 20 };
    vsf_tgui_set_pointer_location(&g_gui, 0, &locB);
    diff_pump_all();
    if (vsf_tgui_pointed_control_get(&g_gui) !=
        (const vsf_tgui_control_t *)&g_panel0.btnB) {
        fprintf(stderr, "FAIL pointer move to btnB\n");
        return 1;
    }
    vsf_tgui_send_touch_evt(&g_gui, 0, locB, true, 0);
    diff_pump_all();
    if (vsf_tgui_actived_control_get(&g_gui) !=
        (const vsf_tgui_control_t *)&g_panel0.btnB) {
        fprintf(stderr, "FAIL pointer down on btnB after move\n");
        return 1;
    }
    vsf_tgui_send_touch_evt(&g_gui, 0, locB, false, 10);
    diff_pump_all();

    if (vk_tgui_set_root_container(&g_gui,
            &g_panel1.use_as__vsf_tgui_panel_t.use_as__vsf_tgui_root_container_t,
            true) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL switch root to panel1\n");
        return 1;
    }
    diff_pump_all();
    if (vsf_tgui_actived_control_get(&g_gui) !=
        (const vsf_tgui_control_t *)&g_panel1.use_as__vsf_tgui_panel_t) {
        fprintf(stderr, "FAIL switch root active control\n");
        return 1;
    }

    int sent = 0;
    for (int i = 0; i < 32; i++) {
        if (vk_tgui_update(&g_gui, (const vsf_tgui_control_t *)&g_panel1.btnA)) {
            sent++;
        } else {
            break;
        }
    }
    if (sent == 0 || sent >= 32) {
        fprintf(stderr, "FAIL queue backpressure: sent=%d\n", sent);
        return 1;
    }
    diff_pump_all();
    if (!vk_tgui_update(&g_gui, (const vsf_tgui_control_t *)&g_panel1.btnA)) {
        fprintf(stderr, "FAIL enqueue after drain\n");
        return 1;
    }
    diff_pump_all();

    vsf_tgui_region_t r1 = { .tLocation = { 0, 0 }, .tSize = { 20, 20 } };
    vsf_tgui_region_t r2 = { .tLocation = { 10, 10 }, .tSize = { 20, 20 } };
    vsf_tgui_region_t out = { 0 };
    if (!vsf_tgui_region_intersect(&out, &r1, &r2) ||
        out.iX != 10 || out.iY != 10 || out.iWidth != 10 || out.iHeight != 10) {
        fprintf(stderr, "FAIL region_intersect\n");
        return 1;
    }

    printf("tgui_diff: PASS (queue_cap=%d, all scenarios verified)\n", sent);
    return 0;
}

static int repro_pointer_down_stale(void)
{
    setup_gui(true);
    vsf_tgui_location_t locB = { .iX = 70, .iY = 20 };
    vsf_tgui_send_touch_evt(&g_gui, 0, locB, true, 0);
    diff_pump_all();
    const vsf_tgui_control_t *act = vsf_tgui_actived_control_get(&g_gui);
    if (act != (const vsf_tgui_control_t *)&g_panel0.btnB) {
        fprintf(stderr, "FAIL: touch down at (70,20) did not activate btnB (act=%p)\n", (const void *)act);
        return 1;
    }
    return 0;
}

static int repro_depose_dangling_focus(void)
{
    setup_gui(true);
    if (vk_tgui_close_root_container(&g_gui) != VSF_ERR_NONE) {
        return 1;
    }
    diff_pump_all();
    const vsf_tgui_control_t *act = vsf_tgui_actived_control_get(&g_gui);
    const vsf_tgui_control_t *ptr = vsf_tgui_pointed_control_get(&g_gui);
    if (act != NULL || ptr != NULL) {
        fprintf(stderr, "FAIL: after close_root_container, actived=%p pointed=%p\n",
                (const void *)act, (const void *)ptr);
        return 1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--repro-pointer-down-stale") == 0) {
        return repro_pointer_down_stale();
    }
    if (argc > 1 && strcmp(argv[1], "--repro-depose-dangling-focus") == 0) {
        return repro_depose_dangling_focus();
    }
    return run_diff_suite();
}
