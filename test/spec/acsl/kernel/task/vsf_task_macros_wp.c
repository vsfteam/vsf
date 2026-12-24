/* @acsl-json {"unit": "kernel_task_macros", "description": "Kernel __vsf_eda_return root-frame evthandler restore, vsf_pt_yield, vsf_fsm_begin/end, privilege_body, and vsf_task_call_sub WP/RTE + revert-source mutants", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/kernel"], "wp_args": ["-acsl-import", "test/spec/acsl/kernel/task/vsf_task_macros.acsl", "-wp-rte", "-wp-split", "-wp-par", "8", "-wp-model", "Typed+cast"], "functions": ["__vsf_eda_yield", "__vsf_eda_return", "vsf_acsl_pt_yield_step", "vsf_acsl_fsm_be_step", "vsf_acsl_task_call_sub_step"], "provers": "qed,alt-ergo,z3", "timeout": 35, "mutants": [{"name": "revert_root_frame_evthandler_restore", "file": "source/kernel/vsf_eda.c", "old": "                pthis->flag.feature = frame->state.feature;\n                pthis->fn.evthandler = frame->fn.evthandler;\n                vsf_eda_free_frame(frame);", "new": "                pthis->flag.feature = frame->state.feature;\n                vsf_eda_free_frame(frame);"}, {"name": "revert_pt_yield_return", "file": "source/kernel/task/vsf_pt.h", "old": "#define vsf_pt_yield()              vsf_pt_entry(__vsf_eda_yield(); return ;)", "new": "#define vsf_pt_yield()              vsf_pt_entry(__vsf_eda_yield();)"}]} */
#define VSF_KERNEL_CFG_EDA_SUPPORT_SUB_CALL         ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TASK             ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_PT               ENABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_SIMPLE_FSM       ENABLED
#define VSF_KERNEL_CFG_EDA_SUBCALL_HAS_RETURN_VALUE ENABLED
#define VSF_KERNEL_CFG_EDA_FAST_SUB_CALL            DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_TIMER            DISABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER       DISABLED
#define VSF_KERNEL_CFG_EDA_SUPPORT_ON_TERMINATE     DISABLED
#include "kernel_wp_common.h"
#include "kernel/task/vsf_pt.h"
#include "kernel/task/vsf_fsm.h"
#include "kernel/task/vsf_task.h"

/*@ assigns \nothing;
    ensures \result == vsf_os_evtq_lookup((integer)priority);
*/
extern vsf_evtq_t *__vsf_os_evtq_get(vsf_prio_t priority);

/*@ requires \valid(pthis);
    assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t __vsf_os_evtq_set_priority(vsf_evtq_t *pthis, vsf_prio_t priority);

/*@ requires \valid(pthis);
    assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t __vsf_os_evtq_activate(vsf_evtq_t *pthis);

/*@ requires \valid(pthis);
    assigns \nothing;
    ensures \result == VSF_ERR_NONE;
*/
extern vsf_err_t __vsf_os_evtq_init(vsf_evtq_t *pthis);

/*@ requires \valid_read(pthis);
    assigns \nothing;
*/
extern vsf_prio_t __vsf_os_evtq_get_priority(vsf_evtq_t *pthis);

/*@ requires \valid(eda);
    assigns \nothing;
*/
extern void vsf_evtq_on_eda_init(vsf_eda_t *eda);

/*@ requires \valid(eda);
    assigns \nothing;
*/
extern void vsf_evtq_on_eda_fini(vsf_eda_t *eda);

/*@ requires \valid(eda);
    assigns \nothing;
    ensures \result == VSF_ERR_NONE || \result == VSF_ERR_FAIL;
*/
extern vsf_err_t vsf_evtq_post_evt_ex(vsf_eda_t *eda, vsf_evt_t evt, bool force);

/*@ requires \valid(eda);
    assigns \nothing;
    ensures \result == VSF_ERR_NONE || \result == VSF_ERR_FAIL;
*/
extern vsf_err_t vsf_evtq_post_evt(vsf_eda_t *eda, vsf_evt_t evt);

/*@ requires \valid(eda);
    assigns \nothing;
    ensures \result == VSF_ERR_NONE || \result == VSF_ERR_FAIL;
*/
extern vsf_err_t vsf_evtq_post_msg(vsf_eda_t *eda, void *msg);

