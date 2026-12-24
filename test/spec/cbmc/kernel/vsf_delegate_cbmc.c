/* @cbmc cfg=edge unwind=4 lower_plooc=true sources=source/utilities/language_extension/delegate.c */
/* Direct-link CBMC proof for real VSF utilities/language_extension/delegate.c:
 * verifies NULL-pointer safety, register/unregister ready & blocked list invariants,
 * duplicate registration rejection, multi-handler FSM dispatch (fsm_rt_on_going,
 * fsm_rt_cpl, blocked-list promotion, and EVENT_RT_UNREGISTER self-removal). */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define __VSF_DELEGATE_CLASS_INHERIT__
#include "utilities/language_extension/delegate.h"

static uint8_t __h1_calls = 0u;
static uint8_t __h2_calls = 0u;
static fsm_rt_t __h1_ret = fsm_rt_cpl;
static fsm_rt_t __h2_ret = fsm_rt_cpl;
static void *__last_arg = NULL;
static void *__last_param = NULL;

static fsm_rt_t __cbmc_handler_1(void *arg_ptr, void *param_ptr)
{
    __h1_calls++;
    __last_arg = arg_ptr;
    __last_param = param_ptr;
    return __h1_ret;
}

static fsm_rt_t __cbmc_handler_2(void *arg_ptr, void *param_ptr)
{
    (void)arg_ptr;
    (void)param_ptr;
    __h2_calls++;
    return __h2_ret;
}

static uint8_t __vsf_cbmc_nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

