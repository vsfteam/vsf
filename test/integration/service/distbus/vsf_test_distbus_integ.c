#define __VSF_DISTBUS_CLASS_INHERIT__
#include "component/test/vsf_test/vsf_test.h"
#include "./distbus_integ_host_stub.h"
#include "./distbus_integ_loopback.h"

#include <string.h>

#define INTEG_EVT_STEP (VSF_EVT_USER + 10)
#define INTEG_EVT_STOP (VSF_EVT_USER + 11)

typedef struct integ_worker_t {
    vsf_eda_t            eda;
    distbus_node_ctx_t  *node;
    uint32_t             sent;
    uint32_t             target;
    uint8_t              seed_base;
    bool                 done;
} integ_worker_t;

typedef struct integ_bidir_ctx_t {
    distbus_loopback_pair_t *pair;
    integ_worker_t           worker_a;
    integ_worker_t           worker_b;
} integ_bidir_ctx_t;

static distbus_loopback_pair_t __s_pair;
static integ_bidir_ctx_t       __s_bidir;

static void __send_seq_msg(distbus_node_ctx_t *node, vsf_distbus_service_t *svc,
                           uint16_t rel_addr, uint32_t len, uint8_t seed, uint16_t flag)
{
    uint8_t *buf = NULL;
    vsf_distbus_msg_t *msg = vsf_distbus_alloc_msg(&node->bus, len, &buf);
    if (msg == NULL) {
        return;
    }
    msg->header.addr = rel_addr;
    msg->header.flag = flag;
    for (uint32_t i = 0u; i < len; i++) {
        buf[i] = (uint8_t)(seed + i);
    }
    vsf_distbus_send_msg(&node->bus, svc, msg);
}

static bool __done_b_rx_at_least(void *ctx)
{
    uint32_t *target = (uint32_t *)ctx;
    return (__s_pair.b.rx_cnt >= *target) && !vsf_distbus_is_sending(&__s_pair.a.bus);
}

static bool __done_b_err_at_least(void *ctx)
{
    uint32_t *target = (uint32_t *)ctx;
    return __s_pair.b.error_cnt >= *target;
}

static bool __done_bidir(void *ctx)
{
    integ_bidir_ctx_t *bc = (integ_bidir_ctx_t *)ctx;
    return bc->worker_a.done && bc->worker_b.done &&
           (bc->pair->a.rx_cnt >= bc->worker_b.target) &&
           (bc->pair->b.rx_cnt >= bc->worker_a.target) &&
           !vsf_distbus_is_sending(&bc->pair->a.bus) &&
           !vsf_distbus_is_sending(&bc->pair->b.bus);
}

static void __worker_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    integ_worker_t *w = vsf_container_of(eda, integ_worker_t, eda);
    if (evt == VSF_EVT_INIT) {
        vsf_eda_post_evt(eda, INTEG_EVT_STEP);
        return;
    }
    if (evt == INTEG_EVT_STOP) {
        vsf_eda_return(0);
        return;
    }
    if ((evt == INTEG_EVT_STEP) && (w->sent < w->target)) {
        bool use_svc1 = ((w->sent & 1u) != 0u);
        vsf_distbus_service_t *svc = use_svc1 ? &w->node->svc1 : &w->node->svc0;
        uint32_t len = use_svc1 ? (6u + (w->sent % 8u)) : (w->sent % 5u);
        uint16_t addr = (uint16_t)(w->sent % 4u);
        __send_seq_msg(w->node, svc, addr, len, (uint8_t)(w->seed_base + w->sent * 16u), (uint16_t)(0x100u + w->sent));
        w->sent++;
        if (w->sent < w->target) {
            vsf_eda_post_evt(eda, INTEG_EVT_STEP);
        } else {
            w->done = true;
        }
    }
}

static void __case_framing_and_endianness(vsf_test_ctx_t *ctx)
{
    distbus_loopback_init(&__s_pair, true, true, 7u, 5u);
    distbus_loopback_start(&__s_pair);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.a.connected_cnt, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.connected_cnt, 1u);

    __send_seq_msg(&__s_pair.a, &__s_pair.a.svc0, 2u, 0u, 0x00u, 0x0000u);
    __send_seq_msg(&__s_pair.a, &__s_pair.a.svc1, 5u, 5u, 0xA1u, 0x1234u);
    __send_seq_msg(&__s_pair.a, &__s_pair.a.svc1, 7u, DISTBUS_INTEG_SVC1_MTU, 0x20u, 0xABCDu);

    uint32_t target = 3u;
    VSF_TEST_ASSERT_CTX(ctx, distbus_integ_host_run_until(__done_b_rx_at_least, &target, 512u));
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.error_cnt, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.svc0_rx_cnt, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.svc1_rx_cnt, 2u);

    size_t hdr_sz = sizeof(vsf_distbus_msgheader_t);
    const uint8_t *w1 = &__s_pair.a_to_b.tap[hdr_sz];
    VSF_TEST_ASSERT_EQ_CTX(ctx, w1[0], 5u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, w1[1], 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, w1[12], 9u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, w1[13], 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, w1[14], 0x34u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, w1[15], 0x12u);

    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.rx_log[0].svc_idx, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.rx_log[0].addr, 2u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.rx_log[0].datalen, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.rx_log[1].svc_idx, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.rx_log[1].addr, 5u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.rx_log[1].datalen, 5u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.rx_log[1].flag, 0x1234u);
    VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, __s_pair.b.rx_log[1].payload,
                               ((const uint8_t[]){ 0xA1u, 0xA2u, 0xA3u, 0xA4u, 0xA5u }), 5u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.rx_log[2].datalen, DISTBUS_INTEG_SVC1_MTU);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.a.live_msgs, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.live_msgs, 1u);
    VSF_TEST_ASSERT_CTX(ctx, !__s_pair.a.double_free && !__s_pair.b.double_free);
    distbus_loopback_teardown(&__s_pair);
}