/*@ requires \valid(eda);
    assigns \nothing;
    ensures \result == VSF_ERR_NONE || \result == VSF_ERR_FAIL;
*/
extern vsf_err_t vsf_evtq_post_evt_msg(vsf_eda_t *eda, vsf_evt_t evt, void *msg);

/*@ assigns \nothing; */
extern void vsf_evtq_clean_evt(vsf_evt_t evt);

/*@ assigns \nothing; */
extern void vsf_kernel_err_report(enum vsf_kernel_error_t err);

/*@ requires \valid(this_ptr);
    requires \valid(node);
    requires \separated(this_ptr, node);
    assigns this_ptr->head, this_ptr->tail, node->prev, node->next;
*/
extern void __vsf_dlist_add_to_tail_imp(vsf_dlist_t *this_ptr, vsf_dlist_node_t *node);

/*@ requires \valid(this_ptr);
    requires \valid(node_nxt);
    requires \valid(node);
    requires \separated(this_ptr, node_nxt, node);
    assigns this_ptr->head, node_nxt->prev, node->prev, node->next;
*/
extern void __vsf_dlist_insert_before_imp(vsf_dlist_t *this_ptr, vsf_dlist_node_t *node_nxt, vsf_dlist_node_t *node);

/*@ requires \valid(this_ptr);
    requires \valid(node);
    requires \separated(this_ptr, node);
    assigns this_ptr->head, this_ptr->tail, node->prev, node->next;
*/
extern void __vsf_dlist_remove_imp(vsf_dlist_t *this_ptr, vsf_dlist_node_t *node);

/*@ requires \valid(this_ptr);
    assigns this_ptr->head, this_ptr->tail;
    ensures \result == \null || \valid(\result);
*/
extern vsf_dlist_node_t *__vsf_dlist_remove_head_imp(vsf_dlist_t *this_ptr);

/*@ assigns \nothing;
    ensures \result == \null || \valid(\result);
*/
extern __vsf_eda_frame_t *vsf_eda_new_frame(size_t local_size);

extern void vsf_eda_free_frame(__vsf_eda_frame_t *frame);

/*@ assigns \nothing; */
extern void __vsf_eda_task_evthandler_process_return_value(vsf_eda_t *pthis, vsf_evt_t evt);

#include "kernel/vsf_eda.c"

typedef struct vsf_acsl_pt_state_t {
    uint_fast8_t fsm_state;
    uint8_t before_ran;
    uint8_t after_ran;
    bool done;
} vsf_acsl_pt_state_t;

void vsf_acsl_pt_yield_step(vsf_acsl_pt_state_t *vsf_pthis, vsf_evt_t evt)
{
    (void)evt;
    vsf_pt_begin();
    vsf_this.before_ran = 1u;
    vsf_pt_yield();
    vsf_this.after_ran = 1u;
    vsf_this.done = true;
    vsf_pt_end();

typedef struct vsf_acsl_fsm_state_t {
    uint_fast8_t fsm_state;
    uint8_t trace;
    bool done;
} vsf_acsl_fsm_state_t;

fsm_rt_t vsf_acsl_fsm_be_step(vsf_acsl_fsm_state_t *vsf_pthis, vsf_evt_t evt)
{
    {
        vsf_task_begin();
        if (NULL == vsf_pthis) {
            return fsm_rt_err;
        }
        vsf_fsm_begin()
        vsf_state(1,
            vsf_this.trace |= 0x01u;
            transfer_to(2);
        )
        vsf_state(2,
            vsf_this.trace |= 0x02u;
            vsf_this.done = true;
            vsf_fsm_cpl();
        )
    vsf_fsm_end()

fsm_rt_t vsf_acsl_fsm_priv_step(vsf_acsl_fsm_state_t *vsf_pthis, vsf_evt_t evt)
{
    {
        vsf_task_begin();
        if (NULL == vsf_pthis) {
            return fsm_rt_err;
        }
        privilege_body(
        vsf_state(1,
            vsf_this.trace |= 0x10u;
            transfer_to(2);
        )
        vsf_state(2,
            vsf_this.trace |= 0x20u;
            vsf_this.done = true;
            vsf_fsm_cpl();
        )
    )

void vsf_acsl_dummy_sub_entry(uintptr_t target, vsf_evt_t evt)
{
    (void)target;
    (void)evt;
}

fsm_rt_t vsf_acsl_task_call_sub_step(uint8_t *called, void *target)
{
    vsf_task_call_sub(vsf_acsl_dummy_sub_entry, target);
    *called = 1u;
    return fsm_rt_cpl;
}
