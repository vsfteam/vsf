cmake_minimum_required(VERSION 3.21)

get_filename_component(VSF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)
set(VSF_CPU cortex-m4 CACHE STRING "Cortex-M4 or Cortex-M33 target")
set_property(CACHE VSF_CPU PROPERTY STRINGS cortex-m4 cortex-m33)
if(NOT VSF_CPU MATCHES "^cortex-m(4|33)$")
    message(FATAL_ERROR "VSF_CPU must be cortex-m4 or cortex-m33")
endif()

if(NOT CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_SYSTEM_NAME Generic)
    set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
    include("${VSF_ROOT}/script/cmake/compilers/gnuarmemb.cmake")
endif()
project(vsf_cortex_m_compiler C)

set(VSF_SRC_PATH "${VSF_ROOT}/source")
set(VSF_LIB_NAME vsf)
add_library(${VSF_LIB_NAME} INTERFACE)

function(vsf_add_compile_definitions)
    target_compile_definitions(${VSF_LIB_NAME} INTERFACE ${ARGN})
endfunction()

function(vsf_add_sources)
endfunction()

include("${VSF_ROOT}/script/cmake/extensions.cmake")
string(REPLACE "-" "_" VSF_CPU_FILE "${VSF_CPU}")
include("${VSF_ROOT}/script/cmake/targets/arm/__${VSF_CPU_FILE}.cmake")
add_subdirectory("${VSF_SRC_PATH}/hal/arch/arm" vsf-arm)

add_executable(vsf_cortex_m_compiler
    "${CMAKE_CURRENT_LIST_DIR}/../../../source/compiler/main.c"
    "${VSF_SRC_PATH}/utilities/template/vsf_list.c"
)
set_target_properties(vsf_cortex_m_compiler PROPERTIES SUFFIX ".elf")
target_link_libraries(vsf_cortex_m_compiler PRIVATE ${VSF_LIB_NAME})
target_include_directories(vsf_cortex_m_compiler PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/../../../source/compiler"
    "${VSF_SRC_PATH}"
    ${VSF_TARGET_INCLUDE_DIRECTORIES}
)
if(VSF_CPU STREQUAL "cortex-m4")
    target_compile_definitions(vsf_cortex_m_compiler PRIVATE VSF_EXPECT_CORTEX_M4)
else()
    target_compile_definitions(vsf_cortex_m_compiler PRIVATE VSF_EXPECT_CORTEX_M33)
endif()

if(CMAKE_C_COMPILER_ID STREQUAL "IAR")
    target_compile_options(vsf_cortex_m_compiler PRIVATE "--cpu=${VSF_CPU}")
    target_link_options(vsf_cortex_m_compiler PRIVATE
        "--config=${CMAKE_CURRENT_LIST_DIR}/linker.icf" --entry=vsf_compiler_probe
    )
elseif(CMAKE_C_COMPILER_ID STREQUAL "ARMClang")
    target_compile_options(vsf_cortex_m_compiler PRIVATE -ffunction-sections -fms-extensions)
    target_link_options(vsf_cortex_m_compiler PRIVATE
        "LINKER:--scatter=${CMAKE_CURRENT_LIST_DIR}/../../mdk/compiler.sct" LINKER:--entry=vsf_compiler_probe LINKER:--no_scanlib
    )
elseif(CMAKE_C_COMPILER_ID STREQUAL "GNU")
    target_link_options(vsf_cortex_m_compiler PRIVATE -nostdlib LINKER:--entry=vsf_compiler_probe)
else()
    message(FATAL_ERROR "This example requires GNU Arm, IAR Arm, or Arm Compiler 6")
endif()
