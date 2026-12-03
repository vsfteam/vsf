cmake_minimum_required(VERSION 3.16)
project(vsf_eda_regression C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)

add_executable(vsf_eda_kernel_reg
    vsf_eda_regression_main.c
    kernel_reg_stub.c
    "${VSF_ROOT}/source/kernel/vsf_eda.c"
    "${VSF_ROOT}/source/kernel/vsf_evtq_list.c"
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
)
target_include_directories(vsf_eda_kernel_reg PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}"
    "${VSF_ROOT}/source"
    "${VSF_ROOT}/source/kernel"
)
target_compile_features(vsf_eda_kernel_reg PRIVATE c_std_11)
target_compile_definitions(vsf_eda_kernel_reg PRIVATE
    VSF_DRIVER_HEADER="eda_reg_driver.h"
)
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_compile_definitions(vsf_eda_kernel_reg PRIVATE __CPU_X64__)
else()
    target_compile_definitions(vsf_eda_kernel_reg PRIVATE __CPU_X86__)
endif()
if(WIN32)
    target_compile_definitions(vsf_eda_kernel_reg PRIVATE __WIN__)
else()
    target_compile_definitions(vsf_eda_kernel_reg PRIVATE __LINUX__)
endif()
if(NOT MSVC)
    target_compile_options(vsf_eda_kernel_reg PRIVATE -fms-extensions)
endif()

add_test(NAME vsf_eda_kernel_reg COMMAND vsf_eda_kernel_reg)
set_tests_properties(vsf_eda_kernel_reg PROPERTIES LABELS "module;kernel" TIMEOUT 30)

add_executable(vsf_eda_kernel_reg_array
    vsf_eda_regression_main.c
    kernel_reg_stub.c
    "${VSF_ROOT}/source/kernel/vsf_eda.c"
    "${VSF_ROOT}/source/kernel/vsf_evtq_array.c"
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
)
target_include_directories(vsf_eda_kernel_reg_array PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}"
    "${VSF_ROOT}/source"
    "${VSF_ROOT}/source/kernel"
)
target_compile_features(vsf_eda_kernel_reg_array PRIVATE c_std_11)
target_compile_definitions(vsf_eda_kernel_reg_array PRIVATE
    VSF_DRIVER_HEADER="eda_reg_driver.h"
    VSF_KERNEL_CFG_SUPPORT_DYNAMIC_PRIOTIRY=DISABLED
)
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_compile_definitions(vsf_eda_kernel_reg_array PRIVATE __CPU_X64__)
else()
    target_compile_definitions(vsf_eda_kernel_reg_array PRIVATE __CPU_X86__)
endif()
if(WIN32)
    target_compile_definitions(vsf_eda_kernel_reg_array PRIVATE __WIN__)
else()
    target_compile_definitions(vsf_eda_kernel_reg_array PRIVATE __LINUX__)
endif()
if(NOT MSVC)
    target_compile_options(vsf_eda_kernel_reg_array PRIVATE -fms-extensions)
endif()

add_test(NAME vsf_eda_kernel_reg_array COMMAND vsf_eda_kernel_reg_array)
set_tests_properties(vsf_eda_kernel_reg_array PROPERTIES LABELS "module;kernel" TIMEOUT 30)
