cmake_minimum_required(VERSION 3.16)
project(vsf_heap_unit C)

enable_testing()

option(VSF_HAL_TEST_SANITIZERS "Enable ASan and UBSan on GCC/Clang" OFF)
option(VSF_HAL_TEST_COVERAGE "Enable LLVM source-based coverage" OFF)
get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)

add_executable(test_heap
    test_heap.c
    "${VSF_ROOT}/source/service/heap/vsf_heap.c"
    "${VSF_ROOT}/source/utilities/template/vsf_list.c"
)
target_include_directories(test_heap PRIVATE "${CMAKE_CURRENT_LIST_DIR}" "${VSF_ROOT}/source")
target_compile_features(test_heap PRIVATE c_std_11)

if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    target_compile_definitions(test_heap PRIVATE __CPU_X64__)
else()
    target_compile_definitions(test_heap PRIVATE __CPU_X86__)
endif()

if(WIN32)
    target_compile_definitions(test_heap PRIVATE __WIN__)
else()
    target_compile_definitions(test_heap PRIVATE __LINUX__)
endif()

if(NOT MSVC)
    target_compile_options(test_heap PRIVATE -fms-extensions -Wno-inconsistent-dllimport)
    if(VSF_HAL_TEST_SANITIZERS)
        target_compile_options(test_heap PRIVATE -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer)
        target_link_options(test_heap PRIVATE -fsanitize=address,undefined)
    endif()
    if(VSF_HAL_TEST_COVERAGE)
        target_compile_options(test_heap PRIVATE -fprofile-instr-generate -fcoverage-mapping)
        target_link_options(test_heap PRIVATE -fprofile-instr-generate -fcoverage-mapping)
    endif()
endif()

add_test(NAME vsf_heap_unit COMMAND test_heap)
set_tests_properties(vsf_heap_unit PROPERTIES TIMEOUT 30 LABELS "unit;service")
