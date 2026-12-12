if(COMMAND vsf_add_sources AND NOT (DEFINED VSF_TEST_CFG_STANDALONE AND VSF_TEST_CFG_STANDALONE))
    if(COMMAND vsf_add_include_directories)
        vsf_add_include_directories("${CMAKE_CURRENT_LIST_DIR}")
    endif()
    vsf_add_sources(
        vsf_test_coremark.c
    )
else()
    cmake_minimum_required(VERSION 3.16)
    if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
        project(vsf_coremark_tests C)
        enable_testing()
    endif()

    if(NOT DEFINED VSF_ROOT)
        get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
    endif()
    if(NOT DEFINED VSF_COREMARK_PATH)
        set(VSF_COREMARK_PATH "${VSF_ROOT}/source/component/3rd-party/coremark/raw")
    endif()

    if(EXISTS "${VSF_COREMARK_PATH}/core_list_join.c"
       AND EXISTS "${VSF_COREMARK_PATH}/core_matrix.c"
       AND EXISTS "${VSF_COREMARK_PATH}/core_state.c"
       AND EXISTS "${VSF_COREMARK_PATH}/core_util.c")
        include("${VSF_ROOT}/test/cmake/vsf_test_helpers.cmake")

        add_executable(test_coremark_host
            host_port/core_portme.c
            coremark_host_main.c
            vsf_test_coremark.c
            "${VSF_COREMARK_PATH}/core_list_join.c"
            "${VSF_COREMARK_PATH}/core_matrix.c"
            "${VSF_COREMARK_PATH}/core_state.c"
            "${VSF_COREMARK_PATH}/core_util.c"
            ${VSF_TEST_ENGINE_SOURCES}
        )
        vsf_configure_host_test(test_coremark_host
            INCLUDE_DIRS
                "${CMAKE_CURRENT_LIST_DIR}"
                "${CMAKE_CURRENT_LIST_DIR}/host_port"
                "${VSF_COREMARK_PATH}"
            DEFINITIONS
                VSF_TEST_CFG_STANDALONE=1
                VSF_TEST_CFG_NO_SECTION_SCAN=1
                VSF_USE_TEST=1
            EXTRA_COMPILE_OPTIONS
                -O2
            MSVC_COMPILE_OPTIONS
                /O2
        )

        add_test(NAME coremark_host COMMAND test_coremark_host --run coremark)
        set_tests_properties(coremark_host PROPERTIES TIMEOUT 60 LABELS "module;component;coremark")
    endif()
endif()