static void __case_multi_msg_queueing(vsf_test_ctx_t *ctx)
{
    distbus_loopback_init(&__s_pair, true, true, 8u, 8u);
    distbus_loopback_start(&__s_pair);

    for (uint32_t i = 0u; i < 6u; i++) {
        __send_seq_msg(&__s_pair.a, &__s_pair.a.svc1, (uint16_t)(i & 3u), 4u, (uint8_t)(0x40u + i * 8u), (uint16_t)i);
    }
    VSF_TEST_ASSERT_CTX(ctx, vsf_distbus_is_sending(&__s_pair.a.bus));

    uint32_t target = 6u;
    VSF_TEST_ASSERT_CTX(ctx, distbus_integ_host_run_until(__done_b_rx_at_least, &target, 512u));
    VSF_TEST_ASSERT_CTX(ctx, !vsf_distbus_is_sending(&__s_pair.a.bus));
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.rx_cnt, 6u);
    for (uint32_t i = 0u; i < 6u; i++) {
        VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.rx_log[i].flag, (uint16_t)i);
        VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.rx_log[i].payload[0], (uint8_t)(0x40u + i * 8u));
    }
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.a.live_msgs, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.live_msgs, 1u);
    distbus_loopback_teardown(&__s_pair);
}

static void __build_oversize_wire_hdr(uint8_t *wire, uint32_t datalen)
{
    memset(wire, 0, sizeof(vsf_distbus_msgheader_t));
    wire[0] = (uint8_t)(datalen & 0xFFu);
    wire[1] = (uint8_t)((datalen >> 8) & 0xFFu);
    wire[2] = (uint8_t)((datalen >> 16) & 0xFFu);
    wire[3] = (uint8_t)((datalen >> 24) & 0xFFu);
    uint16_t hash = distbus_integ_calc_hash(wire, sizeof(vsf_distbus_msgheader_t));
    wire[4] = (uint8_t)(hash & 0xFFu);
    wire[5] = (uint8_t)((hash >> 8) & 0xFFu);
}

static void __case_oversize_mtu_and_recovery(vsf_test_ctx_t *ctx)
{
    distbus_loopback_init(&__s_pair, false, false, 32u, 32u);
    distbus_loopback_start(&__s_pair);

    uint8_t bad_frame[sizeof(vsf_distbus_msgheader_t) + 4u];
    __build_oversize_wire_hdr(bad_frame, 0x00010000u);
    memset(&bad_frame[sizeof(vsf_distbus_msgheader_t)], 0xEE, 4u);
    distbus_wire_inject_raw(&__s_pair.a_to_b, bad_frame, sizeof(bad_frame));

    uint32_t err_target = 1u;
    VSF_TEST_ASSERT_CTX(ctx, distbus_integ_host_run_until(__done_b_err_at_least, &err_target, 64u));
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.error_cnt, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.rx_cnt, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.a_to_b.count, 4u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.live_msgs, 0u);

    distbus_wire_flush(&__s_pair.a_to_b);
    __s_pair.b.auto_recover_on_error = true;
    vsf_distbus_start(&__s_pair.b.bus);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.connected_cnt, 2u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.live_msgs, 1u);

    __build_oversize_wire_hdr(bad_frame, DISTBUS_INTEG_SVC1_MTU + 64u);
    distbus_wire_inject_raw(&__s_pair.a_to_b, bad_frame, sizeof(vsf_distbus_msgheader_t));
    err_target = 2u;
    VSF_TEST_ASSERT_CTX(ctx, distbus_integ_host_run_until(__done_b_err_at_least, &err_target, 64u));
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.error_cnt, 2u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.connected_cnt, 3u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.live_msgs, 1u);

    __send_seq_msg(&__s_pair.a, &__s_pair.a.svc1, 1u, 3u, 0x55u, 0x77u);
    uint32_t rx_target = 1u;
    VSF_TEST_ASSERT_CTX(ctx, distbus_integ_host_run_until(__done_b_rx_at_least, &rx_target, 64u));
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.rx_cnt, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.rx_log[0].flag, 0x77u);
    VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, __s_pair.b.rx_log[0].payload, ((const uint8_t[]){ 0x55u, 0x56u, 0x57u }), 3u);
    distbus_loopback_teardown(&__s_pair);
}

