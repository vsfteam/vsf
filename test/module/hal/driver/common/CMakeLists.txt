cmake_minimum_required(VERSION 3.16)
project(vsf_hal_driver_common_diff C)

enable_testing()

option(VSF_HAL_TEST_SANITIZERS "Enable ASan and UBSan on GCC/Clang" OFF)
option(VSF_HAL_TEST_TSAN "Enable ThreadSanitizer (TSan) for multi-threaded tests" OFF)
option(VSF_HAL_TEST_COVERAGE "Enable LLVM source-based coverage" OFF)
if(VSF_HAL_TEST_SANITIZERS AND NOT MSVC)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()
if(VSF_HAL_TEST_TSAN AND NOT MSVC)
    add_compile_options(-fsanitize=thread -fno-omit-frame-pointer)
    add_link_options(-fsanitize=thread)
endif()
if(VSF_HAL_TEST_COVERAGE AND NOT MSVC)
    add_compile_options(-fprofile-instr-generate -fcoverage-mapping)
    add_link_options(-fprofile-instr-generate -fcoverage-mapping)
endif()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)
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
    target_include_directories(${target} PRIVATE
        "${HAL_REG_DIR}"
        "${VSF_ROOT}/source"
    )
    target_compile_features(${target} PRIVATE c_std_11)
    target_compile_definitions(${target} PRIVATE
        VSF_DRIVER_HEADER="common_reg_driver.h"
    )
    if(CMAKE_SIZEOF_VOID_P EQUAL 8)
        target_compile_definitions(${target} PRIVATE __CPU_X64__)
    else()
        target_compile_definitions(${target} PRIVATE __CPU_X86__)
    endif()
    if(WIN32)
        target_compile_definitions(${target} PRIVATE __WIN__)
    else()
        target_compile_definitions(${target} PRIVATE __LINUX__)
    endif()
    if(NOT MSVC)
        target_compile_options(${target} PRIVATE -fms-extensions -O2 -UNDEBUG -Wno-inconsistent-dllimport)
    else()
        target_compile_options(${target} PRIVATE /O2 /UNDEBUG)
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
    gpio/exti_gpio_diff.c
    "${VSF_ROOT}/source/hal/driver/common/gpio/exti_gpio.c"
    ${HAL_DIFF_COMMON_SOURCES}
)
configure_diff_target(vsf_exti_gpio_diff)
add_test(NAME vsf_exti_gpio_diff COMMAND vsf_exti_gpio_diff)
set_tests_properties(vsf_exti_gpio_diff PROPERTIES TIMEOUT 30 LABELS "module;hal")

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
configure_diff_target(vsf_exti_gpio_tsan)
if(NOT WIN32)
    target_link_libraries(vsf_exti_gpio_tsan PRIVATE pthread)
endif()
add_test(NAME vsf_exti_gpio_tsan COMMAND vsf_exti_gpio_tsan)
set_tests_properties(vsf_exti_gpio_tsan PROPERTIES TIMEOUT 30 LABELS "module;hal;tsan")

add_executable(vsf_mrequest_i2c_tsan
    i2c/mrequest_i2c_tsan.c
    "${VSF_ROOT}/source/hal/driver/common/i2c/mrequest_i2c.c"
    ${HAL_TSAN_COMMON_SOURCES}
)
configure_diff_target(vsf_mrequest_i2c_tsan)
if(NOT WIN32)
    target_link_libraries(vsf_mrequest_i2c_tsan PRIVATE pthread)
endif()
add_test(NAME vsf_mrequest_i2c_tsan COMMAND vsf_mrequest_i2c_tsan)
set_tests_properties(vsf_mrequest_i2c_tsan PROPERTIES TIMEOUT 30 LABELS "module;hal;tsan")

add_custom_target(vsf_tsan_tests DEPENDS vsf_exti_gpio_tsan vsf_mrequest_i2c_tsan)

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
