/* @acsl-json {"unit": "kernel_evtq_array", "description": "Kernel ring-buffer event queue WP/RTE + priority-lattice mutants", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/kernel"], "wp_args": ["-acsl-import", "test/spec/acsl/kernel/vsf_evtq_array.acsl", "-wp-rte", "-wp-model", "Typed"], "functions": ["vsf_evtq_on_eda_init", "__vsf_eda_terminate", "vsf_evtq_on_eda_fini", "vsf_evtq_init", "__vsf_evtq_post", "vsf_evtq_post_evt_ex", "vsf_evtq_post_evt", "vsf_evtq_post_msg", "vsf_evtq_post_evt_msg", "vsf_evtq_is_empty", "vsf_evtq_clean_evt"], "provers": "qed,alt-ergo,z3", "timeout": 20, "mutants": [{"name": "evtq_array_leak_int_mask", "file": "source/kernel/vsf_evtq_array.c", "old": "    if (eda->evt_cnt && eda->flag.state.is_limitted && !force) {\n        vsf_unprotect_int(orig);\n        return VSF_ERR_FAIL;\n    }", "new": "    if (eda->evt_cnt && eda->flag.state.is_limitted && !force) {\n        return VSF_ERR_FAIL;\n    }"}, {"name": "evtq_array_corrupt_tail", "file": "source/kernel/vsf_evtq_array.c", "old": "    evtq->tail = tail_next;", "new": "    evtq->tail = tail;"}, {"name": "evtq_array_clean_drop_evt_cnt_dec", "file": "source/kernel/vsf_evtq_array.c", "old": "            node->eda = NULL;\n            orig = vsf_protect_int();\n                eda->evt_cnt--;", "new": "            node->eda = NULL;\n            orig = vsf_protect_int();"}]} */
#include "kernel_wp_common.h"

/*@ assigns \nothing;
    ensures \result == vsf_os_evtq_lookup((integer)priority);
*/
extern vsf_evtq_t *__vsf_os_evtq_get(vsf_prio_t priority);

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

/*@ requires \valid(pthis);
    assigns \nothing;
*/
extern void __vsf_eda_on_terminate(vsf_eda_t *pthis);

/*@ requires \valid(pthis);
    assigns \nothing;
*/
extern void __vsf_dispatch_evt(vsf_eda_t *pthis, vsf_evt_t evt);

/*@ assigns \nothing;
    ensures \result == vsf_cur_eda_ref;
*/
extern vsf_eda_t *vsf_eda_get_cur(void);

/*@ axiomatic EvtqCleanCount {
      logic integer evtq_ring_dist(integer h, integer t, integer size) =
        (t >= h) ? (t - h) : (size - h + t);

      logic integer evtq_next_idx(integer h, integer size) =
        (h + 1 >= size) ? 0 : (h + 1);

      logic boolean evtq_node_matches{L}(vsf_evt_node_t *nodes, integer idx, vsf_eda_t *eda, integer evt) =
        (nodes[idx].eda == eda) && ((evt == VSF_EVT_NONE) || (nodes[idx].evt == evt));

      logic integer evtq_match_cnt_n{L}(vsf_evt_node_t *nodes, integer size, integer h, integer n, vsf_eda_t *eda, integer evt)
        reads nodes[0 .. size - 1];

      axiom evtq_match_cnt_zero{L}:
        \forall vsf_evt_node_t *nodes, integer size, h, n, vsf_eda_t *eda, integer evt;
          n <= 0 ==> evtq_match_cnt_n{L}(nodes, size, h, n, eda, evt) == 0;

      axiom evtq_match_cnt_step_match{L}:
        \forall vsf_evt_node_t *nodes, integer size, h, n, vsf_eda_t *eda, integer evt;
          n > 0 ==> evtq_node_matches{L}(nodes, h, eda, evt) ==>
          evtq_match_cnt_n{L}(nodes, size, h, n, eda, evt) ==
            1 + evtq_match_cnt_n{L}(nodes, size, evtq_next_idx(h, size), n - 1, eda, evt);

      axiom evtq_match_cnt_step_miss{L}:
        \forall vsf_evt_node_t *nodes, integer size, h, n, vsf_eda_t *eda, integer evt;
          n > 0 ==> !evtq_node_matches{L}(nodes, h, eda, evt) ==>
          evtq_match_cnt_n{L}(nodes, size, h, n, eda, evt) ==
            evtq_match_cnt_n{L}(nodes, size, evtq_next_idx(h, size), n - 1, eda, evt);

      axiom evtq_match_cnt_bounds{L}:
        \forall vsf_evt_node_t *nodes, integer size, h, n, vsf_eda_t *eda, integer evt;
          0 <= n ==> 0 <= evtq_match_cnt_n{L}(nodes, size, h, n, eda, evt) <= n;

      axiom evtq_match_cnt_clear_head{L1, L2}:
        \forall vsf_evt_node_t *nodes, integer size, h, n, vsf_eda_t *eda, integer evt;
          0 <= h < size ==> 1 <= n < size ==>
          (\forall integer j; 0 <= j < size && j != h ==>
              \at(nodes[j].eda, L1) == \at(nodes[j].eda, L2)) ==>
          (\forall integer j; 0 <= j < size ==>
              \at(nodes[j].evt, L1) == \at(nodes[j].evt, L2)) ==>
          evtq_match_cnt_n{L1}(nodes, size, evtq_next_idx(h, size), n - 1, eda, evt) ==
          evtq_match_cnt_n{L2}(nodes, size, evtq_next_idx(h, size), n - 1, eda, evt);

      axiom evtq_pow2_next_bitand:
        \forall integer b, h;
          1 <= b <= 7 ==> 0 <= h < (1 << b) ==>
          ((((h + 1) & ((1 << b) - 1)) == evtq_next_idx(h, 1 << b))
           && (((uint8_t)((h + 1) & ((1 << b) - 1))) == evtq_next_idx(h, 1 << b)));

      lemma evtq_ring_dist_pos:
        \forall integer h, t, size;
          2 <= size <= 128 ==> 0 <= h < size ==> 0 <= t < size ==> h != t ==>
          1 <= evtq_ring_dist(h, t, size) < size;

      lemma evtq_next_skip_dist:
        \forall integer h, size;
          2 <= size <= 128 ==> 0 <= h < size ==>
          evtq_ring_dist(evtq_next_idx(h, size), h, size) == size - 1;

      lemma evtq_ring_dist_step:
        \forall integer h, t, size;
          2 <= size <= 128 ==> 0 <= h < size ==> 0 <= t < size ==> h != t ==>
          evtq_ring_dist(evtq_next_idx(h, size), t, size) == evtq_ring_dist(h, t, size) - 1;

      lemma evtq_u8_dec_exact:
        \forall integer v;
          1 <= v <= 255 ==> ((uint8_t)(v - 1)) == v - 1;
    }
*/

#include "kernel/vsf_evtq_array.c"
