if(COMMAND vsf_add_sources AND NOT (DEFINED VSF_TEST_CFG_STANDALONE AND VSF_TEST_CFG_STANDALONE))
    if(COMMAND vsf_add_include_directories)
        vsf_add_include_directories("${CMAKE_CURRENT_LIST_DIR}")
    endif()
    vsf_add_sources(
        vsf_test_fuzz_replay.c
    )
else()
    cmake_minimum_required(VERSION 3.16)
    if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
        project(vsf_fuzz_replay_tests C)
        enable_testing()
    endif()

    option(VSF_FUZZ_LIBFUZZER "Build with LLVM libFuzzer entrypoint" OFF)

    if(NOT DEFINED VSF_ROOT)
        get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
    endif()

    include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

    set(_fuzz_defs
        VSF_TEST_CFG_STANDALONE=1
        VSF_TEST_CFG_NO_SECTION_SCAN=1
        VSF_USE_TEST=1
    )
    set(_fuzz_extra_compile "")
    set(_fuzz_extra_link "")
    if(VSF_FUZZ_LIBFUZZER AND CMAKE_C_COMPILER_ID MATCHES "Clang")
        list(APPEND _fuzz_defs VSF_FUZZ_LIBFUZZER=1)
        list(APPEND _fuzz_extra_compile -fsanitize=fuzzer)
        list(APPEND _fuzz_extra_link -fsanitize=fuzzer)
    endif()

    add_executable(test_fuzz_replay_host
        "${CMAKE_CURRENT_LIST_DIR}/fuzz_replay_host_main.c"
        "${CMAKE_CURRENT_LIST_DIR}/vsf_test_fuzz_replay.c"
        ${VSF_TEST_ENGINE_SOURCES}
    )

    vsf_configure_host_test(test_fuzz_replay_host
        INCLUDE_DIRS
            "${CMAKE_CURRENT_LIST_DIR}/host"
            "${CMAKE_CURRENT_LIST_DIR}"
        DEFINITIONS
            ${_fuzz_defs}
        EXTRA_COMPILE_OPTIONS
            ${_fuzz_extra_compile}
        EXTRA_LINK_OPTIONS
            ${_fuzz_extra_link}
    )

    if(NOT VSF_FUZZ_LIBFUZZER)
        add_test(NAME fuzz_replay COMMAND test_fuzz_replay_host --run "*")
        set_tests_properties(fuzz_replay PROPERTIES TIMEOUT 30 LABELS "module;component;fuzz")
    endif()
endif()
