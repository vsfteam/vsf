cmake_minimum_required(VERSION 3.21)

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
if(NOT CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_SYSTEM_NAME Generic)
    set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
    include("${VSF_ROOT}/script/cmake/compilers/gnuarmemb.cmake")
endif()

project(vsf_kernel_blinky C ASM)
set(ENV{VSF_PATH} "${VSF_ROOT}")
set(VSF_TARGET an500)
set(VSF_CONFIG_PATH "${VSF_ROOT}/example/kernel_test/source")
include("${VSF_ROOT}/script/cmake/vsf.cmake")

target_sources(${PROJECT_NAME} PRIVATE
    "${VSF_CONFIG_PATH}/main_eda_simple.c"
    "${VSF_CONFIG_PATH}/user_retarget.c"
)

if(CMAKE_C_COMPILER_ID STREQUAL "ARMClang")
    set(VSF_LINKER_SCRIPT "${CMAKE_CURRENT_LIST_DIR}/../mdk/Blinky.sct")
    target_link_options(${PROJECT_NAME} PRIVATE
        "LINKER:--scatter=${VSF_LINKER_SCRIPT}" LINKER:--entry=Reset_Handler LINKER:--info=totals
    )
else()
    set(VSF_LINKER_SCRIPT "${VSF_ROOT}/example/template/project/cmake/mps2/linker.ld")
    set(VSF_CALLSTACK_LINKER_SCRIPT "${CMAKE_CURRENT_LIST_DIR}/callstack.ld")
    target_link_options(${PROJECT_NAME} PRIVATE
        "LINKER:-T${VSF_LINKER_SCRIPT}"
        "LINKER:-T${VSF_CALLSTACK_LINKER_SCRIPT}"
    )
endif()
set_target_properties(${PROJECT_NAME} PROPERTIES SUFFIX ".elf")
set_property(TARGET ${PROJECT_NAME} APPEND PROPERTY LINK_DEPENDS ${VSF_LINKER_SCRIPT} ${VSF_CALLSTACK_LINKER_SCRIPT})
