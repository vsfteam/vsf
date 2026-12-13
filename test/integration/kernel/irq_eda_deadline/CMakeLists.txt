cmake_minimum_required(VERSION 3.16)
project(vsf_irq_eda_deadline_tests C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

vsf_add_host_suite_exe(test_irq_eda_deadline_host
    TEST_NAME irq_eda_deadline
    MAIN "${CMAKE_CURRENT_LIST_DIR}/irq_eda_deadline_host_main.c"
    SOURCES
        irq_eda_deadline_host_stub.c
        vsf_test_irq_eda_deadline.c
        "${VSF_ROOT}/source/kernel/vsf_eda.c"
        "${VSF_ROOT}/source/kernel/vsf_evtq_list.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_TEST_CFG_DIR}"
        "${VSF_ROOT}/source/kernel"
        "${VSF_ROOT}/test/integration/common"
    DRIVER_HEADER "irq_eda_deadline_driver.h"
    TIMEOUT 30
    LABELS integration kernel realtime deadline
)
