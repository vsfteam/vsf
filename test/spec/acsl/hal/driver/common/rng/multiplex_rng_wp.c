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
