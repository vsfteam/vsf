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

extern void vsf_kernel_unit_host_boot(void);
extern void vsf_kernel_unit_host_pump(void);

#define TEST_EVT_PING   (VSF_EVT_USER + 1)

static int g_init_count = 0;
static int g_ping_count = 0;
static int g_fini_count = 0;

static void test_eda_on_terminate(vsf_eda_t *eda)
{
    (void)eda;
    g_fini_count++;
}

static void test_eda_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    switch (evt) {
        case VSF_EVT_INIT:
            g_init_count++;
            vsf_eda_post_evt(eda, TEST_EVT_PING);
            break;
        case TEST_EVT_PING:
            g_ping_count++;
            vsf_eda_return();
            break;
        default:
            break;
    }
}

int main(void)
{
    vsf_kernel_unit_host_boot();

    vsf_eda_cfg_t cfg = {
        .fn.evthandler = test_eda_evthandler,
        .priority      = vsf_prio_0,
        .on_terminate  = test_eda_on_terminate,
    };
    static vsf_eda_t eda;
    if (vsf_eda_start(&eda, &cfg) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL: vsf_eda_start returned error\n");
        return 1;
    }
    vsf_kernel_unit_host_pump();

    if (g_init_count != 1 || g_ping_count != 1 || g_fini_count != 1) {
        fprintf(stderr, "FAIL: unexpected counts init=%d ping=%d fini=%d\n",
                g_init_count, g_ping_count, g_fini_count);
        return 1;
    }

    printf("PASS: vsf_evtq_list_no_timer\n");
    return 0;
}
