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

#include <stdio.h>
#include <string.h>

extern void vsf_kernel_unit_host_boot(void);
extern void vsf_kernel_unit_host_pump(void);

typedef struct waiter_ctx_t {
    vsf_teda_t teda;
    vsf_bmpevt_pender_t pender;
    int get_cnt;
    int cancel_cnt;
    int pending_cnt;
    vsf_sync_reason_t last_reason;
} waiter_ctx_t;

static vsf_bmpevt_t g_bmpevt;
static waiter_ctx_t g_waiter_a;
static waiter_ctx_t g_waiter_b;

static void waiter_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    waiter_ctx_t *ctx = (waiter_ctx_t *)eda;
    if (evt == VSF_EVT_INIT) {
        vsf_err_t err = vsf_eda_bmpevt_pend(&g_bmpevt, &ctx->pender, -1);
        if (err == VSF_ERR_NONE) {
            ctx->get_cnt++;
            ctx->last_reason = VSF_SYNC_GET;
        }
    } else if (evt == VSF_EVT_SYNC_POLL || evt == VSF_EVT_SYNC_CANCEL) {
        vsf_sync_reason_t r = vsf_eda_bmpevt_poll(&g_bmpevt, &ctx->pender, evt);
        ctx->last_reason = r;
        if (r == VSF_SYNC_GET) {
            ctx->get_cnt++;
        } else if (r == VSF_SYNC_CANCEL) {
            ctx->cancel_cnt++;
        } else if (r == VSF_SYNC_PENDING) {
            ctx->pending_cnt++;
        }
    }
}

int main(void)
{
    vsf_kernel_unit_host_boot();

    memset(&g_bmpevt, 0, sizeof(g_bmpevt));
    if (vsf_eda_bmpevt_init(&g_bmpevt, 0u) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL: vsf_eda_bmpevt_init failed\n");
        return 1;
    }

    memset(&g_waiter_a, 0, sizeof(g_waiter_a));
    g_waiter_a.pender.mask = 0x01u;
    g_waiter_a.pender.op = VSF_BMPEVT_OR;

    memset(&g_waiter_b, 0, sizeof(g_waiter_b));
    g_waiter_b.pender.mask = 0x02u;
    g_waiter_b.pender.op = VSF_BMPEVT_OR;

    vsf_eda_cfg_t cfg_a = {
        .fn.evthandler = waiter_evthandler,
        .priority      = vsf_prio_0,
    };
    vsf_eda_cfg_t cfg_b = {
        .fn.evthandler = waiter_evthandler,
        .priority      = vsf_prio_0,
    };

    if (vsf_eda_start(&g_waiter_a.teda.use_as__vsf_eda_t, &cfg_a) != VSF_ERR_NONE ||
        vsf_eda_start(&g_waiter_b.teda.use_as__vsf_eda_t, &cfg_b) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL: vsf_eda_start failed\n");
        return 1;
    }
    vsf_kernel_unit_host_pump();
    g_waiter_a.pending_cnt = 0;

    /* Cancel only bit B (0x02u): waiter B must cancel, waiter A (0x01u) MUST stay pending */
    if (vsf_eda_bmpevt_cancel(&g_bmpevt, 0x02u) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL: vsf_eda_bmpevt_cancel(0x02) failed\n");
        return 1;
    }
    vsf_kernel_unit_host_pump();

    if (g_waiter_a.cancel_cnt != 0 || g_waiter_a.pending_cnt != 1 ||
        g_waiter_a.last_reason != VSF_SYNC_PENDING) {
        fprintf(stderr, "FAIL: waiter A erroneously woke when cancelling unrelated bit (cancel=%d pending=%d reason=%d)\n",
                g_waiter_a.cancel_cnt, g_waiter_a.pending_cnt, (int)g_waiter_a.last_reason);
        return 1;
    }
    if (g_waiter_b.cancel_cnt != 1 || g_waiter_b.last_reason != VSF_SYNC_CANCEL) {
        fprintf(stderr, "FAIL: waiter B did not wake with VSF_SYNC_CANCEL (cnt=%d reason=%d)\n",
                g_waiter_b.cancel_cnt, (int)g_waiter_b.last_reason);
        return 1;
    }

    /* Now cancel bit A (0x01u): waiter A MUST wake with VSF_SYNC_CANCEL */
    if (vsf_eda_bmpevt_cancel(&g_bmpevt, 0x01u) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL: vsf_eda_bmpevt_cancel(0x01) failed\n");
        return 1;
    }
    vsf_kernel_unit_host_pump();

    if (g_waiter_a.cancel_cnt != 1 || g_waiter_a.last_reason != VSF_SYNC_CANCEL) {
        fprintf(stderr, "FAIL: waiter A did not wake when bit A cancelled (cnt=%d reason=%d)\n",
                g_waiter_a.cancel_cnt, (int)g_waiter_a.last_reason);
        return 1;
    }

    printf("PASS: vsf_eda_bmpevt_cancel bitwise mask check\n");
    return 0;
}
