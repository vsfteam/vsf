/* @cbmc-json {"cfg_dir": "test/spec/cbmc/component/ui/tgui", "sources": ["source/utilities/template/vsf_queue.c"], "flags": ["-std=gnu11"], "unwind": 4, "lower_plooc": true, "mutants": [{"name": "pointer_down_stale_input", "file": "source/component/ui/tgui/vsf_tgui.c", "find": "                if (VSF_TGUI_EVT_POINTER_DOWN == msg) {\n                    if (    (vsf_this.event.PointerEvt.idx >= 0)\n                        &&  (vsf_this.event.PointerEvt.idx < (int_fast8_t)dimof(gui_ptr->input.current))) {\n                        gui_ptr->input.current[vsf_this.event.PointerEvt.idx] = vsf_this.event.PointerEvt.use_as__vsf_tgui_location_t;\n                    }\n\n                    if (!__vk_tgui_update_focus(gui_ptr, true)) {", "replace": "                if (VSF_TGUI_EVT_POINTER_DOWN == msg) {\n\n                    if (!__vk_tgui_update_focus(gui_ptr, true)) {"}, {"name": "depose_dangling_focus", "file": "source/component/ui/tgui/vsf_tgui.c", "find": "        if (top_ptr == this.root_node_ptr) {\n            this.root_node_ptr = NULL;\n            this.Activated.current_ptr = NULL;\n            this.Activated.previous_ptr = NULL;\n#if VSF_TGUI_CFG_SUPPORT_MOUSE_LIKE_EVENTS == ENABLED\n            this.pointer_above.current_ptr = NULL;\n            this.pointer_above.previous_ptr = NULL;\n#endif\n        }", "replace": "        if (top_ptr == this.root_node_ptr) {\n            this.root_node_ptr = NULL;\n        }"}]} */
/* Direct-link CBMC proof for real VSF component/ui/tgui/vsf_tgui.c:
 * verifies (1) VSF_TGUI_EVT_POINTER_DOWN updates gui_ptr->input.current[idx]
 * before __vk_tgui_update_focus() so hit-testing uses the new touch coordinates
 * rather than stale input.current[0] (and bounds-checks idx), and
 * (2) __vk_tgui_depose_top_container() clears Activated and pointer_above
 * current_ptr/previous_ptr when deposing the active root container. */

#define __VSF_TGUI_CONTROLS_CONTROL_CLASS_INHERIT
#define __VSF_TGUI_CLASS_IMPLEMENT
#include "component/ui/tgui/vsf_tgui_cfg.h"
#include "component/ui/tgui/view/template/vsf_tgui_v_type.h"
#include "utilities/ooc_class.h"
declare_class(vsf_tgui_t)
#include "component/ui/tgui/controls/vsf_tgui_controls.h"
#include "component/ui/tgui/view/vsf_tgui_v.h"
#include "component/ui/tgui/port/vsf_tgui_port.h"

/* Avoid multi-level PLOOC union byte_extract explosion inside vsf_tgui_t and
 * __vsf_tgui_evt_shooter_t while preserving exact layout for CBMC. */
#undef __IMPLEMENT_EX
#define __IMPLEMENT_EX(__TYPE, __NAME) __TYPE __NAME;

#include "component/ui/tgui/vsf_tgui.h"

/* Minimal deterministic stubs for kernel/msgt/control externs called by vsf_tgui.c. */
static vsf_tgui_control_t g_cbmc_ctrl_a;
static vsf_tgui_control_t g_cbmc_ctrl_b;
static vsf_tgui_root_container_t g_cbmc_root;

const i_msg_tree_node_t c_tControlInterfaces[__VSF_TGUI_COMPONENT_TYPE_NUM] = { 0 };

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0u;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state)
{
    return state;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *eda_ptr, vsf_evt_t evt)
{
    (void)eda_ptr;
    (void)evt;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_set_evthandler(vsf_eda_t *eda_ptr, vsf_eda_evthandler_t evthandler)
{
    (void)eda_ptr;
    (void)evthandler;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *eda_ptr, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)eda_ptr;
    (void)priority;
    (void)feature;
    return VSF_ERR_NONE;
}

bool __vsf_eda_return(uintptr_t return_value)
{
    (void)return_value;
    return false;
}

void vsf_msgt_init(vsf_msgt_t *msg_tree_ptr, const vsf_msgt_cfg_t *cfg_ptr)
{
    (void)msg_tree_ptr;
    (void)cfg_ptr;
}

