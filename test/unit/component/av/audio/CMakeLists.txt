cmake_minimum_required(VERSION 3.16)
project(vsf_audio_unit C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

vsf_add_host_suite_exe(test_audio
    TEST_NAME vsf_audio_unit
    SOURCES
        test_audio.c
        "${VSF_ROOT}/source/component/av/audio/vsf_audio.c"
        "${VSF_ROOT}/source/component/av/audio/decoder/wav/vsf_wav.c"
        "${VSF_ROOT}/source/component/av/audio/driver/dummy/vsf_audio_dummy.c"
        "${VSF_ROOT}/source/component/av/audio/driver/i2s/vsf_audio_i2s.c"
        "${VSF_ROOT}/source/service/simple_stream/vsf_simple_stream.c"
        "${VSF_ROOT}/source/service/simple_stream/mem_stream/vsf_mem_stream.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
    DRIVER_HEADER "audio_unit_driver.h"
    DEFINITIONS VSF_TEST_CFG_STANDALONE=1
    TIMEOUT 30
    LABELS unit audio
)

if(WIN32 AND NOT VSF_HAL_TEST_COVERAGE AND NOT VSF_HAL_TEST_TSAN)
    vsf_add_host_suite_exe(test_winsound
        TEST_NAME vsf_winsound_unit
        SOURCES
            winsound/test_winsound.c
            "${VSF_ROOT}/source/component/av/audio/vsf_audio.c"
            "${VSF_ROOT}/source/component/av/audio/driver/winsound/vsf_winsound.c"
            "${VSF_ROOT}/source/service/simple_stream/vsf_simple_stream.c"
            "${VSF_ROOT}/source/service/simple_stream/mem_stream/vsf_mem_stream.c"
            "${VSF_ROOT}/source/utilities/template/vsf_list.c"
        INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}/winsound"
        DEFINITIONS VSF_TEST_CFG_STANDALONE=1
        LIBRARIES winmm
        TIMEOUT 30
        LABELS unit audio
    )
endif()
