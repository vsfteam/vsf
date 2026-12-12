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

/*============================ INCLUDES ======================================*/

#include "vsf_test_simbus_dual_common.h"

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

static int __simbus_dual_itf_replay_stdin(void);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_hal_simbus_spi_dual = {
    .name = "hal_simbus_spi_dual",
    .tags = "integration,hal,simbus,spi",
    .cap_req = NULL,
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .run_fn = __simbus_dual_spi_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_simbus_spi_dual);

const vsf_test_suite_t vsf_test_hal_simbus_i2c_dual = {
    .name = "hal_simbus_i2c_dual",
    .tags = "integration,hal,simbus,i2c",
    .cap_req = NULL,
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .run_fn = __simbus_dual_i2c_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_simbus_i2c_dual);

const vsf_test_suite_t vsf_test_hal_simbus_usart_dual = {
    .name = "hal_simbus_usart_dual",
    .tags = "integration,hal,simbus,usart",
    .cap_req = NULL,
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = 1u,
    .run_fn = __simbus_dual_usart_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_hal_simbus_usart_dual);

/*============================ IMPLEMENTATION ================================*/

static int __simbus_dual_itf_replay_stdin(void)
{
    vsf_simbus_dual_itf_ctx_t ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.rig = (vsf_simbus_dual_rig_t *)calloc(1u, sizeof(vsf_simbus_dual_rig_t));
    if (ctx.rig == NULL) {
        return 1;
    }
    __simbus_dual_rig_init(ctx.rig);

    for (uint32_t i = 0u; i < sizeof(ctx.buf_a_tx); i++) {
        ctx.buf_a_tx[i] = (uint8_t)(0x10u + i);
        ctx.buf_b_tx[i] = (uint8_t)(0x80u + i);
    }

    char line[256];
    char bus_kind[16] = { 0 };
    int steps = 0;

    while (fgets(line, sizeof(line), stdin) != NULL) {
        char cmd[32] = { 0 };
        if (sscanf(line, "%31s", cmd) != 1) {
            continue;
        }
        if (strcmp(cmd, "BUS") == 0) {
            if (sscanf(line, "BUS %15s", bus_kind) != 1) {
                __simbus_dual_rig_free(ctx.rig);
                return 2;
            }
            if (strcmp(bus_kind, "spi") == 0) {
                __simbus_dual_spi_itf_init(ctx.rig);
            } else if (strcmp(bus_kind, "i2c") == 0) {
                __simbus_dual_i2c_itf_init(ctx.rig);
            } else if (strcmp(bus_kind, "usart") == 0) {
                __simbus_dual_usart_itf_init(ctx.rig);
            }
        } else if (strcmp(cmd, "END") == 0) {
            break;
        } else if (strcmp(cmd, "TXN") == 0) {
            uint32_t txn_id = 0u;
            char peer[16] = { 0 };
            char op[32] = { 0 };
            if (sscanf(line, "TXN %u %15s %31s", &txn_id, peer, op) != 3) {
                __simbus_dual_rig_free(ctx.rig);
                return 3;
            }
            steps++;
            if (strcmp(bus_kind, "spi") == 0) {
                __simbus_dual_spi_itf_step(&ctx, op, line);
            } else if (strcmp(bus_kind, "i2c") == 0) {
                __simbus_dual_i2c_itf_step(&ctx, op, line);
            } else if (strcmp(bus_kind, "usart") == 0) {
                __simbus_dual_usart_itf_step(&ctx, peer, op, line);
            }
        }
    }

    __simbus_dual_rig_free(ctx.rig);
    printf("PASS simbus_dual_itf_replay: bus=%s steps=%d\n", bus_kind, steps);
    return 0;
}

int main(int argc, char **argv)
{
    if ((argc > 1) && (strcmp(argv[1], "--itf-replay") == 0)) {
        return __simbus_dual_itf_replay_stdin();
    }
    static vsf_test_t engine;
    vsf_test_init(&engine, NULL);
    return vsf_test_cli_run(&engine, argc, argv);
}