const vsf_msgt_node_t *vsf_msgt_shoot_node(vsf_msgt_t *msg_tree_ptr,
                                           const vsf_msgt_node_t *root_ptr,
                                           uintptr_t bullet_info)
{
    (void)msg_tree_ptr;
    if (root_ptr == NULL || bullet_info == 0u) {
        return NULL;
    }
    const vsf_tgui_location_t *loc = (const vsf_tgui_location_t *)bullet_info;
    if (loc->iX < 50) {
        return &g_cbmc_ctrl_a.use_as__vsf_msgt_node_t;
    }
    return &g_cbmc_ctrl_b.use_as__vsf_msgt_node_t;
}

fsm_rt_t vsf_msgt_backward_propagate_msg(vsf_msgt_t *msg_tree_ptr,
                                         const vsf_msgt_node_t *node_ptr,
                                         vsf_msgt_msg_t *msg_ptr)
{
    (void)msg_tree_ptr;
    (void)node_ptr;
    (void)msg_ptr;
    return fsm_rt_cpl;
}

const vsf_msgt_node_t *vsf_msgt_backward_propagate_msg_get_last_node(vsf_msgt_t *msg_tree_ptr)
{
    (void)msg_tree_ptr;
    return &g_cbmc_ctrl_b.use_as__vsf_msgt_node_t;
}

void vsf_msgt_forward_propagate_msg_dfs_init(vsf_msgt_t *msg_tree_ptr)
{
    (void)msg_tree_ptr;
}

fsm_rt_t vsf_msgt_forward_propagate_msg_dfs(vsf_msgt_t *msg_tree_ptr,
                                            const vsf_msgt_node_t *root_ptr,
                                            vsf_msgt_msg_t *msg_ptr)
{
    (void)msg_tree_ptr;
    (void)root_ptr;
    (void)msg_ptr;
    return fsm_rt_cpl;
}

const vsf_tgui_root_container_t *vk_tgui_control_get_top(const vsf_tgui_control_t *control_ptr)
{
    (void)control_ptr;
    return &g_cbmc_root;
}

void vsf_msgt_forward_propagate_msg_pre_order_traversal_init(vsf_msgt_t *msg_tree_ptr,
                                                             bool is_support_container)
{
    (void)msg_tree_ptr;
    (void)is_support_container;
}

void vsf_msgt_forward_propagate_msg_pre_order_traversal_setting(vsf_msgt_t *msg_tree_ptr,
                                                                bool is_support_container)
{
    (void)msg_tree_ptr;
    (void)is_support_container;
}

fsm_rt_t vsf_msgt_forward_propagate_msg_pre_order_traversal(vsf_msgt_t *msg_tree_ptr,
                                                            const vsf_msgt_node_t *root_ptr,
                                                            vsf_msgt_msg_t *msg_ptr,
                                                            uint_fast8_t u8_status_mask)
{
    (void)msg_tree_ptr;
    (void)root_ptr;
    (void)msg_ptr;
    (void)u8_status_mask;
    return fsm_rt_cpl;
}

bool vsf_tgui_control_get_visible_region(const vsf_tgui_control_t *control_ptr,
                                         vsf_tgui_region_t *region_ptr)
{
    (void)control_ptr;
    (void)region_ptr;
    return false;
}

vsf_tgui_region_t *vsf_tgui_v_refresh_loop_begin(vsf_tgui_t *gui_ptr,
                                                 const vsf_tgui_region_t *planned_region_ptr)
{
    (void)gui_ptr;
    (void)planned_region_ptr;
    return NULL;
}

bool vsf_tgui_v_refresh_loop_end(vsf_tgui_t *gui_ptr)
{
    (void)gui_ptr;
    return false;
}

#include "component/ui/tgui/vsf_tgui.c"

extern int16_t nondet_int16(void);
extern int8_t nondet_int8(void);
extern bool nondet_bool(void);

static vsf_tgui_t g_cbmc_gui;
static vsf_tgui_evt_t g_cbmc_evt_buf[2];

static void init_cbmc_gui(vsf_tgui_t *gui, vsf_tgui_evt_t *evt_buf, size_t buf_bytes)
{
    g_cbmc_root.use_as__vsf_tgui_container_t.use_as__vsf_msgt_container_t
        .use_as__vsf_msgt_node_t.Attribute._.is_top = true;

    vsf_rng_buf_prepare(__vsf_tgui_evt_queue_t, &gui->msg_queue, evt_buf, (int_fast32_t)buf_bytes);
    gui->consumer.param.queue_ptr = &gui->msg_queue;
    gui->consumer.param.msg_tree_ptr = &gui->use_as__vsf_msgt_t;
    gui->consumer.param.root_node_ptr = &g_cbmc_root;
    gui->consumer.param.Activated.current_ptr = &g_cbmc_ctrl_a;
    gui->consumer.param.Activated.previous_ptr = &g_cbmc_ctrl_b;
    gui->consumer.param.pointer_above.current_ptr = &g_cbmc_ctrl_a;
    gui->consumer.param.pointer_above.previous_ptr = &g_cbmc_ctrl_b;
    /* Advance PT state past initial vsf_pt_begin() root_node_ptr=NULL to wait-for-evt loop. */
    gui->consumer.param.fsm_state = 1u;
}

