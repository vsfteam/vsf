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

set(VSF_TEST_STANDALONE_MAIN
    "${VSF_ROOT}/test/cmake/vsf_test_standalone_main.c"
)

set(VSF_TEST_CFG_DIR
    "${VSF_ROOT}/test/cmake/cfg"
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
        get_target_property(_vsf_target_type ${target} TYPE)
        if(_vsf_target_type STREQUAL "EXECUTABLE")
            target_sources(${target} PRIVATE "${VSF_ROOT}/test/cmake/win_crt_nodialog_init.c")
        endif()
    else()
        target_compile_definitions(${target} PRIVATE __LINUX__)
    endif()

    if(DEFINED CMAKE_C_BYTE_ORDER)
        if(CMAKE_C_BYTE_ORDER STREQUAL "BIG_ENDIAN")
            set(_vsf_is_big_endian TRUE)
        else()
            set(_vsf_is_big_endian FALSE)
        endif()
    else()
        include(TestBigEndian)
        test_big_endian(_vsf_is_big_endian)
    endif()

    if(_vsf_is_big_endian)
        target_compile_definitions(${target} PRIVATE __BYTE_ORDER=__BIG_ENDIAN)
        get_target_property(_vsf_target_type ${target} TYPE)
        if(_vsf_target_type STREQUAL "EXECUTABLE")
            get_target_property(_vsf_target_sources ${target} SOURCES)
            if(NOT _vsf_target_sources MATCHES "vsf_arch_abstraction\\.c")
                target_sources(${target} PRIVATE "${VSF_ROOT}/test/cmake/vsf_test_be_bswap.c")
            endif()
        endif()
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

function(vsf_add_host_suite_exe target)
    cmake_parse_arguments(ARG
        "NO_SANITIZERS;NO_COVERAGE;NO_DEFAULT_O2"
        "TEST_NAME;CFG_PROFILE;MAIN;TIMEOUT;DRIVER_HEADER"
        "SOURCES;INCLUDE_DIRS;DEFINITIONS;LIBRARIES;EXTRA_COMPILE_OPTIONS;MSVC_COMPILE_OPTIONS;EXTRA_LINK_OPTIONS;LABELS"
        ${ARGN}
    )

    if(DEFINED ARG_MAIN AND NOT ARG_MAIN STREQUAL "")
        set(_suite_main "${ARG_MAIN}")
    else()
        set(_suite_main "${VSF_TEST_STANDALONE_MAIN}")
    endif()

    add_executable(${target}
        "${_suite_main}"
        ${ARG_SOURCES}
        ${VSF_TEST_ENGINE_SOURCES}
    )

    set(_suite_inc ${ARG_INCLUDE_DIRS})
    if(DEFINED ARG_CFG_PROFILE AND NOT ARG_CFG_PROFILE STREQUAL "")
        list(APPEND _suite_inc "${VSF_TEST_CFG_DIR}/${ARG_CFG_PROFILE}")
    endif()

    set(_suite_opts ${ARG_EXTRA_COMPILE_OPTIONS})
    if(NOT ARG_NO_DEFAULT_O2 AND NOT VSF_HAL_TEST_SANITIZERS AND NOT CMAKE_BUILD_TYPE AND NOT MSVC)
        list(APPEND _suite_opts -O2)
    endif()

    set(_cfg_flags "")
    if(ARG_NO_SANITIZERS)
        list(APPEND _cfg_flags NO_SANITIZERS)
    endif()
    if(ARG_NO_COVERAGE)
        list(APPEND _cfg_flags NO_COVERAGE)
    endif()
    if(DEFINED ARG_DRIVER_HEADER AND NOT ARG_DRIVER_HEADER STREQUAL "")
        list(APPEND _cfg_flags DRIVER_HEADER "${ARG_DRIVER_HEADER}")
    endif()

    vsf_configure_host_test(${target}
        ${_cfg_flags}
        INCLUDE_DIRS ${_suite_inc}
        DEFINITIONS ${ARG_DEFINITIONS}
        EXTRA_COMPILE_OPTIONS ${_suite_opts}
        MSVC_COMPILE_OPTIONS ${ARG_MSVC_COMPILE_OPTIONS}
        EXTRA_LINK_OPTIONS ${ARG_EXTRA_LINK_OPTIONS}
    )

    if(ARG_LIBRARIES)
        target_link_libraries(${target} PRIVATE ${ARG_LIBRARIES})
    endif()

    if(DEFINED ARG_TEST_NAME AND NOT ARG_TEST_NAME STREQUAL "")
        add_test(NAME ${ARG_TEST_NAME} COMMAND ${target} --run "*")
        if(DEFINED ARG_TIMEOUT AND NOT ARG_TIMEOUT STREQUAL "")
            set(_suite_timeout "${ARG_TIMEOUT}")
        else()
            set(_suite_timeout 60)
        endif()
        set_tests_properties(${ARG_TEST_NAME} PROPERTIES TIMEOUT ${_suite_timeout})
        if(ARG_LABELS)
            set_tests_properties(${ARG_TEST_NAME} PROPERTIES LABELS "${ARG_LABELS}")
        endif()
    endif()
endfunction()
