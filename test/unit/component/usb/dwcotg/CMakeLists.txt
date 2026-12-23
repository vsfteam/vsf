cmake_minimum_required(VERSION 3.16)
project(vsf_dwcotg_unit C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

set(_dwcotg_libs "")
if(NOT WIN32)
    find_package(Threads REQUIRED)
    list(APPEND _dwcotg_libs Threads::Threads)
endif()

vsf_add_host_suite_exe(test_dwcotg_unit
    TEST_NAME vsf_dwcotg_unit
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test_dwcotg.c"
        "${VSF_ROOT}/source/component/usb/driver/otg/dwcotg/vsf_dwcotg_common.c"
        "${VSF_ROOT}/source/component/usb/driver/otg/dwcotg/vsf_dwcotg_dcd.c"
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
    DRIVER_HEADER "dwcotg_unit_driver.h"
    DEFINITIONS VSF_TEST_CFG_STANDALONE=1
    LIBRARIES ${_dwcotg_libs}
    TIMEOUT 30
    LABELS unit usb
)
