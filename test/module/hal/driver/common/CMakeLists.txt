cmake_minimum_required(VERSION 3.16)
project(vsf_hal_driver_common_tsan C)

enable_testing()

option(VSF_HAL_TEST_TSAN "Enable ThreadSanitizer (TSan) for multi-threaded tests" OFF)

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

set(HAL_REG_DIR "${VSF_ROOT}/test/module/hal/common_regression")

function(configure_tsan_target target)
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
    if(NOT WIN32)
        target_link_libraries(${target} PRIVATE pthread)
    endif()
endfunction()

set(HAL_TSAN_COMMON_SOURCES
    tsan_arch.c
    "${VSF_ROOT}/source/utilities/template/vsf_bitmap.c"
    "${VSF_ROOT}/source/hal/driver/common/gpio/gpio_common.c"
    "${VSF_ROOT}/source/hal/driver/common/i2c/i2c_common.c"
)

add_executable(vsf_exti_gpio_tsan
    gpio/exti_gpio_tsan.c
    "${VSF_ROOT}/source/hal/driver/common/gpio/exti_gpio.c"
    ${HAL_TSAN_COMMON_SOURCES}
)
configure_tsan_target(vsf_exti_gpio_tsan)
add_test(NAME vsf_exti_gpio_tsan COMMAND vsf_exti_gpio_tsan)
set_tests_properties(vsf_exti_gpio_tsan PROPERTIES TIMEOUT 30 LABELS "module;hal;tsan")

add_executable(vsf_mrequest_i2c_tsan
    i2c/mrequest_i2c_tsan.c
    "${VSF_ROOT}/source/hal/driver/common/i2c/mrequest_i2c.c"
    ${HAL_TSAN_COMMON_SOURCES}
)
configure_tsan_target(vsf_mrequest_i2c_tsan)
add_test(NAME vsf_mrequest_i2c_tsan COMMAND vsf_mrequest_i2c_tsan)
set_tests_properties(vsf_mrequest_i2c_tsan PROPERTIES TIMEOUT 30 LABELS "module;hal;tsan")

add_custom_target(vsf_tsan_tests DEPENDS vsf_exti_gpio_tsan vsf_mrequest_i2c_tsan)
