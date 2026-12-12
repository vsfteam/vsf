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

#include "./vsf_test_audio_codec_common.h"

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/
/*============================ LOCAL VARIABLES ==============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

#if VSF_USE_TEST == ENABLED

int main(int argc, char **argv)
{
    static vsf_test_t engine;

    vsf_test_init(&engine, NULL);
    VSF_TEST_REGISTER_SUITE(&engine, vsf_test_audio_adpcm);

#if VSF_TEST_AUDIO_HAS_SBC
    VSF_TEST_REGISTER_SUITE(&engine, vsf_test_audio_sbc);
#endif

#if VSF_TEST_AUDIO_HAS_LC3
    VSF_TEST_REGISTER_SUITE(&engine, vsf_test_audio_lc3);
#endif

#if VSF_TEST_AUDIO_HAS_OPUS
    VSF_TEST_REGISTER_SUITE(&engine, vsf_test_audio_opus);
#endif

#if VSF_TEST_AUDIO_HAS_MINIMP3
    VSF_TEST_REGISTER_SUITE(&engine, vsf_test_audio_minimp3);
#endif

#if VSF_TEST_AUDIO_HAS_DR_FLAC
    VSF_TEST_REGISTER_SUITE(&engine, vsf_test_audio_dr_flac);
#endif

    return vsf_test_cli_run(&engine, argc, argv);
}

#else

int main(void)
{
    return 0;
}

#endif
