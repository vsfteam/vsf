# Board / VSF integration mode (host CI runs this suite inside test_hal_integ_all)
get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)

if(COMMAND vsf_add_sources AND NOT (DEFINED VSF_TEST_CFG_STANDALONE AND VSF_TEST_CFG_STANDALONE))
    vsf_add_include_directories(
        "${CMAKE_CURRENT_LIST_DIR}"
        "${VSF_ROOT}/test/integration/common"
    )
    vsf_add_sources(
        "${CMAKE_CURRENT_LIST_DIR}/vsf_test_dma_cyclic_coherency.c"
    )
endif()
