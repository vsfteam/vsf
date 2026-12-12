cmake_minimum_required(VERSION 3.16)
project(vsf_hal_driver_common_diff C)

enable_testing()

option(VSF_HAL_TEST_TSAN "Enable ThreadSanitizer (TSan) for multi-threaded tests" OFF)

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

set(HAL_REG_DIR "${VSF_ROOT}/test/module/hal/common_regression")

set(HAL_DIFF_COMMON_SOURCES
    "${HAL_REG_DIR}/common_reg_arch.c"
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
    "${VSF_ROOT}/source/utilities/template/vsf_bitmap.c"
    "${VSF_ROOT}/source/hal/driver/common/spi/spi_common.c"
    "${VSF_ROOT}/source/hal/driver/common/gpio/gpio_common.c"
    "${VSF_ROOT}/source/hal/driver/common/i2c/i2c_common.c"
    "${VSF_ROOT}/source/hal/driver/common/usart/usart_common.c"
)

function(configure_diff_target target)
    vsf_configure_host_test(${target}
        INCLUDE_DIRS "${HAL_REG_DIR}"
        DRIVER_HEADER "common_reg_driver.h"
        EXTRA_COMPILE_OPTIONS -O2 -UNDEBUG
        MSVC_COMPILE_OPTIONS /O2 /UNDEBUG
    )
    if(VSF_HAL_TEST_TSAN AND NOT MSVC)
        target_compile_options(${target} PRIVATE -fsanitize=thread -fno-omit-frame-pointer)
        target_link_options(${target} PRIVATE -fsanitize=thread)
    endif()
endfunction()

add_executable(vsf_multiplex_spi_diff
    spi/multiplex_spi_diff.c
    "${VSF_ROOT}/source/hal/driver/common/spi/multiplex_spi.c"
    ${HAL_DIFF_COMMON_SOURCES}
)
configure_diff_target(vsf_multiplex_spi_diff)
add_test(NAME vsf_multiplex_spi_diff COMMAND vsf_multiplex_spi_diff)
set_tests_properties(vsf_multiplex_spi_diff PROPERTIES TIMEOUT 30 LABELS "module;hal")

add_executable(vsf_multiplex_i2c_diff
    i2c/multiplex_i2c_diff.c
    "${VSF_ROOT}/source/hal/driver/common/i2c/multiplex_i2c.c"
    ${HAL_DIFF_COMMON_SOURCES}
)
configure_diff_target(vsf_multiplex_i2c_diff)
add_test(NAME vsf_multiplex_i2c_diff COMMAND vsf_multiplex_i2c_diff)
set_tests_properties(vsf_multiplex_i2c_diff PROPERTIES TIMEOUT 30 LABELS "module;hal")

add_executable(vsf_fifo2req_usart_diff
    usart/fifo2req_usart_diff.c
    "${VSF_ROOT}/source/hal/driver/common/usart/fifo2req_usart.c"
    ${HAL_DIFF_COMMON_SOURCES}
)
configure_diff_target(vsf_fifo2req_usart_diff)
add_test(NAME vsf_fifo2req_usart_diff COMMAND vsf_fifo2req_usart_diff)
set_tests_properties(vsf_fifo2req_usart_diff PROPERTIES TIMEOUT 30 LABELS "module;hal")

add_executable(vsf_fifo2req_spi_diff
    spi/fifo2req_spi_diff.c
    "${VSF_ROOT}/source/hal/driver/common/spi/fifo2req_spi.c"
    ${HAL_DIFF_COMMON_SOURCES}
)
configure_diff_target(vsf_fifo2req_spi_diff)
add_test(NAME vsf_fifo2req_spi_diff COMMAND vsf_fifo2req_spi_diff)
set_tests_properties(vsf_fifo2req_spi_diff PROPERTIES TIMEOUT 30 LABELS "module;hal")

add_executable(vsf_mrequest_i2c_diff
    i2c/mrequest_i2c_diff.c
    "${VSF_ROOT}/source/hal/driver/common/i2c/mrequest_i2c.c"
    ${HAL_DIFF_COMMON_SOURCES}
)
configure_diff_target(vsf_mrequest_i2c_diff)
add_test(NAME vsf_mrequest_i2c_diff COMMAND vsf_mrequest_i2c_diff)
set_tests_properties(vsf_mrequest_i2c_diff PROPERTIES TIMEOUT 30 LABELS "module;hal")

add_executable(vsf_mrequest_i2c_itf_replay
    i2c/mrequest_i2c_itf_replay.c
    "${VSF_ROOT}/source/hal/driver/common/i2c/mrequest_i2c.c"
    ${HAL_DIFF_COMMON_SOURCES}
)
configure_diff_target(vsf_mrequest_i2c_itf_replay)

add_executable(vsf_exti_gpio_diff
    exti/exti_gpio_diff.c
    "${VSF_ROOT}/source/hal/driver/common/gpio/exti_gpio.c"
    ${HAL_DIFF_COMMON_SOURCES}
)
configure_diff_target(vsf_exti_gpio_diff)
add_test(NAME vsf_exti_gpio_diff COMMAND vsf_exti_gpio_diff)
set_tests_properties(vsf_exti_gpio_diff PROPERTIES TIMEOUT 30 LABELS "module;hal")

if(NOT CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    set(VSF_HAL_DRIVER_DIFF_TARGETS
        vsf_multiplex_spi_diff
        vsf_multiplex_i2c_diff
        vsf_fifo2req_usart_diff
        vsf_fifo2req_spi_diff
        vsf_mrequest_i2c_diff
        vsf_exti_gpio_diff
        PARENT_SCOPE
    )
endif()
