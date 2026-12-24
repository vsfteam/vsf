cmake_minimum_required(VERSION 3.16)
project(vsf_mal_unit C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

vsf_add_host_suite_exe(test_cached_mal
    TEST_NAME vsf_cached_mal_unit
    SOURCES
        test_cached_mal.c
        "${VSF_ROOT}/source/component/mal/vsf_mal.c"
        "${VSF_ROOT}/source/component/mal/driver/cached_mal/vsf_cached_mal.c"
        "${VSF_ROOT}/source/kernel/vsf_eda.c"
        "${VSF_ROOT}/source/kernel/vsf_evtq_list.c"
        "${VSF_ROOT}/source/kernel/shell/simple/vsf_simple_task.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
    DRIVER_HEADER "mal_unit_driver.h"
    DEFINITIONS VSF_TEST_CFG_STANDALONE=1
    TIMEOUT 30
    LABELS unit component mal
)
