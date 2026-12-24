/* @acsl-json {"unit": "component_ui_tgui", "description": "TinyGUI depose focus cleanup, update focus hit-test, and refresh_dirty WP/RTE + mutants", "mode": "wp", "cpp_args": ["-DVSF_ACSL_TGUI=1", "-Itest/spec/acsl/component/ui/tgui"], "wp_args": ["-acsl-import", "test/spec/acsl/component/ui/tgui/vsf_tgui_contracts.acsl", "-wp-rte", "-wp-model", "Typed+cast"], "functions": ["__vk_tgui_depose_top_container", "__vk_tgui_update_focus", "vsf_tgui_actived_control_get", "vsf_tgui_pointed_control_get", "vk_tgui_refresh_dirty"], "provers": "qed,alt-ergo,z3", "timeout": 15, "mutants": [{"name": "depose_dangling_focus", "file": "source/component/ui/tgui/vsf_tgui.c", "old": "        if (top_ptr == this.root_node_ptr) {\n            this.root_node_ptr = NULL;\n            this.Activated.current_ptr = NULL;\n            this.Activated.previous_ptr = NULL;\n#if VSF_TGUI_CFG_SUPPORT_MOUSE_LIKE_EVENTS == ENABLED\n            this.pointer_above.current_ptr = NULL;\n            this.pointer_above.previous_ptr = NULL;\n#endif\n        }", "new": "        if (top_ptr == this.root_node_ptr) {\n            this.root_node_ptr = NULL;\n        }"}, {"name": "update_focus_stale_drop", "file": "source/component/ui/tgui/vsf_tgui.c", "old": "bool __vk_tgui_update_focus(vsf_tgui_t* gui_ptr, bool exit_on_empty)\n{\n    //! check new target of activation\n    gui_ptr->consumer.param.node_ptr = vsf_msgt_shoot_node(", "new": "bool __vk_tgui_update_focus(vsf_tgui_t* gui_ptr, bool exit_on_empty)\n{\n    if (exit_on_empty) { return true; }\n    gui_ptr->consumer.param.node_ptr = vsf_msgt_shoot_node("}]} */
#define __VSF_TGUI_CONTROLS_CONTROL_CLASS_INHERIT
#define __VSF_TGUI_CLASS_IMPLEMENT
#include "component/ui/tgui/vsf_tgui_cfg.h"
#include "component/ui/tgui/view/template/vsf_tgui_v_type.h"
#include "utilities/ooc_class.h"

/* Avoid multi-level PLOOC union aliasing inside msg_tree/tgui containers and
 * vsf_tgui_t so Frama-C WP Typed+cast reasons directly over struct fields. */
#undef __IMPLEMENT_EX
#define __IMPLEMENT_EX(__TYPE, __NAME) __TYPE __NAME;

declare_class(vsf_tgui_t)
#include "component/ui/tgui/controls/vsf_tgui_controls.h"
#include "component/ui/tgui/view/vsf_tgui_v.h"
#include "component/ui/tgui/port/vsf_tgui_port.h"
#include "component/ui/tgui/vsf_tgui.h"

/* Eliminate PLOOC's dead 0-iteration `for (_ = src; NULL != _; _ = NULL)` loop
 * emitted by class_internal(..., this_ptr, ...) which has no loop invariant. */
#undef __with_class
#define __with_class(__type, __src, ...)

/*@ ghost extern uint32_t vsf_acsl_tgui_dfs_calls; */
/*@ ghost extern uint32_t vsf_acsl_tgui_bprop_calls; */
/*@ ghost extern const vsf_msgt_node_t *vsf_acsl_tgui_shoot_result; */
/*@ ghost extern uintptr_t vsf_acsl_tgui_last_bullet; */

extern const i_msg_tree_node_t c_tControlInterfaces[__VSF_TGUI_COMPONENT_TYPE_NUM];

/*@ terminates \true;
    exits \false;
    assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_eda_post_evt(vsf_eda_t *eda_ptr, vsf_evt_t evt);

/*@ terminates \true;
    exits \false;
    assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t vsf_eda_set_evthandler(vsf_eda_t *eda_ptr, vsf_eda_evthandler_t evthandler);

/*@ terminates \true;
    exits \false;
    assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t __vsf_eda_init(vsf_eda_t *eda_ptr, vsf_prio_t priority, vsf_eda_feature_t feature);

/*@ terminates \true;
    exits \false;
    assigns \nothing;
    ensures \result == \false;
*/
extern bool __vsf_eda_return(uintptr_t return_value);

