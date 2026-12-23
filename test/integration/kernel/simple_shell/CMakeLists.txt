cmake_minimum_required(VERSION 3.16)
project(vsf_kernel_simple_shell_integ_tests C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

vsf_add_host_suite_exe(test_kernel_simple_shell_integ
    TEST_NAME kernel_simple_shell_integ
    MAIN "${CMAKE_CURRENT_LIST_DIR}/simple_shell_host_main.c"
    SOURCES
        simple_shell_host_stub.c
        vsf_test_simple_shell_integ.c
        "${VSF_ROOT}/source/kernel/vsf_eda.c"
        "${VSF_ROOT}/source/kernel/vsf_evtq_list.c"
        "${VSF_ROOT}/source/kernel/shell/simple/vsf_simple_bmpevt.c"
        "${VSF_ROOT}/source/kernel/shell/simple/vsf_simple_task.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_TEST_CFG_DIR}"
        "${VSF_ROOT}/source/kernel"
        "${VSF_ROOT}/source/kernel/shell/simple"
    DRIVER_HEADER "simple_shell_driver.h"
    TIMEOUT 30
    LABELS integration kernel shell
)
