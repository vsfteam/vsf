/*****************************************************************************
 *   Copyright(C)2009-2026 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
 *  You may obtain a copy of the License at                                  *
 *                                                                           *
 *     http://www.apache.org/licenses/LICENSE-2.0                            *
 *                                                                           *
 *  Unless required by applicable law or agreed to in writing, software      *
 *  distributed under the License is distributed on an "AS IS" BASIS,        *
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. *
 *  See the License for the specific language governing permissions and      *
 *  limitations under the License.                                           *
 *                                                                           *
 ****************************************************************************/

#include "kernel/vsf_kernel.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

extern void vsf_kernel_unit_host_boot(void);
extern void vsf_kernel_unit_host_pump(void);

#define TEST_ASSERT(cond, ...)                                                  \
    do {                                                                        \
        if (!(cond)) {                                                          \
            fprintf(stderr, "FAIL (%s:%d): ", __func__, __LINE__);              \
            fprintf(stderr, __VA_ARGS__);                                       \
            fprintf(stderr, "\n");                                              \
            return 1;                                                           \
        }                                                                       \
    } while (0)

/* Simulated application event bits */
#define EVT_LINK_UP         (1u << 0)
#define EVT_CFG_READY       (1u << 1)
#define EVT_RX_READY        (1u << 0)
#define EVT_TX_DONE         (1u << 1)
#define EVT_CH_A_DATA       (1u << 0)
#define EVT_CH_B_DATA       (1u << 1)
#define EVT_CH_C_DATA       (1u << 2)
#define EVT_CH_D_DATA       (1u << 3)
#define EVT_PERI_IRQ        (1u << 0)
#define EVT_PERI_DMA        (1u << 2)

typedef struct waiter_ctx_t {
    vsf_teda_t teda;
    vsf_bmpevt_t *bmpevt;
    vsf_bmpevt_pender_t pender;
    vsf_err_t pend_err;
    int get_cnt;
    int cancel_cnt;
    int pending_cnt;
    int done;
    vsf_sync_reason_t last_reason;
} waiter_ctx_t;

static void waiter_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    waiter_ctx_t *ctx = (waiter_ctx_t *)eda;
    if (evt == VSF_EVT_INIT) {
        ctx->pend_err = vsf_eda_bmpevt_pend(ctx->bmpevt, &ctx->pender, -1);
        if (ctx->pend_err == VSF_ERR_NONE) {
            ctx->get_cnt++;
            ctx->last_reason = VSF_SYNC_GET;
            ctx->done = 1;
            vsf_eda_return();
        } else if (ctx->pend_err != VSF_ERR_NOT_READY) {
            ctx->done = 1;
            vsf_eda_return();
        }
    } else if (evt == VSF_EVT_SYNC_POLL || evt == VSF_EVT_SYNC_CANCEL) {
        vsf_sync_reason_t r = vsf_eda_bmpevt_poll(ctx->bmpevt, &ctx->pender, evt);
        ctx->last_reason = r;
        if (r == VSF_SYNC_GET) {
            ctx->get_cnt++;
            ctx->done = 1;
            vsf_eda_return();
        } else if (r == VSF_SYNC_CANCEL) {
            ctx->cancel_cnt++;
            ctx->done = 1;
            vsf_eda_return();
        } else if (r == VSF_SYNC_PENDING) {
            ctx->pending_cnt++;
        }
    }
}

static int start_waiter(waiter_ctx_t *ctx, vsf_bmpevt_t *bmpevt, uint32_t mask, uint8_t op)
{
    memset(ctx, 0, sizeof(*ctx));
    ctx->bmpevt = bmpevt;
    ctx->pender.mask = mask;
    ctx->pender.op = op;
    ctx->pend_err = VSF_ERR_BUG;

    vsf_eda_cfg_t cfg = {
        .fn.evthandler = waiter_evthandler,
        .priority      = vsf_prio_0,
    };
    return vsf_eda_start(&ctx->teda.use_as__vsf_eda_t, &cfg) == VSF_ERR_NONE ? 0 : 1;
}

/*
 * Scenario 1: Multi-source readiness (VSF_BMPEVT_AND)
 * Part A: A service waits until BOTH link-up and config-ready are asserted with
 * auto_reset enabled; partial readiness keeps it waiting, full readiness wakes
 * it and auto-resets both bits.
 * Part B: With non-auto-reset broadcast bits, an AND waiter and an OR observer
 * behind it wake concurrently on the same set() call.
 */
