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

#if !defined(VSF_TEST_CFG_STANDALONE) || (VSF_TEST_CFG_STANDALONE != 1)
#include "vsf.h"
#endif

#include "component/test/vsf_test/vsf_test.h"

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/
/*============================ LOCAL VARIABLES ==============================*/
/*============================ GLOBAL VARIABLES ==============================*/

#if VSF_USE_TEST == ENABLED
extern const vsf_test_suite_t vsf_test_storage_perf_littlefs;
extern const vsf_test_suite_t vsf_test_storage_powerloss_littlefs;
#endif

/*============================ IMPLEMENTATION ================================*/

#if VSF_USE_TEST == ENABLED

int main(int argc, char **argv)
{
    static vsf_test_t engine;

    vsf_test_init(&engine, NULL);
    VSF_TEST_REGISTER_SUITE(&engine, vsf_test_storage_perf_littlefs);
    VSF_TEST_REGISTER_SUITE(&engine, vsf_test_storage_powerloss_littlefs);

    return vsf_test_cli_run(&engine, argc, argv);
}

#else

int main(void)
{
    return 0;
}

#endif
