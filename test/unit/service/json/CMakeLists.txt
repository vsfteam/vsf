cmake_minimum_required(VERSION 3.16)
project(vsf_json_unit C)

enable_testing()

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

add_executable(test_json
    test_json.c
    "${VSF_ROOT}/source/service/json/vsf_json.c"
)
vsf_configure_host_test(test_json
    INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}"
)

add_test(NAME vsf_json_unit COMMAND test_json)
set_tests_properties(vsf_json_unit PROPERTIES TIMEOUT 30 LABELS "unit;service")

find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
    add_test(NAME vsf_json_diff
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_LIST_DIR}/test_json_diff.py" "$<TARGET_FILE:test_json>"
    )
    set_tests_properties(vsf_json_diff PROPERTIES TIMEOUT 30 LABELS "unit;service")
endif()