static int test_multi_source_readiness_and(void)
{
    /* Part A: AND mode with auto_reset clearing the full mask */
    vsf_bmpevt_t svc_evts;
    memset(&svc_evts, 0, sizeof(svc_evts));
    svc_evts.auto_reset = EVT_LINK_UP | EVT_CFG_READY;
    TEST_ASSERT(vsf_eda_bmpevt_init(&svc_evts, 0u) == VSF_ERR_NONE, "init failed");

    waiter_ctx_t svc_ready;
    TEST_ASSERT(start_waiter(&svc_ready, &svc_evts, EVT_LINK_UP | EVT_CFG_READY, VSF_BMPEVT_AND) == 0,
                "start svc_ready failed");
    vsf_kernel_unit_host_pump();

    /* Only link-up arrived: AND waiter must remain pending */
    TEST_ASSERT(vsf_eda_bmpevt_set(&svc_evts, EVT_LINK_UP) == VSF_ERR_NONE, "set(EVT_LINK_UP) failed");
    vsf_kernel_unit_host_pump();
    TEST_ASSERT(svc_ready.get_cnt == 0 && svc_ready.pending_cnt >= 1 &&
                svc_ready.last_reason == VSF_SYNC_PENDING && svc_ready.done == 0,
                "service woke before EVT_CFG_READY");

    /* Config-ready arrives: AND waiter wakes and auto_reset clears both bits */
    TEST_ASSERT(vsf_eda_bmpevt_set(&svc_evts, EVT_CFG_READY) == VSF_ERR_NONE, "set(EVT_CFG_READY) failed");
    vsf_kernel_unit_host_pump();
    TEST_ASSERT(svc_ready.get_cnt == 1 && svc_ready.last_reason == VSF_SYNC_GET && svc_ready.done == 1,
                "svc_ready did not wake when both bits set");

    vsf_bmpevt_pender_t p_link = { .mask = EVT_LINK_UP, .op = VSF_BMPEVT_OR };
    vsf_bmpevt_pender_t p_cfg  = { .mask = EVT_CFG_READY, .op = VSF_BMPEVT_OR };
    TEST_ASSERT(vsf_eda_bmpevt_pend(&svc_evts, &p_link, 0) == VSF_ERR_NOT_READY,
                "EVT_LINK_UP should be auto-reset");
    TEST_ASSERT(vsf_eda_bmpevt_pend(&svc_evts, &p_cfg, 0) == VSF_ERR_NOT_READY,
                "EVT_CFG_READY should be auto-reset");

    /* Part B: concurrent AND + OR waiters waking on the same set() */
    vsf_bmpevt_t bcast_evts;
    memset(&bcast_evts, 0, sizeof(bcast_evts));
    TEST_ASSERT(vsf_eda_bmpevt_init(&bcast_evts, 0u) == VSF_ERR_NONE, "bcast init failed");

    waiter_ctx_t bcast_and, cfg_observer;
    TEST_ASSERT(start_waiter(&bcast_and, &bcast_evts, EVT_LINK_UP | EVT_CFG_READY, VSF_BMPEVT_AND) == 0,
                "start bcast_and failed");
    TEST_ASSERT(start_waiter(&cfg_observer, &bcast_evts, EVT_CFG_READY, VSF_BMPEVT_OR) == 0,
                "start cfg_observer failed");
    vsf_kernel_unit_host_pump();

    TEST_ASSERT(vsf_eda_bmpevt_set(&bcast_evts, EVT_LINK_UP) == VSF_ERR_NONE, "bcast set(LINK_UP) failed");
    vsf_kernel_unit_host_pump();
    TEST_ASSERT(bcast_and.get_cnt == 0 && bcast_and.done == 0, "bcast_and woke early");
    TEST_ASSERT(cfg_observer.get_cnt == 0 && cfg_observer.done == 0, "cfg_observer woke on LINK_UP");

    TEST_ASSERT(vsf_eda_bmpevt_set(&bcast_evts, EVT_CFG_READY) == VSF_ERR_NONE, "bcast set(CFG_READY) failed");
    vsf_kernel_unit_host_pump();
    TEST_ASSERT(bcast_and.get_cnt == 1 && bcast_and.last_reason == VSF_SYNC_GET && bcast_and.done == 1,
                "bcast_and did not wake when both bits set");
    TEST_ASSERT(cfg_observer.get_cnt == 1 && cfg_observer.last_reason == VSF_SYNC_GET && cfg_observer.done == 1,
                "cfg_observer did not wake behind bcast_and");

    return 0;
}

