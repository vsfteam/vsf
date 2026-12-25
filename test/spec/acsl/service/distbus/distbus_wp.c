/* @acsl-json {"unit": "service_distbus", "description": "Service distbus init, alloc/free, hash, send, register_service, and on_inited WP/RTE", "mode": "wp", "cpp_args": ["-DVSF_ACSL_SERVICE=1"], "wp_args": ["-acsl-import", "test/spec/acsl/service/distbus/distbus_contracts.acsl,test/spec/acsl/service/distbus/distbus_calls.acsl,test/spec/acsl/service/distbus/distbus_loops.acsl", "-wp-rte", "-rte-no-pointer-call", "-wp-split", "-wp-par", "8", "-wp-model", "Typed+cast"], "functions": ["vsf_distbus_alloc_msg", "vsf_distbus_free_msg", "__vsf_distbus_hash", "__vsf_distbus_send_msg", "vsf_distbus_send_msg", "vsf_distbus_is_sending", "vsf_distbus_init", "vsf_distbus_register_service", "__vsf_distbus_on_inited", "vsf_distbus_start"], "provers": "qed,alt-ergo,z3", "timeout": 10} */
#define __OOC_DEBUG__ 1
#define PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___
#define __VSF_DISTBUS_CLASS_IMPLEMENT
#include "service/distbus/vsf_distbus.h"

enum {
    ACSL_DISTBUS_MAX_MTU = 64,
};

typedef struct acsl_distbus_msg_slot_t {
    vsf_distbus_msg_t msg;
    uint8_t           payload[ACSL_DISTBUS_MAX_MTU];
} acsl_distbus_msg_slot_t;

/*@ ghost extern vsf_distbus_t *acsl_bus; */
/*@ ghost extern acsl_distbus_msg_slot_t acsl_rx_slot; */
/*@ ghost extern vsf_distbus_msg_t *acsl_recovered_rx; */
/*@ ghost extern uint32_t acsl_live_msgs; */
/*@ ghost extern uint32_t acsl_error_cnt; */
/*@ ghost extern uint32_t acsl_connected_cnt; */
/*@ ghost extern uint32_t acsl_tx_cnt; */
/*@ ghost extern uint32_t acsl_rx_arm_cnt; */
/*@ ghost extern uint32_t acsl_rx_budget; */
/*@ ghost extern uint32_t acsl_tx_budget; */
/*@ ghost extern _Bool acsl_allow_alloc; */
/*@ ghost extern _Bool acsl_rx_hold; */

/*@ requires size <= ACSL_DISTBUS_MAX_MTU;
    assigns acsl_live_msgs;
    behavior oom:
      assumes !acsl_allow_alloc;
      assigns \nothing;
      ensures \result == \null;
      ensures acsl_live_msgs == \old(acsl_live_msgs);
    behavior ok:
      assumes acsl_allow_alloc;
      assigns acsl_live_msgs;
      ensures \result == (void *)&acsl_rx_slot.msg;
      ensures \valid((vsf_distbus_msg_t *)\result);
      ensures \valid(((uint8_t *)&((vsf_distbus_msg_t *)\result)->header) +
                     (0 .. sizeof(vsf_distbus_msgheader_t) + ACSL_DISTBUS_MAX_MTU - 1));
      ensures acsl_live_msgs == \old(acsl_live_msgs) + 1;
    complete behaviors;
    disjoint behaviors;
*/
extern void *__acsl_alloc_msg(uint_fast32_t size);

/*@ requires msg != \null;
    requires acsl_live_msgs > 0;
    requires \valid_read(acsl_bus);
    requires acsl_bus->msg_tx != (vsf_distbus_msg_t *)msg;
    requires acsl_bus->msg_rx != (vsf_distbus_msg_t *)msg;
    assigns acsl_live_msgs;
    ensures acsl_live_msgs == \old(acsl_live_msgs) - 1;
*/
extern void __acsl_free_msg(void *msg);

/*@ requires \valid_read(acsl_bus);
    assigns \nothing;
*/
extern bool __acsl_bus_init(void *transport, void *p, void (*on_inited)(void *p));

/*@ requires size <= sizeof(vsf_distbus_msgheader_t) + ACSL_DISTBUS_MAX_MTU;
    requires \valid_read(buffer + (0 .. size - 1));
    assigns acsl_tx_cnt, acsl_tx_budget;
    ensures acsl_tx_cnt == \old(acsl_tx_cnt) + 1;
    ensures !\result || (\old(acsl_tx_budget) > 0 && acsl_tx_budget == \old(acsl_tx_budget) - 1);
    ensures \result ==> acsl_tx_budget < \old(acsl_tx_budget);
*/
extern bool __acsl_bus_send(void *transport, uint8_t *buffer, uint_fast32_t size, void *p, void (*on_sent)(void *p));

/*@ requires \valid_read(acsl_bus);
    requires size <= (acsl_bus->mtu >= sizeof(vsf_distbus_msgheader_t) ? acsl_bus->mtu : sizeof(vsf_distbus_msgheader_t));
    requires size <= ACSL_DISTBUS_MAX_MTU;
    requires size == 0 || \valid(buffer + (0 .. size - 1));
    assigns acsl_rx_arm_cnt, acsl_rx_budget, buffer[0 .. size - 1];
    ensures acsl_rx_arm_cnt == \old(acsl_rx_arm_cnt) + 1;
    ensures !\result || (\old(acsl_rx_budget) > 0 && acsl_rx_budget == \old(acsl_rx_budget) - 1);
    ensures \result ==> acsl_rx_budget < \old(acsl_rx_budget);
*/
extern bool __acsl_bus_recv(void *transport, uint8_t *buffer, uint_fast32_t size, void *p, void (*on_recv)(void *p));

/*@ assigns \nothing; */
extern bool __acsl_bus_is_sending(void *target);

/*@ requires distbus == acsl_bus;
    requires \valid(distbus);
    requires distbus->msg_rx == \null;
    assigns acsl_error_cnt, distbus->msg_rx;
    ensures acsl_error_cnt == \old(acsl_error_cnt) + 1;
    ensures distbus->msg_rx == acsl_recovered_rx;
*/
extern void __acsl_on_error(vsf_distbus_t *distbus);

/*@ requires \valid_read(distbus);
    assigns acsl_connected_cnt;
    ensures acsl_connected_cnt == \old(acsl_connected_cnt) + 1;
*/
extern void __acsl_on_connected(vsf_distbus_t *distbus);

/*@ requires \valid_read(bus);
    requires \valid_read(service);
    requires \valid(msg);
    assigns msg->header.addr;
    ensures \result == acsl_rx_hold;
*/
extern bool __acsl_svc_handler(vsf_distbus_t *bus, vsf_distbus_service_t *service, vsf_distbus_msg_t *msg);

/*@ requires \valid_read(this_ptr);
    requires item != \null;
    assigns \nothing;
*/
extern int_fast16_t __vsf_slist_get_index_imp(vsf_slist_t *this_ptr, void *item, size_t list_offset);

/*@ requires \valid(this_ptr);
    requires item != \null;
    assigns this_ptr->head;
*/
extern void *__vsf_slist_append_imp(vsf_slist_t *this_ptr, void *item, size_t list_offset);

#include "service/distbus/vsf_distbus.c"
