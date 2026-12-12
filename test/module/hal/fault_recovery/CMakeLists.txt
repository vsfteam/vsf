if(COMMAND vsf_add_sources AND NOT (DEFINED VSF_TEST_CFG_STANDALONE AND VSF_TEST_CFG_STANDALONE))
    if(COMMAND vsf_add_include_directories)
        vsf_add_include_directories("${CMAKE_CURRENT_LIST_DIR}")
    endif()
    vsf_add_sources(
        vsf_test_hal_fault_recovery.c
    )
else()
    cmake_minimum_required(VERSION 3.16)
    if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
        project(vsf_hal_fault_recovery_tests C)
        enable_testing()
    endif()

    if(NOT DEFINED VSF_ROOT)
        get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
    endif()

    include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

    add_executable(test_hal_fault_recovery_host
        "${CMAKE_CURRENT_LIST_DIR}/hal_fault_recovery_host_main.c"
        "${CMAKE_CURRENT_LIST_DIR}/vsf_test_hal_fault_recovery.c"
        "${VSF_ROOT}/source/hal/driver/common/gpio/gpio_common.c"
        "${VSF_ROOT}/source/hal/driver/common/i2c/i2c_common.c"
        "${VSF_ROOT}/source/hal/driver/common/spi/spi_common.c"
        "${VSF_ROOT}/source/hal/driver/common/usart/usart_common.c"
        ${VSF_TEST_ENGINE_SOURCES}
    )

    vsf_configure_host_test(test_hal_fault_recovery_host
        INCLUDE_DIRS
            "${CMAKE_CURRENT_LIST_DIR}/host"
            "${CMAKE_CURRENT_LIST_DIR}"
        DRIVER_HEADER "hal_fault_recovery_driver.h"
        DEFINITIONS
            VSF_TEST_CFG_NO_SECTION_SCAN=1
    )

    add_test(NAME hal_fault_recovery COMMAND test_hal_fault_recovery_host --run "*")
    set_tests_properties(hal_fault_recovery PROPERTIES TIMEOUT 30 LABELS "module;hal;fault_recovery")
endif()
