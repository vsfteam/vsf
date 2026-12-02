cmake_minimum_required(VERSION 3.16)
project(vsf_hal_mreq_diff C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)

set(VSF_MREQ_I2C_BEFORE_SOURCE "" CACHE FILEPATH "Optional pre-fix mrequest_i2c.c")
set(VSF_MREQ_I2C_BEFORE_INCDIR "" CACHE PATH "Optional pre-fix mrequest_i2c.h include root")

set(MREQ_COMMON_SOURCES
    mreq_diff_arch.c
    "${VSF_ROOT}/source/hal/driver/common/i2c/i2c_common.c"
)

function(configure_mreq_target target)
    target_include_directories(${target} PRIVATE
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/source"
    )
    target_compile_features(${target} PRIVATE c_std_11)
    target_compile_definitions(${target} PRIVATE
        VSF_DRIVER_HEADER="mreq_diff_driver.h"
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

add_executable(vsf_mrequest_i2c_diff
    mrequest_i2c_diff.c
    "${VSF_ROOT}/source/hal/driver/common/i2c/mrequest_i2c.c"
    ${MREQ_COMMON_SOURCES}
)
configure_mreq_target(vsf_mrequest_i2c_diff)
add_test(NAME vsf_mrequest_i2c_diff COMMAND vsf_mrequest_i2c_diff)
set_tests_properties(vsf_mrequest_i2c_diff PROPERTIES TIMEOUT 30)

if(VSF_MREQ_I2C_BEFORE_SOURCE)
    add_executable(vsf_mrequest_i2c_diff_before
        mrequest_i2c_diff.c
        "${VSF_MREQ_I2C_BEFORE_SOURCE}"
        ${MREQ_COMMON_SOURCES}
    )
    if(VSF_MREQ_I2C_BEFORE_INCDIR)
        target_include_directories(vsf_mrequest_i2c_diff_before BEFORE PRIVATE
            "${VSF_MREQ_I2C_BEFORE_INCDIR}"
        )
    endif()
    target_compile_definitions(vsf_mrequest_i2c_diff_before PRIVATE MREQ_BEFORE_VERSION=1)
    configure_mreq_target(vsf_mrequest_i2c_diff_before)
endif()
