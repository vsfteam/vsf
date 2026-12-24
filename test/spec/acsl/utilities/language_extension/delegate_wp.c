/* @acsl-json {"unit": "utilities_delegate", "description": "Event delegate init, registration, block-list, and dispatch WP/RTE + mutants", "mode": "wp", "cpp_args": ["-Isource/utilities/language_extension"], "wp_args": ["-ulevel", "1", "-acsl-import", "test/spec/acsl/utilities/language_extension/delegate_calls.acsl,test/spec/acsl/utilities/language_extension/delegate_proof.acsl", "-wp-rte", "-rte-no-pointer-call", "-wp-model", "Typed"], "functions": ["delegate_init", "delegate_handler_init", "search_list", "register_delegate_handler", "__move_to_block_list", "invoke_delegate"], "provers": "qed,alt-ergo,z3", "timeout": 12, "mutants": [{"name": "delegate_handler_init_null_deref", "file": "source/utilities/language_extension/delegate.c", "old": "    if (NULL == handler_ptr || NULL == routine_fn) {\n        return NULL;\n    }", "new": "    if (NULL == routine_fn) {\n        return NULL;\n    }"}, {"name": "delegate_move_omit_block_link", "file": "source/utilities/language_extension/delegate.c", "old": "    hnd_ptr->next_ptr = vsf_this.blocked_list_ptr;\n    vsf_this.blocked_list_ptr = (delegate_handler_t *)hnd_ptr;", "new": "    vsf_this.blocked_list_ptr = (delegate_handler_t *)hnd_ptr;"}]} */
#define __OOC_CPP__
#define __VSF_DELEGATE_CLASS_IMPLEMENT
#include "utilities/language_extension/delegate.h"

typedef delegate_t __delegate_t;
typedef delegate_handler_t __delegate_handler_t;

#undef class_internal
#define class_internal(__src, __des, __type)                                    \
    class(__type) *(__des) = (class(__type) *)(__src)

/*@ assigns \nothing; */
extern fsm_rt_t delegate_proof_handler(void *arg_ptr, void *param_ptr);

/*@ requires event_ptr != \null &&
             ((__delegate_t *)event_ptr)->event_ptr == \null &&
             ((__delegate_t *)event_ptr)->blocked_list_ptr != \null ==>
             (((__delegate_handler_t *)(((__delegate_t *)event_ptr)->blocked_list_ptr))->handler_fn == \null ||
              ((__delegate_handler_t *)(((__delegate_t *)event_ptr)->blocked_list_ptr))->handler_fn == &delegate_proof_handler);
    requires event_ptr != \null &&
             ((__delegate_t *)event_ptr)->event_ptr != \null &&
             *(((__delegate_t *)event_ptr)->handler_pptr) != \null ==>
             (((__delegate_handler_t *)(*(((__delegate_t *)event_ptr)->handler_pptr)))->handler_fn == \null ||
              ((__delegate_handler_t *)(*(((__delegate_t *)event_ptr)->handler_pptr)))->handler_fn == &delegate_proof_handler);
*/
fsm_rt_t invoke_delegate(delegate_t *event_ptr, void *param_ptr);

#include "utilities/language_extension/delegate.c"
