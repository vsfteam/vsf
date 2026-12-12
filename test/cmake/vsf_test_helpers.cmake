include_guard(GLOBAL)

option(VSF_HAL_TEST_SANITIZERS "Enable ASan and UBSan on GCC/Clang" OFF)
option(VSF_HAL_TEST_COVERAGE "Enable LLVM source-based coverage" OFF)

if(NOT DEFINED VSF_ROOT)
    get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
endif()

set(VSF_TEST_ENGINE_SOURCES
    "${VSF_ROOT}/source/component/test/vsf_test/vsf_test.c"
    "${VSF_ROOT}/source/component/test/vsf_test/vsf_test_proto.c"
    "${VSF_ROOT}/source/component/test/vsf_test/vsf_test_persist.c"
    "${VSF_ROOT}/source/component/test/vsf_test/vsf_test_shell.c"
    "${VSF_ROOT}/source/component/test/vsf_test/vsf_test_cli.c"
    "${VSF_ROOT}/source/component/test/vsf_test/vsf_test_perf.c"
    "${VSF_ROOT}/source/component/test/vsf_test/vsf_test_port_stdio.c"
)

set(VSF_TEST_SPEC_SOURCES
    "${VSF_ROOT}/source/component/test/vsf_test/vsf_spec_runner.c"
    "${VSF_ROOT}/source/component/test/vsf_test/vsf_spec_validate.c"
    "${VSF_ROOT}/source/component/test/vsf_test/vsf_spec_seq.c"
)

set(VSF_TEST_ENGINE_SPEC_SOURCES
    ${VSF_TEST_ENGINE_SOURCES}
    ${VSF_TEST_SPEC_SOURCES}
)

function(vsf_configure_host_test target)
    cmake_parse_arguments(ARG
        "NO_SANITIZERS;NO_COVERAGE"
        "DRIVER_HEADER"
        "INCLUDE_DIRS;DEFINITIONS;EXTRA_COMPILE_OPTIONS;MSVC_COMPILE_OPTIONS;EXTRA_LINK_OPTIONS"
        ${ARGN}
    )

    if(ARG_INCLUDE_DIRS)
        target_include_directories(${target} PRIVATE ${ARG_INCLUDE_DIRS})
    endif()
    target_include_directories(${target} PRIVATE "${VSF_ROOT}/source")

    target_compile_features(${target} PRIVATE c_std_11)

    if(DEFINED ARG_DRIVER_HEADER AND NOT ARG_DRIVER_HEADER STREQUAL "")
        target_compile_definitions(${target} PRIVATE
            VSF_DRIVER_HEADER="${ARG_DRIVER_HEADER}"
        )
    endif()
    if(ARG_DEFINITIONS)
        target_compile_definitions(${target} PRIVATE ${ARG_DEFINITIONS})
    endif()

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
        target_compile_options(${target} PRIVATE
            -fms-extensions
            -Wno-inconsistent-dllimport
        )
        if(VSF_HAL_TEST_SANITIZERS AND NOT ARG_NO_SANITIZERS)
            target_compile_options(${target} PRIVATE
                -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all
            )
            target_link_options(${target} PRIVATE
                -fsanitize=address,undefined -fno-sanitize-recover=all
            )
            if(CMAKE_C_COMPILER_ID MATCHES "Clang")
                target_compile_options(${target} PRIVATE -fno-sanitize=function)
                target_link_options(${target} PRIVATE -fno-sanitize=function)
            endif()
        endif()
        if(VSF_HAL_TEST_COVERAGE AND NOT ARG_NO_COVERAGE AND CMAKE_C_COMPILER_ID MATCHES "Clang")
            target_compile_options(${target} PRIVATE -fprofile-instr-generate -fcoverage-mapping)
            target_link_options(${target} PRIVATE -fprofile-instr-generate -fcoverage-mapping)
        endif()
        if(ARG_EXTRA_COMPILE_OPTIONS)
            target_compile_options(${target} PRIVATE ${ARG_EXTRA_COMPILE_OPTIONS})
        endif()
        if(ARG_EXTRA_LINK_OPTIONS)
            target_link_options(${target} PRIVATE ${ARG_EXTRA_LINK_OPTIONS})
        endif()
    else()
        if(ARG_MSVC_COMPILE_OPTIONS)
            target_compile_options(${target} PRIVATE ${ARG_MSVC_COMPILE_OPTIONS})
        endif()
    endif()
endfunction()
