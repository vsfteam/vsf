# VSF Generic Clang AST QA CMake Helper
#
# Automatically available after `include(${VSF_PATH}/script/cmake/vsf.cmake)`,
# or standalone via `include(<vsf-root>/script/cmake/vsf_qa.cmake)`.
#
# Usage:
#   vsf_add_qa_target(
#       [NAME <target_name>]            # default: vsf_qa
#       [BUILD_DIR <dir>]               # default: ${CMAKE_BINARY_DIR}
#       [GIT_ROOT <dir>]                # default: ${CMAKE_SOURCE_DIR}
#       [GIT_DIFF <git_ref>]            # optional: incremental check vs git ref
#       [FILES <f1> <f2> ...]           # optional: explicit C source files
#       [DOMAINS <d1> <d2> ...]         # optional: force QA domain(s)
#       [EXTRA_CONFIG <json> ...]       # optional: extra .clang-qa.json overlay(s)
#                                       # (auto-includes ${CMAKE_SOURCE_DIR}/.clang-qa.json if present)
#       [EXTRA_ARGS <arg> ...]          # optional: extra compiler flags for clang-tidy/query
#   )

include_guard(GLOBAL)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON CACHE BOOL "Export compile_commands.json for VSF QA" FORCE)
get_filename_component(_VSF_QA_VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)

function(vsf_add_qa_target)
    set(_options "")
    set(_one_value NAME BUILD_DIR GIT_ROOT GIT_DIFF)
    set(_multi_value FILES DOMAINS EXTRA_CONFIG EXTRA_ARGS)
    cmake_parse_arguments(VSF_QA "${_options}" "${_one_value}" "${_multi_value}" ${ARGN})

    if(NOT VSF_QA_NAME)
        set(VSF_QA_NAME vsf_qa)
    endif()
    if(NOT VSF_QA_BUILD_DIR)
        set(VSF_QA_BUILD_DIR "${CMAKE_BINARY_DIR}")
    endif()
    if(NOT VSF_QA_GIT_ROOT)
        set(VSF_QA_GIT_ROOT "${CMAKE_SOURCE_DIR}")
    endif()

    set(CMAKE_EXPORT_COMPILE_COMMANDS ON CACHE BOOL "Export compile_commands.json for VSF QA" FORCE)

    find_package(Python3 QUIET COMPONENTS Interpreter)
    if(NOT Python3_Interpreter_FOUND)
        message(STATUS "vsf_add_qa_target(${VSF_QA_NAME}): Python3 not found, skipping target")
        return()
    endif()

    set(_qa_cmd
        "${Python3_EXECUTABLE}"
        "${_VSF_QA_VSF_ROOT}/script/qa/run_qa.py"
        -p "${VSF_QA_BUILD_DIR}"
    )

    if(VSF_QA_GIT_DIFF)
        list(APPEND _qa_cmd --git-root "${VSF_QA_GIT_ROOT}" --git-diff "${VSF_QA_GIT_DIFF}")
    endif()

    # Auto-discover outer project .clang-qa.json if present and distinct from VSF's own
    set(_outer_cfg "${CMAKE_SOURCE_DIR}/.clang-qa.json")
    set(_vsf_cfg "${_VSF_QA_VSF_ROOT}/.clang-qa.json")
    if(EXISTS "${_outer_cfg}")
        get_filename_component(_outer_abs "${_outer_cfg}" REALPATH)
        get_filename_component(_vsf_abs "${_vsf_cfg}" REALPATH)
        if(NOT _outer_abs STREQUAL _vsf_abs)
            list(APPEND _qa_cmd --extra-config "${_outer_cfg}")
        endif()
    endif()
    foreach(_cfg IN LISTS VSF_QA_EXTRA_CONFIG)
        list(APPEND _qa_cmd --extra-config "${_cfg}")
    endforeach()

    foreach(_dom IN LISTS VSF_QA_DOMAINS)
        list(APPEND _qa_cmd --domain "${_dom}")
    endforeach()

    # Auto-translate ARM / RISC-V GCC cross-compilers for Clang frontend
    if(CMAKE_C_COMPILER_ID STREQUAL "GNU")
        string(TOLOWER "${CMAKE_C_COMPILER}" _cc_lower)
        if(_cc_lower MATCHES "arm-none-eabi")
            execute_process(
                COMMAND "${CMAKE_C_COMPILER}" -print-sysroot
                OUTPUT_VARIABLE _cross_sysroot
                OUTPUT_STRIP_TRAILING_WHITESPACE
                ERROR_QUIET
            )
            list(APPEND _qa_cmd --extra-arg=--target=arm-none-eabi)
            if(_cross_sysroot)
                list(APPEND _qa_cmd "--extra-arg=--sysroot=${_cross_sysroot}")
            endif()
        elseif(_cc_lower MATCHES "riscv32")
            execute_process(
                COMMAND "${CMAKE_C_COMPILER}" -print-sysroot
                OUTPUT_VARIABLE _cross_sysroot
                OUTPUT_STRIP_TRAILING_WHITESPACE
                ERROR_QUIET
            )
            list(APPEND _qa_cmd --extra-arg=--target=riscv32-unknown-elf)
            if(_cross_sysroot)
                list(APPEND _qa_cmd "--extra-arg=--sysroot=${_cross_sysroot}")
            endif()
        endif()
    endif()

    foreach(_arg IN LISTS VSF_QA_EXTRA_ARGS)
        list(APPEND _qa_cmd "--extra-arg=${_arg}")
    endforeach()

    foreach(_f IN LISTS VSF_QA_FILES)
        list(APPEND _qa_cmd "${_f}")
    endforeach()

    if(NOT TARGET "${VSF_QA_NAME}")
        add_custom_target("${VSF_QA_NAME}"
            COMMAND ${_qa_cmd}
            WORKING_DIRECTORY "${VSF_QA_GIT_ROOT}"
            USES_TERMINAL
            COMMENT "Running VSF Clang AST QA (${VSF_QA_NAME})"
        )
    endif()
endfunction()