int main(void)
{
    uint8_t mode = __vsf_cbmc_nondet_u8();
    __CPROVER_assume(mode < 4u);

    delegate_t evt;
    delegate_handler_t h1;
    delegate_handler_t h2;
    uint32_t tag1 = 0x11u;
    uint32_t tag2 = 0x22u;
    uint32_t payload = 0x33u;

    __CPROVER_assert(delegate_init(&evt) == &evt, "delegate_init returns event_ptr");
    __CPROVER_assert(delegate_handler_init(&h1, __cbmc_handler_1, &tag1) == &h1, "h1 init");
    __CPROVER_assert(delegate_handler_init(&h2, __cbmc_handler_2, &tag2) == &h2, "h2 init");

    bool hit_null_safety = false;
    bool hit_dup_reject = false;
    bool hit_cpl_and_promote = false;
    bool hit_ongoing_cycle = false;
    bool hit_self_unregister = false;
    bool hit_unregister_lists = false;

    if (mode == 0u) {
        /* NULL pointer safety across all public delegate APIs and empty invoke_delegate. */
        __CPROVER_assert(delegate_init(NULL) == NULL, "delegate_init(NULL) returns NULL");
        __CPROVER_assert(delegate_handler_init(NULL, __cbmc_handler_1, NULL) == NULL,
                         "delegate_handler_init(NULL, ...) returns NULL");
        __CPROVER_assert(delegate_handler_init(&h1, NULL, NULL) == NULL,
                         "delegate_handler_init(..., NULL, ...) returns NULL");
        __CPROVER_assert(register_delegate_handler(NULL, &h1) == VSF_ERR_INVALID_PTR,
                         "register(NULL, h1) returns INVALID_PTR");
        __CPROVER_assert(register_delegate_handler(&evt, NULL) == VSF_ERR_INVALID_PTR,
                         "register(evt, NULL) returns INVALID_PTR");
        __CPROVER_assert(unregister_delegate_handler(NULL, &h1) == VSF_ERR_INVALID_PTR,
                         "unregister(NULL, h1) returns INVALID_PTR");
        __CPROVER_assert(unregister_delegate_handler(&evt, NULL) == VSF_ERR_INVALID_PTR,
                         "unregister(evt, NULL) returns INVALID_PTR");
        __CPROVER_assert(invoke_delegate(NULL, NULL) == (fsm_rt_t)VSF_ERR_INVALID_PTR,
                         "invoke_delegate(NULL) returns INVALID_PTR");
        __CPROVER_assert(invoke_delegate(&evt, &payload) == fsm_rt_cpl, "empty invoke_delegate returns fsm_rt_cpl");
        hit_null_safety = true;
    } else if (mode == 1u) {
        /* Register two handlers (LIFO head insertion: h2 -> h1), verify duplicate rejection,
         * complete both (moves to blocked_list), and verify next invoke promotes blocked_list. */
        __CPROVER_assert(register_delegate_handler(&evt, &h1) == VSF_ERR_NONE, "reg h1");
        __CPROVER_assert(register_delegate_handler(&evt, &h2) == VSF_ERR_NONE, "reg h2");
        /* h2->next_ptr == &h1 != NULL and h2 is on ready list -> duplicate register rejected. */
        __CPROVER_assert(register_delegate_handler(&evt, &h2) == VSF_ERR_REQ_ALREADY_REGISTERED,
                         "duplicate active register rejected");
        hit_dup_reject = true;

        __h1_ret = fsm_rt_cpl;
        __h2_ret = fsm_rt_cpl;
        __CPROVER_assert(invoke_delegate(&evt, &payload) == fsm_rt_on_going, "h2 completes, h1 left");
        __CPROVER_assert(__h2_calls == 1u && __h1_calls == 0u, "h2 ran first");
        __CPROVER_assert(invoke_delegate(&evt, &payload) == fsm_rt_cpl, "h1 completes, round done");
        __CPROVER_assert(__h1_calls == 1u && __last_arg == &tag1 && __last_param == &payload,
                         "h1 received exact arg and param");

        /* Next invoke must promote blocked_list back to ready list and run h1 again. */
        __CPROVER_assert(invoke_delegate(&evt, &payload) == fsm_rt_on_going, "blocked_list promoted on next invoke");
        __CPROVER_assert(__h1_calls + __h2_calls == 3u, "promoted handler executed");
        hit_cpl_and_promote = true;
    } else if (mode == 2u) {
        /* fsm_rt_on_going keeps handler in ready list and wraps handler_pptr;
         * EVENT_RT_UNREGISTER self-removes handler cleanly. */
        bool test_unreg = (__vsf_cbmc_nondet_u8() & 1u) != 0u;
        __CPROVER_assert(register_delegate_handler(&evt, &h1) == VSF_ERR_NONE, "reg h1");
        if (!test_unreg) {
            __h1_ret = fsm_rt_on_going;
            __CPROVER_assert(invoke_delegate(&evt, &payload) == fsm_rt_on_going, "ongoing 1");
            __CPROVER_assert(__h1_calls == 1u, "h1 called once");
            /* Next call sees *handler_pptr == NULL and resets cursor to &event_ptr. */
            __CPROVER_assert(invoke_delegate(&evt, &payload) == fsm_rt_on_going, "cursor wrap");
            __h1_ret = fsm_rt_cpl;
            __CPROVER_assert(invoke_delegate(&evt, &payload) == fsm_rt_cpl, "h1 completes");
            __CPROVER_assert(__h1_calls == 2u, "h1 called twice");
            hit_ongoing_cycle = true;
        } else {
            __h1_ret = (fsm_rt_t)EVENT_RT_UNREGISTER;
            __CPROVER_assert(invoke_delegate(&evt, &payload) == fsm_rt_on_going, "self-unreg step");
            __CPROVER_assert(__h1_calls == 1u, "h1 ran once before self-unregister");
            __CPROVER_assert(invoke_delegate(&evt, &payload) == fsm_rt_cpl, "delegate empty after self-unregister");
            __CPROVER_assert(__h1_calls == 1u, "unregistered handler never runs again");
            hit_self_unregister = true;
        }
    } else {
        /* Explicit unregister from both ready list and blocked list. */
        __CPROVER_assert(register_delegate_handler(&evt, &h1) == VSF_ERR_NONE, "reg h1");
        __CPROVER_assert(register_delegate_handler(&evt, &h2) == VSF_ERR_NONE, "reg h2");
        __h2_ret = fsm_rt_cpl;
        /* Run h2 once -> moves h2 to blocked_list, h1 remains in ready list. */
        __CPROVER_assert(invoke_delegate(&evt, &payload) == fsm_rt_on_going, "h2 -> blocked_list");
        /* Unregister h1 from ready list and h2 from blocked list. */
        __CPROVER_assert(unregister_delegate_handler(&evt, &h1) == VSF_ERR_NONE, "unreg ready h1");
        __CPROVER_assert(unregister_delegate_handler(&evt, &h2) == VSF_ERR_NONE, "unreg blocked h2");
        __CPROVER_assert(invoke_delegate(&evt, &payload) == fsm_rt_cpl, "both lists empty after unregister");
        __CPROVER_assert(__h1_calls == 0u && __h2_calls == 1u, "neither runs after unregister");
        hit_unregister_lists = true;
    }

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(hit_null_safety);
    __CPROVER_cover(hit_dup_reject);
    __CPROVER_cover(hit_cpl_and_promote);
    __CPROVER_cover(hit_ongoing_cycle);
    __CPROVER_cover(hit_self_unregister);
    __CPROVER_cover(hit_unregister_lists);
#endif
    return 0;
}