static void proof_pointer_down_updates_input_and_focus(void)
{
    vsf_tgui_t *gui = &g_cbmc_gui;
    init_cbmc_gui(gui, g_cbmc_evt_buf, sizeof(g_cbmc_evt_buf));

    /* Stale input.current[0] points at btnA (0,0), while touch-down arrives at btnB (x >= 50). */
    gui->input.current[0].iX = 0;
    gui->input.current[0].iY = 0;
    gui->input.current[1].iX = 0;
    gui->input.current[1].iY = 0;

    int16_t x = nondet_int16();
    int16_t y = nondet_int16();
    __CPROVER_assume(x >= 50 && x < 100);
    __CPROVER_assume(y >= 0 && y < 60);

    int8_t idx = nondet_int8();
    __CPROVER_assume(idx >= -1 && idx <= 2);

    vsf_tgui_evt_t ev = {
        .PointerEvt = {
            .msg = VSF_TGUI_EVT_POINTER_DOWN,
            .target_ptr = NULL,
            .iX = x,
            .iY = y,
            .idx = idx,
        },
    };
    __CPROVER_assert(vk_tgui_send_message(gui, ev), "enqueue pointer down");

    /* Run one PT step with VSF_TGUI_MSG_AVAILABLE; second iteration parks on empty queue. */
    vsf_pt_func(__vsf_tgui_evt_shooter_t)(&gui->consumer, VSF_TGUI_MSG_AVAILABLE);

    if (idx == 0) {
        __CPROVER_assert(gui->input.current[0].iX == x && gui->input.current[0].iY == y,
                         "POINTER_DOWN updates input.current[0] before hit-testing");
        __CPROVER_assert(vsf_tgui_pointed_control_get(gui) == &g_cbmc_ctrl_b,
                         "POINTER_DOWN updates pointer_above to btnB");
        __CPROVER_assert(vsf_tgui_actived_control_get(gui) == &g_cbmc_ctrl_b,
                         "POINTER_DOWN activates btnB instead of stale btnA");
    } else if (idx == 1) {
        __CPROVER_assert(gui->input.current[1].iX == x && gui->input.current[1].iY == y,
                         "POINTER_DOWN updates input.current[1] for finger 1");
        __CPROVER_assert(vsf_tgui_actived_control_get(gui) == &g_cbmc_ctrl_a,
                         "finger 1 POINTER_DOWN leaves Activated unchanged");
    } else {
        __CPROVER_assert(gui->input.current[0].iX == 0 && gui->input.current[1].iX == 0,
                         "out-of-range pointer idx does not clobber input.current");
    }
}

static void proof_depose_clears_focus_pointers(void)
{
    vsf_tgui_t *gui = &g_cbmc_gui;
    init_cbmc_gui(gui, g_cbmc_evt_buf, sizeof(g_cbmc_evt_buf));
    g_cbmc_root.gui_ptr = gui;

    __vk_tgui_depose_top_container(gui, &g_cbmc_root, NULL);

    __CPROVER_assert(g_cbmc_root.gui_ptr == NULL, "top_ptr->gui_ptr cleared");
    __CPROVER_assert(gui->consumer.param.root_node_ptr == NULL, "root_node_ptr cleared");
    __CPROVER_assert(vsf_tgui_actived_control_get(gui) == NULL,
                     "Activated.current_ptr cleared on depose");
    __CPROVER_assert(gui->consumer.param.Activated.previous_ptr == NULL,
                     "Activated.previous_ptr cleared on depose");
    __CPROVER_assert(vsf_tgui_pointed_control_get(gui) == NULL,
                     "pointer_above.current_ptr cleared on depose");
    __CPROVER_assert(gui->consumer.param.pointer_above.previous_ptr == NULL,
                     "pointer_above.previous_ptr cleared on depose");
}

int main(void)
{
    if (nondet_bool()) {
        proof_pointer_down_updates_input_and_focus();
    } else {
        proof_depose_clears_focus_pointers();
    }
    return 0;
}