/*@ terminates \true;
    exits \false;
    assigns \nothing;
*/
extern void vsf_msgt_init(vsf_msgt_t *msg_tree_ptr, const vsf_msgt_cfg_t *cfg_ptr);

/*@ terminates \true;
    exits \false;
    assigns vsf_acsl_tgui_last_bullet;
    ensures vsf_acsl_tgui_last_bullet == bullet_info;
    ensures \result == vsf_acsl_tgui_shoot_result;
*/
extern const vsf_msgt_node_t *vsf_msgt_shoot_node(vsf_msgt_t *msg_tree_ptr,
                                                  const vsf_msgt_node_t *root_ptr,
                                                  uintptr_t bullet_info);

/*@ terminates \true;
    exits \false;
    assigns vsf_acsl_tgui_bprop_calls;
    ensures vsf_acsl_tgui_bprop_calls == \old(vsf_acsl_tgui_bprop_calls) + 1u;
    ensures \result == fsm_rt_cpl;
*/
extern fsm_rt_t vsf_msgt_backward_propagate_msg(vsf_msgt_t *msg_tree_ptr,
                                                const vsf_msgt_node_t *node_ptr,
                                                vsf_msgt_msg_t *msg_ptr);

/*@ terminates \true;
    exits \false;
    assigns \nothing;
    ensures \result == \null;
*/
extern const vsf_msgt_node_t *vsf_msgt_backward_propagate_msg_get_last_node(vsf_msgt_t *msg_tree_ptr);

/*@ terminates \true;
    exits \false;
    assigns \nothing;
*/
extern void vsf_msgt_forward_propagate_msg_dfs_init(vsf_msgt_t *msg_tree_ptr);

/*@ terminates \true;
    exits \false;
    assigns vsf_acsl_tgui_dfs_calls;
    ensures vsf_acsl_tgui_dfs_calls == \old(vsf_acsl_tgui_dfs_calls) + 1u;
    ensures \result == fsm_rt_cpl;
*/
extern fsm_rt_t vsf_msgt_forward_propagate_msg_dfs(vsf_msgt_t *msg_tree_ptr,
                                                   const vsf_msgt_node_t *root_ptr,
                                                   vsf_msgt_msg_t *msg_ptr);

/*@ terminates \true;
    exits \false;
    assigns \nothing;
*/
extern void vsf_msgt_forward_propagate_msg_pre_order_traversal_init(vsf_msgt_t *msg_tree_ptr,
                                                                    bool is_support_container);

/*@ terminates \true;
    exits \false;
    assigns \nothing;
*/
extern void vsf_msgt_forward_propagate_msg_pre_order_traversal_setting(vsf_msgt_t *msg_tree_ptr,
                                                                       bool is_support_container);

/*@ terminates \true;
    exits \false;
    assigns \nothing;
    ensures \result == fsm_rt_cpl;
*/
extern fsm_rt_t vsf_msgt_forward_propagate_msg_pre_order_traversal(vsf_msgt_t *msg_tree_ptr,
                                                                   const vsf_msgt_node_t *root_ptr,
                                                                   vsf_msgt_msg_t *msg_ptr,
                                                                   uint_fast8_t u8_status_mask);

/*@ terminates \true;
    exits \false;
    assigns \nothing;
    ensures \result == \null;
*/
extern const vsf_tgui_root_container_t *vk_tgui_control_get_top(const vsf_tgui_control_t *control_ptr);

/*@ terminates \true;
    exits \false;
    assigns \nothing;
    ensures \result == \false;
*/
extern bool vsf_tgui_control_get_visible_region(const vsf_tgui_control_t *control_ptr,
                                                vsf_tgui_region_t *region_ptr);

/*@ terminates \true;
    exits \false;
    assigns \nothing;
    ensures \result == \null;
*/
extern vsf_tgui_region_t *vsf_tgui_v_refresh_loop_begin(vsf_tgui_t *gui_ptr,
                                                        const vsf_tgui_region_t *planned_region_ptr);

/*@ terminates \true;
    exits \false;
    assigns \nothing;
    ensures \result == \false;
*/
extern bool vsf_tgui_v_refresh_loop_end(vsf_tgui_t *gui_ptr);

#include "component/ui/tgui/vsf_tgui.c"
