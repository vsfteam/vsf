cmake_minimum_required(VERSION 3.16)
project(vsf_kernel_bmpevt_integration_tests C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

if(WIN32)
    set(BMPEVT_INTEG_PLATFORM_SOURCES
        "${VSF_ROOT}/source/hal/arch/x86/win/win_generic.c"
    )
    set(BMPEVT_INTEG_PLATFORM_DEFS
        WIN32
        _CRT_SECURE_NO_WARNINGS
        VSF_ARCH_CFG_FIBER_CPU=ENABLED
    )
    set(BMPEVT_INTEG_PLATFORM_LIBS ws2_32 winmm shell32)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(BMPEVT_INTEG_PLATFORM_SOURCES
        "${VSF_ROOT}/source/hal/arch/generic/linux/linux_generic.c"
    )
    set(BMPEVT_INTEG_PLATFORM_DEFS "")
    set(BMPEVT_INTEG_PLATFORM_LIBS pthread rt)
else()
    message(STATUS "Skipping kernel_bmpevt_integration on unsupported host OS: ${CMAKE_SYSTEM_NAME}")
    return()
endif()

vsf_add_host_suite_exe(test_bmpevt_integ
    TEST_NAME kernel_bmpevt_integration
    MAIN "${CMAKE_CURRENT_LIST_DIR}/bmpevt_integ_main.c"
    SOURCES
        test_bmpevt_integ.c
        test_bmpevt_integ_cases.c
        ${BMPEVT_INTEG_PLATFORM_SOURCES}
        "${VSF_ROOT}/source/hal/arch/vsf_arch_abstraction.c"
        "${VSF_ROOT}/source/hal/vsf_hal.c"
        "${VSF_ROOT}/source/kernel/vsf_eda.c"
        "${VSF_ROOT}/source/kernel/vsf_evtq_list.c"
        "${VSF_ROOT}/source/kernel/vsf_kernel_bsp.c"
        "${VSF_ROOT}/source/kernel/vsf_os.c"
        "${VSF_ROOT}/source/service/vsf_service.c"
        "${VSF_ROOT}/source/service/pool/vsf_pool.c"
        "${VSF_ROOT}/source/utilities/template/vsf_bitmap.c"
        "${VSF_ROOT}/source/utilities/template/vsf_list.c"
        "${VSF_ROOT}/source/utilities/template/vsf_queue.c"
    INCLUDE_DIRS
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/source/kernel"
    DRIVER_HEADER "bmpevt_integ_driver.h"
    DEFINITIONS
        __VSF__
        VSF_TEST_CFG_STANDALONE=1
        ${BMPEVT_INTEG_PLATFORM_DEFS}
    LIBRARIES
        ${BMPEVT_INTEG_PLATFORM_LIBS}
    EXTRA_COMPILE_OPTIONS -Wno-cpp
    TIMEOUT 60
    LABELS integration kernel bmpevt
)
