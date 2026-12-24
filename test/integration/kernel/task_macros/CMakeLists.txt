cmake_minimum_required(VERSION 3.16)
project(vsf_task_macros_integration_tests C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

vsf_add_host_suite_exe(test_kernel_task_macros_integ
    TEST_NAME kernel_task_macros_integration
    SOURCES
        task_macros_host_stub.c
        vsf_test_task_macros.c
        "${VSF_ROOT}/source/kernel/vsf_eda.c"
        "${VSF_ROOT}/source/kernel/task/vsf_task.c"
        "${VSF_ROOT}/source/kernel/__eda/vsf_eda_sync.c"
        "${VSF_ROOT}/source/kernel/__eda/vsf_eda_timer.c"
        "${VSF_ROOT}/source/kernel/vsf_evtq_list.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_TEST_CFG_DIR}"
        "${VSF_ROOT}/source/kernel"
        "${VSF_ROOT}/test/integration/common"
    DRIVER_HEADER "task_macros_driver.h"
    DEFINITIONS
        VSF_TEST_CFG_STANDALONE=1
        VSF_KERNEL_CFG_EDA_SUBCALL_HAS_RETURN_VALUE=ENABLED
    TIMEOUT 30
    LABELS integration kernel task
)