/*
 * Scenario 2: Multi-event dispatch (VSF_BMPEVT_OR)
 * Worker polls non-blockingly (timeout = 0) before and after events arrive,
 * verifies auto_reset only clears matched bits while preserving unrelated bits,
 * clears remaining status with vsf_eda_bmpevt_reset, and wakes asynchronously.
 */
static int test_multi_event_dispatch_or(void)
{
    vsf_bmpevt_t io_evts;
    memset(&io_evts, 0, sizeof(io_evts));
    io_evts.auto_reset = EVT_RX_READY;
    TEST_ASSERT(vsf_eda_bmpevt_init(&io_evts, 0u) == VSF_ERR_NONE, "init failed");

    vsf_bmpevt_pender_t p_io = { .mask = EVT_RX_READY | EVT_TX_DONE, .op = VSF_BMPEVT_OR };
    TEST_ASSERT(vsf_eda_bmpevt_pend(&io_evts, &p_io, 0) == VSF_ERR_NOT_READY,
                "timeout=0 pend should miss when no IO bit is set");

    /* Both RX_READY (auto_reset) and TX_DONE (manual reset) become active */
    TEST_ASSERT(vsf_eda_bmpevt_set(&io_evts, EVT_RX_READY | EVT_TX_DONE) == VSF_ERR_NONE,
                "set(RX|TX) failed");
    TEST_ASSERT(vsf_eda_bmpevt_pend(&io_evts, &p_io, 0) == VSF_ERR_NONE,
                "timeout=0 pend should succeed when RX|TX set");

    /* RX_READY was auto-reset, while TX_DONE remains latched until manual reset */
    vsf_bmpevt_pender_t p_rx = { .mask = EVT_RX_READY, .op = VSF_BMPEVT_OR };
    vsf_bmpevt_pender_t p_tx = { .mask = EVT_TX_DONE, .op = VSF_BMPEVT_OR };
    TEST_ASSERT(vsf_eda_bmpevt_pend(&io_evts, &p_rx, 0) == VSF_ERR_NOT_READY,
                "EVT_RX_READY should have been auto-reset");
    TEST_ASSERT(vsf_eda_bmpevt_pend(&io_evts, &p_tx, 0) == VSF_ERR_NONE,
                "EVT_TX_DONE should remain set");

    TEST_ASSERT(vsf_eda_bmpevt_reset(&io_evts, EVT_TX_DONE) == VSF_ERR_NONE, "reset(TX_DONE) failed");
    TEST_ASSERT(vsf_eda_bmpevt_pend(&io_evts, &p_tx, 0) == VSF_ERR_NOT_READY,
                "EVT_TX_DONE should be cleared after manual reset");

    /* Async OR wait wakes when EVT_RX_READY fires */
    waiter_ctx_t worker;
    TEST_ASSERT(start_waiter(&worker, &io_evts, EVT_RX_READY | EVT_TX_DONE, VSF_BMPEVT_OR) == 0,
                "start worker failed");
    vsf_kernel_unit_host_pump();
    TEST_ASSERT(worker.pend_err == VSF_ERR_NOT_READY && worker.done == 0,
                "worker should be waiting");

    TEST_ASSERT(vsf_eda_bmpevt_set(&io_evts, EVT_RX_READY) == VSF_ERR_NONE, "set(RX_READY) failed");
    vsf_kernel_unit_host_pump();
    TEST_ASSERT(worker.get_cnt == 1 && worker.last_reason == VSF_SYNC_GET && worker.done == 1,
                "worker did not wake on EVT_RX_READY");

    return 0;
}

/*
 * Scenario 3: Selective channel teardown (vsf_eda_bmpevt_cancel partial & full mask)
 * Channels A, B, and C share one bmpevt. Tearing down Channel B cancels ONLY
 * Channel B while Channels A and C stay pending; Channel A still wakes when
 * its data arrives. A new pend on cancelled Channel B fails immediately with
 * VSF_ERR_FAIL, while a new Channel D pends normally; full shutdown (0xFFFFFFFFu)
 * wakes all remaining waiters (Channels C and D).
 */
