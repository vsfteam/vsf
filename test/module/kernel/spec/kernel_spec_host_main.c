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
#include "component/test/vsf_test/vsf_spec_seq.h"
#include "./vsf_test_kernel_spec.h"

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/

extern void vsf_kernel_spec_host_boot(void);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

int main(int argc, char **argv)
{
    vsf_kernel_spec_host_boot();
    static vsf_test_t engine;
    static vsf_spec_runner_t spec_runner;
    static vsf_spec_state_t spec_state;
    static vsf_spec_seq_t spec_seq;

    vsf_test_init(&engine, NULL);
    vsf_spec_runner_init(&spec_runner, &spec_state);
    vsf_spec_seq_mount(&spec_seq, &engine, &spec_runner);
    vsf_test_kernel_spec_register(&engine);
    return vsf_test_cli_run(&engine, argc, argv);
}