static void __case_hash_err_and_restart_cleanup(vsf_test_ctx_t *ctx)
{
    distbus_loopback_init(&__s_pair, false, false, 32u, 32u);
    __s_pair.b.auto_recover_on_error = true;
    distbus_loopback_start(&__s_pair);

    uint8_t bad_hdr[sizeof(vsf_distbus_msgheader_t)] = { 0 };
    bad_hdr[4] = 0x5Au;
    distbus_wire_inject_raw(&__s_pair.a_to_b, bad_hdr, sizeof(bad_hdr));
    uint32_t err1 = 1u;
    VSF_TEST_ASSERT_CTX(ctx, distbus_integ_host_run_until(__done_b_err_at_least, &err1, 64u));
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.error_cnt, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.live_msgs, 1u);

    vsf_distbus_start(&__s_pair.a.bus);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.a.connected_cnt, 2u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.a.live_msgs, 1u);

    __send_seq_msg(&__s_pair.a, &__s_pair.a.svc0, 1u, 2u, 0x10u, 0x22u);
    uint32_t rx1 = 1u;
    VSF_TEST_ASSERT_CTX(ctx, distbus_integ_host_run_until(__done_b_rx_at_least, &rx1, 64u));
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.rx_cnt, 1u);
    VSF_TEST_ASSERT_MEM_EQ_CTX(ctx, __s_pair.b.rx_log[0].payload, ((const uint8_t[]){ 0x10u, 0x11u }), 2u);
    distbus_loopback_teardown(&__s_pair);
}

static void __case_concurrent_bidir_eda(vsf_test_ctx_t *ctx)
{
    distbus_loopback_init(&__s_pair, true, true, 7u, 5u);
    __s_pair.b.hold_budget = 2u;
    distbus_loopback_start(&__s_pair);

    memset(&__s_bidir, 0, sizeof(__s_bidir));
    __s_bidir.pair = &__s_pair;
    __s_bidir.worker_a.node = &__s_pair.a;
    __s_bidir.worker_a.target = 10u;
    __s_bidir.worker_a.seed_base = 0x10u;
    __s_bidir.worker_b.node = &__s_pair.b;
    __s_bidir.worker_b.target = 10u;
    __s_bidir.worker_b.seed_base = 0x80u;

    vsf_eda_cfg_t cfg = {
        .fn.evthandler = __worker_evthandler,
        .priority      = vsf_prio_0,
    };
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_eda_start(&__s_bidir.worker_a.eda, &cfg));
    VSF_TEST_ASSERT_ERR_NONE_CTX(ctx, vsf_eda_start(&__s_bidir.worker_b.eda, &cfg));

    VSF_TEST_ASSERT_CTX(ctx, distbus_integ_host_run_until(__done_bidir, &__s_bidir, 2048u));
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.a.error_cnt, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.error_cnt, 0u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.a.rx_cnt, 10u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.rx_cnt, 10u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.held_cnt, 2u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.live_msgs, 3u);

    distbus_node_release_held(&__s_pair.b);
    for (uint32_t i = 0u; i < 10u; i++) {
        VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.a.rx_log[i].flag, (uint16_t)(0x100u + i));
        VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.rx_log[i].flag, (uint16_t)(0x100u + i));
    }
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.a.live_msgs, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, __s_pair.b.live_msgs, 1u);
    VSF_TEST_ASSERT_CTX(ctx, !__s_pair.a.double_free && !__s_pair.b.double_free);

    vsf_eda_post_evt(&__s_bidir.worker_a.eda, INTEG_EVT_STOP);
    vsf_eda_post_evt(&__s_bidir.worker_b.eda, INTEG_EVT_STOP);
    distbus_loopback_teardown(&__s_pair);
}

static void __test_distbus_integ_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    (void)inst;
    (void)kv;

    switch (case_idx) {
    case 0:
        __case_framing_and_endianness(ctx);
        break;
    case 1:
        __case_multi_msg_queueing(ctx);
        break;
    case 2:
        __case_oversize_mtu_and_recovery(ctx);
        break;
    case 3:
        __case_hash_err_and_restart_cleanup(ctx);
        break;
    case 4:
        __case_concurrent_bidir_eda(ctx);
        break;
    default:
        VSF_TEST_ASSERT_CTX(ctx, false);
        break;
    }
}

const vsf_test_suite_t vsf_test_service_distbus_integ = {
    .name          = "service.integ.distbus",
    .tags          = "integration,service,distbus",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 5u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __test_distbus_integ_run,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_service_distbus_integ);