static int test_selective_channel_teardown(void)
{
    vsf_bmpevt_t bus_evts;
    memset(&bus_evts, 0, sizeof(bus_evts));
    TEST_ASSERT(vsf_eda_bmpevt_init(&bus_evts, 0u) == VSF_ERR_NONE, "init failed");

    waiter_ctx_t ch_b, ch_a, ch_c;
    TEST_ASSERT(start_waiter(&ch_b, &bus_evts, EVT_CH_B_DATA, VSF_BMPEVT_OR) == 0, "start ch_b failed");
    TEST_ASSERT(start_waiter(&ch_a, &bus_evts, EVT_CH_A_DATA, VSF_BMPEVT_OR) == 0, "start ch_a failed");
    TEST_ASSERT(start_waiter(&ch_c, &bus_evts, EVT_CH_C_DATA, VSF_BMPEVT_OR) == 0, "start ch_c failed");
    vsf_kernel_unit_host_pump();
    ch_a.pending_cnt = 0;
    ch_c.pending_cnt = 0;

    /* Teardown Channel B (head of pending_list): only ch_b cancels; ch_a & ch_c stay pending */
    TEST_ASSERT(vsf_eda_bmpevt_cancel(&bus_evts, EVT_CH_B_DATA) == VSF_ERR_NONE,
                "cancel(CH_B) failed");
    vsf_kernel_unit_host_pump();
    TEST_ASSERT(ch_b.cancel_cnt == 1 && ch_b.last_reason == VSF_SYNC_CANCEL && ch_b.done == 1,
                "ch_b should wake with CANCEL");
    TEST_ASSERT(ch_a.cancel_cnt == 0 && ch_a.pending_cnt == 1 &&
                ch_a.last_reason == VSF_SYNC_PENDING && ch_a.done == 0,
                "ch_a must remain pending after ch_b teardown");
    TEST_ASSERT(ch_c.cancel_cnt == 0 && ch_c.pending_cnt == 1 &&
                ch_c.last_reason == VSF_SYNC_PENDING && ch_c.done == 0,
                "ch_c must remain pending after ch_b teardown");

    /* Channel A data arrives: ch_a wakes normally while ch_c stays pending */
    TEST_ASSERT(vsf_eda_bmpevt_set(&bus_evts, EVT_CH_A_DATA) == VSF_ERR_NONE, "set(CH_A) failed");
    vsf_kernel_unit_host_pump();
    TEST_ASSERT(ch_a.get_cnt == 1 && ch_a.last_reason == VSF_SYNC_GET && ch_a.done == 1,
                "ch_a should wake with GET");
    TEST_ASSERT(ch_c.get_cnt == 0 && ch_c.cancel_cnt == 0 && ch_c.done == 0,
                "ch_c should still be pending");

    /* New pend on cancelled Channel B fails immediately; uncancelled Channel D pends */
    waiter_ctx_t ch_b_retry, ch_d;
    TEST_ASSERT(start_waiter(&ch_b_retry, &bus_evts, EVT_CH_B_DATA, VSF_BMPEVT_OR) == 0,
                "start ch_b_retry failed");
    TEST_ASSERT(start_waiter(&ch_d, &bus_evts, EVT_CH_D_DATA, VSF_BMPEVT_OR) == 0,
                "start ch_d failed");
    vsf_kernel_unit_host_pump();
    TEST_ASSERT(ch_b_retry.pend_err == VSF_ERR_FAIL && ch_b_retry.done == 1,
                "pend on cancelled channel should return VSF_ERR_FAIL (got %d)",
                (int)ch_b_retry.pend_err);
    TEST_ASSERT(ch_d.pend_err == VSF_ERR_NOT_READY && ch_d.done == 0,
                "pend on active channel D should wait normally (got %d)",
                (int)ch_d.pend_err);

    /* Full shutdown wakes all remaining waiters (ch_c and ch_d) */
    TEST_ASSERT(vsf_eda_bmpevt_cancel(&bus_evts, 0xFFFFFFFFu) == VSF_ERR_NONE,
                "cancel(ALL) failed");
    vsf_kernel_unit_host_pump();
    TEST_ASSERT(ch_c.cancel_cnt == 1 && ch_c.last_reason == VSF_SYNC_CANCEL && ch_c.done == 1,
                "ch_c should wake on full shutdown");
    TEST_ASSERT(ch_d.cancel_cnt == 1 && ch_d.last_reason == VSF_SYNC_CANCEL && ch_d.done == 1,
                "ch_d should wake on full shutdown");

    return 0;
}

