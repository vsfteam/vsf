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

#include "component/test/vsf_test/vsf_test.h"
#include "hal_spec_mock_driver.h"
#include "component/test/vsf_test/vsf_spec_seq.h"
#include "vsf_test_arch_spec.h"
#include "vsf_test_hal_spec_adc.h"
#include "vsf_test_hal_spec_dac.h"
#include "vsf_test_hal_spec_dma.h"
#include "vsf_test_hal_spec_eth.h"
#include "vsf_test_hal_spec_exti.h"
#include "vsf_test_hal_spec_flash.h"
#include "vsf_test_hal_spec_gpio.h"
#include "vsf_test_hal_spec_sync.h"
#include "vsf_test_hal_spec_i2c.h"
#include "vsf_test_hal_spec_i2s.h"
#include "vsf_test_hal_spec_pm.h"
#include "vsf_test_hal_spec_pwm.h"
#include "vsf_test_hal_spec_rng.h"
#include "vsf_test_hal_spec_rtc.h"
#include "vsf_test_hal_spec_sdio.h"
#include "vsf_test_hal_spec_spi.h"
#include "vsf_test_hal_spec_timer.h"
#include "vsf_test_hal_spec_usart.h"
#include "vsf_test_hal_spec_wdt.h"

#include <string.h>

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

int main(int argc, char **argv)
{
    char *filtered_argv[16];
    int filtered_argc = 0;

    hal_spec_mock_set_mutant(NULL);
    for (int i = 0; (i < argc) && (filtered_argc < 15); i++) {
        if ((strcmp(argv[i], "--mutant") == 0) && ((i + 1) < argc)) {
            hal_spec_mock_set_mutant(argv[i + 1]);
            i++;
            continue;
        }
        filtered_argv[filtered_argc++] = argv[i];
    }
    filtered_argv[filtered_argc] = NULL;

    static vsf_test_t engine;
    static vsf_spec_runner_t spec_runner;
    static vsf_spec_state_t spec_state;
    static vsf_spec_seq_t spec_seq;
    static vsf_spec_flash_ctx_t flash_ctx;
    static vsf_spec_sync_ctx_t sync_ctx;

    vsf_test_init(&engine, NULL);
    vsf_spec_runner_init(&spec_runner, &spec_state);
    vsf_spec_flash_init(&flash_ctx);
    vsf_spec_flash_attach(&flash_ctx, &spec_runner);
    vsf_spec_sync_init(&sync_ctx, &engine);
    vsf_spec_sync_attach(&sync_ctx, &spec_runner);
    hal_spec_mock_register_all(&engine, &spec_runner, &flash_ctx);
    vsf_spec_seq_mount(&spec_seq, &engine, &spec_runner);

    vsf_spec_register_ops(&spec_runner, &vsf_test_arch_spec_ops);
    vsf_spec_register_ops(&spec_runner, &vsf_test_hal_spec_adc_ops);
    vsf_spec_register_ops(&spec_runner, &vsf_test_hal_spec_dac_ops);
    vsf_spec_register_ops(&spec_runner, &vsf_test_hal_spec_dma_ops);
    vsf_spec_register_ops(&spec_runner, &vsf_test_hal_spec_eth_ops);
    vsf_spec_register_ops(&spec_runner, &vsf_test_hal_spec_exti_ops);
    vsf_spec_register_ops(&spec_runner, &vsf_test_hal_spec_flash_ops);
    vsf_spec_register_ops(&spec_runner, &vsf_test_hal_spec_gpio_ops);
    vsf_spec_register_ops(&spec_runner, &vsf_test_hal_spec_sync_ops);
    vsf_spec_register_ops(&spec_runner, &vsf_test_hal_spec_i2c_ops);
    vsf_spec_register_ops(&spec_runner, &vsf_test_hal_spec_i2s_ops);
    vsf_spec_register_ops(&spec_runner, &vsf_test_hal_spec_pm_ops);
    vsf_spec_register_ops(&spec_runner, &vsf_test_hal_spec_pwm_ops);
    vsf_spec_register_ops(&spec_runner, &vsf_test_hal_spec_rng_ops);
    vsf_spec_register_ops(&spec_runner, &vsf_test_hal_spec_rtc_ops);
    vsf_spec_register_ops(&spec_runner, &vsf_test_hal_spec_sdio_ops);
    vsf_spec_register_ops(&spec_runner, &vsf_test_hal_spec_spi_ops);
    vsf_spec_register_ops(&spec_runner, &vsf_test_hal_spec_timer_ops);
    vsf_spec_register_ops(&spec_runner, &vsf_test_hal_spec_usart_ops);
    vsf_spec_register_ops(&spec_runner, &vsf_test_hal_spec_wdt_ops);
    return vsf_test_cli_run(&engine, filtered_argc, filtered_argv);
}
