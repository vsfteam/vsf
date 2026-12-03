cmake_minimum_required(VERSION 3.16)
project(vsf_heap_fit C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)
set(VSF_HEAP_SOURCE "${VSF_ROOT}/source/service/heap/vsf_heap.c" CACHE FILEPATH "Heap implementation under test")

add_executable(vsf_heap_fit_host_test
    vsf_heap_fit_host_main.c
    vsf_test_heap_fit.unit.c
    vsf_test_simple_case_runner.c
    "${VSF_HEAP_SOURCE}"
    "${VSF_ROOT}/source/hal/arch/vsf_arch_abstraction.c"
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
)
target_include_directories(vsf_heap_fit_host_test PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}"
    "${CMAKE_CURRENT_LIST_DIR}/shim"
    "${VSF_ROOT}/source"
    "${VSF_ROOT}/source/service/heap"
)
target_compile_features(vsf_heap_fit_host_test PRIVATE c_std_11)
target_compile_definitions(vsf_heap_fit_host_test PRIVATE VSF_DRIVER_HEADER="heap_fit_driver.h")
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_compile_definitions(vsf_heap_fit_host_test PRIVATE __CPU_X64__)
else()
    target_compile_definitions(vsf_heap_fit_host_test PRIVATE __CPU_X86__)
endif()
if(WIN32)
    target_compile_definitions(vsf_heap_fit_host_test PRIVATE __WIN__)
else()
    target_compile_definitions(vsf_heap_fit_host_test PRIVATE __LINUX__)
endif()
if(NOT MSVC)
    target_compile_options(vsf_heap_fit_host_test PRIVATE -fms-extensions)
endif()

add_test(NAME vsf_heap_fit COMMAND vsf_heap_fit_host_test)
set_tests_properties(vsf_heap_fit PROPERTIES LABELS "module;service" TIMEOUT 10)
