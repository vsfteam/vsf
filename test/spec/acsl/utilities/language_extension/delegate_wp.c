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
