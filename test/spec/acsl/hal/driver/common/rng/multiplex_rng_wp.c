/* @acsl-json {"units": [{"unit": "hal_multiplex_rng", "description": "HAL multiplex RNG fini detach and callback drain WP/RTE + mutant", "mode": "wp", "wp_args": ["-acsl-import", "test/spec/acsl/hal/driver/common/rng/multiplex_rng_calls.acsl,test/spec/acsl/hal/driver/common/rng/multiplex_rng_contracts.acsl", "-wp-rte", "-wp-no-volatile", "-wp-par", "4", "-wp-model", "Typed+cast"], "functions": ["__m_rng_queue_remove", "__m_rng_start_request", "__m_rng_start_or_drain", "__rng_on_ready_handler", "vsf_multiplex_rng_fini", "vsf_multiplex_rng_capability", "vsf_multiplex_rng_ctrl"], "provers": "qed,alt-ergo,z3", "timeout": 8, "mutants": [{"name": "mrng_fini_no_detach", "file": "source/hal/driver/common/rng/multiplex_rng.c", "old": "        if (multiplexer->req_m_rng == m_rng_ptr) {\n            multiplexer->req_m_rng = NULL;\n        }", "new": "        (void)m_rng_ptr;"}]}, {"unit": "hal_multiplex_rng_gen", "description": "HAL multiplex RNG generate_request reentry guard WP/RTE + mutant", "mode": "wp", "wp_args": ["-acsl-import", "test/spec/acsl/hal/driver/common/rng/multiplex_rng_calls.acsl,test/spec/acsl/hal/driver/common/rng/multiplex_rng_contracts.acsl", "-wp-rte", "-wp-no-volatile", "-wp-par", "4", "-wp-model", "Typed+cast"], "functions": ["vsf_multiplex_rng_generate_request"], "provers": "qed,alt-ergo,z3", "timeout": 8, "mutants": [{"name": "mrng_gen_overwrite_before_reentry", "file": "source/hal/driver/common/rng/multiplex_rng.c", "old": "        if ((multiplexer->req_m_rng == m_rng_ptr)\n         || vsf_slist_queue_is_in(vsf_multiplex_rng_t, slist_node,\n                                  &multiplexer->waiting_queue, m_rng_ptr)) {\n            vsf_multiplex_rng_unprotect(state);\n            VSF_HAL_ASSERT(0);\n            return VSF_ERR_FAIL;\n        }\n\n        m_rng_ptr->request.buffer = buffer;\n        m_rng_ptr->request.num = num;\n        m_rng_ptr->request.param = param;\n        m_rng_ptr->request.on_ready_cb = on_ready_cb;", "new": "        m_rng_ptr->request.buffer = buffer;\n        m_rng_ptr->request.num = num;\n        m_rng_ptr->request.param = param;\n        m_rng_ptr->request.on_ready_cb = on_ready_cb;\n        if ((multiplexer->req_m_rng == m_rng_ptr)\n         || vsf_slist_queue_is_in(vsf_multiplex_rng_t, slist_node,\n                                  &multiplexer->waiting_queue, m_rng_ptr)) {\n            vsf_multiplex_rng_unprotect(state);\n            VSF_HAL_ASSERT(0);\n            return VSF_ERR_FAIL;\n        }"}]}, {"unit": "hal_multiplex_rng_init", "description": "HAL multiplex RNG init bitmask rollback WP/RTE + mutant", "mode": "wp", "wp_args": ["-acsl-import", "test/spec/acsl/hal/driver/common/rng/multiplex_rng_calls.acsl,test/spec/acsl/hal/driver/common/rng/multiplex_rng_contracts.acsl", "-wp-rte", "-wp-no-volatile", "-wp-split", "-wp-par", "4", "-wp-model", "Typed+cast"], "functions": ["vsf_multiplex_rng_init"], "provers": "qed,alt-ergo,z3", "timeout": 15, "mutants": [{"name": "mrng_init_no_rollback", "file": "source/hal/driver/common/rng/multiplex_rng.c", "old": "        if (result != VSF_ERR_NONE) {\n            state = vsf_multiplex_rng_protect();\n                multiplexer->init_mask &= ~(1u << id);\n            vsf_multiplex_rng_unprotect(state);\n        }", "new": "        (void)result;"}]}]} */
#define __VSF_RNG_MULTIPLEX_CLASS_IMPLEMENT
#define VSF_ACSL_COUNT_ASSERTS 1

#include "hal/driver/driver.h"
#include "hal/driver/common/rng/multiplex_rng.h"

/*@ ghost extern vsf_err_t vsf_acsl_rng_init_ret; */
/*@ ghost extern vsf_err_t vsf_acsl_rng_gen_ret; */
/*@ ghost extern unsigned int vsf_acsl_rng_cb_calls; */
/*@ ghost extern vsf_multiplexer_rng_t *vsf_acsl_cur_mux; */

/*@ requires vsf_acsl_rng_cb_calls < 255;
    assigns vsf_acsl_rng_cb_calls;
    ensures vsf_acsl_rng_cb_calls == \old(vsf_acsl_rng_cb_calls) + 1;
*/
void vsf_acsl_rng_user_cb(void *param, uint32_t *buffer, uint32_t num);

/*@ assigns \nothing;
    ensures -1 <= \result <= 31;
    ensures a == 0 ==> \result == 0;
    ensures (a & 0xff) < 0xff ==> (0 <= \result <= 7 && ((a & (1u << \result)) == 0));
*/
extern int_fast8_t vsf_ffz32(uint_fast32_t a);

/*@ requires \valid_read(this_ptr);
    requires item != \null;
    assigns \nothing;
    ensures this_ptr->head == \null ==> \result == -1;
    ensures (this_ptr->head == (vsf_slist_node_t *)((uint8_t *)item + list_offset) ||
             (this_ptr->head != \null && (void *)this_ptr->head == item)) ==> \result >= 0;
    ensures \result >= -1;
*/
extern int_fast16_t __vsf_slist_get_index_imp(vsf_slist_t *this_ptr, void *item, size_t list_offset);

/*@ requires \valid_read(rng_ptr);
    assigns \nothing;
    ensures \result == vsf_acsl_rng_init_ret;
*/
extern vsf_err_t (vsf_rng_init)(vsf_rng_t *rng_ptr);

/*@ requires \valid_read(rng_ptr);
    assigns \nothing;
*/
extern void (vsf_rng_fini)(vsf_rng_t *rng_ptr);

/*@ requires \valid_read(rng_ptr);
    assigns \nothing;
    ensures \result == vsf_acsl_rng_gen_ret;
*/
extern vsf_err_t (vsf_rng_generate_request)(vsf_rng_t *rng_ptr,
                                            uint32_t *buffer,
                                            uint32_t num,
                                            void *param,
                                            vsf_rng_on_ready_callback_t *on_ready_cb);

/*@ requires \valid_read(rng_ptr);
    assigns \nothing;
*/
extern vsf_rng_capability_t (vsf_rng_capability)(vsf_rng_t *rng_ptr);

/*@ requires \valid_read(rng_ptr);
    assigns \nothing;
*/
extern vsf_err_t (vsf_rng_ctrl)(vsf_rng_t *rng_ptr, vsf_rng_ctrl_t ctrl, void *param);

#include "hal/driver/common/rng/multiplex_rng.c"