/*
 * Scenario 4: External event source bridging (vsf_bmpevt_adapter_t)
 * Simulates peripheral IRQ and DMA adapters registered on a bmpevt group:
 * init() runs for every non-NULL adapter during vsf_eda_bmpevt_init(), while
 * reset() only fires for bits present in both the active value and reset mask.
 */
typedef struct sim_peri_adapter_t {
    implement(vsf_bmpevt_adapter_t)
    int init_cnt;
    int reset_cnt;
} sim_peri_adapter_t;

static vsf_err_t sim_peri_init(vsf_bmpevt_adapter_t *pthis)
{
    sim_peri_adapter_t *a = (sim_peri_adapter_t *)pthis;
    a->init_cnt++;
    return VSF_ERR_NONE;
}

static vsf_err_t sim_peri_reset(vsf_bmpevt_adapter_t *pthis)
{
    sim_peri_adapter_t *a = (sim_peri_adapter_t *)pthis;
    a->reset_cnt++;
    return VSF_ERR_NONE;
}

static const vsf_bmpevt_adapter_op_t g_sim_peri_op = {
    .init  = sim_peri_init,
    .reset = sim_peri_reset,
};

static int test_external_adapter_bridging(void)
{
    sim_peri_adapter_t irq_adp = {
        .use_as__vsf_bmpevt_adapter_t = { .op = &g_sim_peri_op, .mask = EVT_PERI_IRQ },
    };
    sim_peri_adapter_t dma_adp = {
        .use_as__vsf_bmpevt_adapter_t = { .op = &g_sim_peri_op, .mask = EVT_PERI_DMA },
    };
    vsf_bmpevt_adapter_t *adapters[3] = {
        &irq_adp.use_as__vsf_bmpevt_adapter_t,
        NULL,
        &dma_adp.use_as__vsf_bmpevt_adapter_t,
    };

    vsf_bmpevt_t peri_evts;
    memset(&peri_evts, 0, sizeof(peri_evts));
    peri_evts.adapters = adapters;

    TEST_ASSERT(vsf_eda_bmpevt_init(&peri_evts, 3u) == VSF_ERR_NONE, "init(3) failed");
    TEST_ASSERT(irq_adp.init_cnt == 1 && dma_adp.init_cnt == 1,
                "expected init called once per non-NULL adapter (%d,%d)",
                irq_adp.init_cnt, dma_adp.init_cnt);

    /* Only EVT_PERI_IRQ (slot 0) is active; EVT_PERI_DMA (slot 2) is inactive */
    TEST_ASSERT(vsf_eda_bmpevt_set(&peri_evts, EVT_PERI_IRQ) == VSF_ERR_NONE,
                "set(EVT_PERI_IRQ) failed");
    TEST_ASSERT(vsf_eda_bmpevt_reset(&peri_evts, EVT_PERI_IRQ | EVT_PERI_DMA) == VSF_ERR_NONE,
                "reset(IRQ|DMA) failed");
    TEST_ASSERT(irq_adp.reset_cnt == 1 && dma_adp.reset_cnt == 0,
                "reset should run only for active set bits (%d,%d)",
                irq_adp.reset_cnt, dma_adp.reset_cnt);

    /* Now activate EVT_PERI_DMA and reset it */
    TEST_ASSERT(vsf_eda_bmpevt_set(&peri_evts, EVT_PERI_DMA) == VSF_ERR_NONE, "set(DMA) failed");
    TEST_ASSERT(vsf_eda_bmpevt_reset(&peri_evts, EVT_PERI_DMA) == VSF_ERR_NONE, "reset(DMA) failed");
    TEST_ASSERT(irq_adp.reset_cnt == 1 && dma_adp.reset_cnt == 1,
                "expected dma_adp reset once (%d,%d)",
                irq_adp.reset_cnt, dma_adp.reset_cnt);

    return 0;
}

int main(void)
{
    vsf_kernel_unit_host_boot();

    if (test_multi_source_readiness_and() != 0 ||
        test_multi_event_dispatch_or() != 0 ||
        test_selective_channel_teardown() != 0 ||
        test_external_adapter_bridging() != 0) {
        return 1;
    }

    printf("PASS: vsf_eda_bmpevt realistic unit tests\n");
    return 0;
}
