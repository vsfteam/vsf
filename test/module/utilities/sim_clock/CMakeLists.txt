cmake_minimum_required(VERSION 3.16)
project(vsf_sim_clock_tests C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

if(NOT TARGET vsf_sim_clock)
    add_subdirectory("${VSF_ROOT}/test/utilities/sim_clock" vsf_sim_clock_build)
endif()

vsf_add_host_suite_exe(test_sim_clock_worst_case
    TEST_NAME sim_clock_worst_case
    SOURCES
        sim_clock_kernel_stub.c
        test_sim_clock_worst_case.c
        test_sim_clock_soak.c
        "${VSF_ROOT}/source/kernel/vsf_eda.c"
        "${VSF_ROOT}/source/kernel/vsf_evtq_list.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
        "${VSF_ROOT}/source/service/simple_stream/vsf_simple_stream.c"
        "${VSF_ROOT}/source/service/simple_stream/mem_stream/vsf_mem_stream.c"
        "${VSF_ROOT}/source/service/fifo/vsf_fifo.c"
        "${VSF_ROOT}/source/hal/driver/common/usart/usart_common.c"
        "${VSF_ROOT}/source/hal/utilities/stream/usart/vsf_usart_stream.c"
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/source/kernel"
    DRIVER_HEADER "sim_clock_driver.h"
    DEFINITIONS VSF_TEST_CFG_STANDALONE=1
    LIBRARIES vsf_sim_clock
    TIMEOUT 30
    LABELS module utilities sim_clock
)
