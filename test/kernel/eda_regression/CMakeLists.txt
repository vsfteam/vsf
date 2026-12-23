cmake_minimum_required(VERSION 3.16)
project(vsf_kernel_eda_regression C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

set(EDA_REG_SOURCES
    vsf_eda_pend_timeout_main.c
    kernel_reg_stub.c
    "${VSF_ROOT}/source/kernel/vsf_eda.c"
    "${VSF_ROOT}/source/kernel/__eda/vsf_eda_sync.c"
    "${VSF_ROOT}/source/kernel/__eda/vsf_eda_timer.c"
    "${VSF_ROOT}/source/kernel/vsf_evtq_list.c"
    "${VSF_ROOT}/source/kernel/vsf_evtq_array.c"
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
)

add_executable(test_eda_pend_timeout ${EDA_REG_SOURCES})
vsf_configure_host_test(test_eda_pend_timeout
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/source/kernel"
)
add_test(NAME eda_pend_timeout COMMAND test_eda_pend_timeout)
set_tests_properties(eda_pend_timeout PROPERTIES TIMEOUT 30 LABELS "module;kernel")

add_executable(test_eda_pend_timeout_array ${EDA_REG_SOURCES})
vsf_configure_host_test(test_eda_pend_timeout_array
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/source/kernel"
    DEFINITIONS
        VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY=DISABLED
)
add_test(NAME eda_pend_timeout_array COMMAND test_eda_pend_timeout_array)
set_tests_properties(eda_pend_timeout_array PROPERTIES TIMEOUT 30 LABELS "module;kernel")
