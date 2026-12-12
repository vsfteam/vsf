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

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

int main(int argc, char **argv)
{
    static vsf_test_t engine;
    static vsf_spec_runner_t spec_runner;
    static vsf_spec_state_t spec_state;
    static vsf_spec_flash_ctx_t flash_ctx;

    vsf_test_init(&engine, NULL);
    vsf_spec_runner_init(&spec_runner, &spec_state);
    vsf_spec_flash_init(&flash_ctx);
    vsf_spec_flash_attach(&flash_ctx, &spec_runner);
    vsf_spec_runner_attach(&spec_runner, &engine);
    hal_spec_mock_register_all(&engine, &spec_runner, &flash_ctx);
    return vsf_test_cli_run(&engine, argc, argv);
}
