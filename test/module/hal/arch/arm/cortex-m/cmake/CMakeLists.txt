set(VSF_TARGET an500)
set(VSF_LIB_NAME "vsf_cm_${VSF_CM_DEMO_NAME}")
set(VSF_TARGET_NAME "cm_systimer_${VSF_CM_DEMO_NAME}")
set(VSF_CONFIG_PATH "${VSF_CM_APP_DIR}")
list(APPEND VSF_TARGET_INCLUDE_DIRECTORIES "${VSF_CM_BOARD_DIR}")

include("${VSF_PATH}/script/cmake/vsf.cmake")

target_sources(${VSF_TARGET_NAME} PRIVATE
    "${VSF_CM_BOARD_DIR}/vsf_board.c"
    "${VSF_CM_APP_DIR}/main.c"
)

target_link_options(${VSF_TARGET_NAME} PRIVATE
    "LINKER:-T${VSF_CM_LINKER_SCRIPT}"
)

set_target_properties(${VSF_TARGET_NAME} PROPERTIES
    SUFFIX ".elf"
    LINK_DEPENDS "${VSF_CM_LINKER_SCRIPT}"
)
