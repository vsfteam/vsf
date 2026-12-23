cmake_minimum_required(VERSION 3.16)
project(vsf_distbus_integ C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

vsf_add_host_suite_exe(test_distbus_integ
    TEST_NAME vsf_distbus_integ
    MAIN "${CMAKE_CURRENT_LIST_DIR}/distbus_integ_main.c"
    SOURCES
        distbus_integ_host_stub.c
        distbus_integ_loopback.c
        vsf_test_distbus_integ.c
        "${VSF_ROOT}/source/service/distbus/vsf_distbus.c"
        "${VSF_ROOT}/source/kernel/vsf_eda.c"
        "${VSF_ROOT}/source/kernel/vsf_evtq_list.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_TEST_CFG_DIR}"
        "${VSF_ROOT}/source/kernel"
    DRIVER_HEADER "distbus_integ_driver.h"
    TIMEOUT 30
    LABELS integration service distbus
)
