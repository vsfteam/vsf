cmake_minimum_required(VERSION 3.16)
cmake_policy(SET CMP0076 NEW)
cmake_policy(SET CMP0079 NEW)

get_filename_component(VSF_PATH "${CMAKE_CURRENT_LIST_DIR}/../../../.." ABSOLUTE)
set(ENV{VSF_PATH} "${VSF_PATH}")

set(CMAKE_C_FLAGS "-O2 -g" CACHE INTERNAL "C compiler common flags")
set(CMAKE_CXX_FLAGS "-O2 -g" CACHE INTERNAL "C++ compiler common flags")
set(CMAKE_ASM_FLAGS "-g" CACHE INTERNAL "asm compiler common flags")
include("${VSF_PATH}/script/cmake/compilers/gnuarmemb.cmake")
set(CMAKE_EXE_LINKER_FLAGS "-Wl,--gc-sections -nostartfiles --specs=${GCC_SPEC}.specs"
    CACHE STRING "exe link flags" FORCE)

project(arm_versatilepb_sdio C ASM)
enable_testing()

set(VSF_TARGET versatilepb)
set(VSF_LIB_NAME vsf_versatilepb_sdio)
set(VSF_TARGET_NAME arm_versatilepb_sdio)
set(VSF_CONFIG_PATH "${CMAKE_CURRENT_LIST_DIR}")

include("${VSF_PATH}/script/cmake/vsf.cmake")

target_sources(${VSF_TARGET_NAME} PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/test_arm_versatilepb_sdio.c"
)

set(VERSATILEPB_LINKER_SCRIPT
    "${VSF_PATH}/source/hal/driver/arm/versatilepb/versatilepb.ld"
)

target_link_options(${VSF_TARGET_NAME} PRIVATE
    "LINKER:-T${VERSATILEPB_LINKER_SCRIPT}"
)

set_target_properties(${VSF_TARGET_NAME} PROPERTIES
    SUFFIX ".elf"
    LINK_DEPENDS "${VERSATILEPB_LINKER_SCRIPT}"
)

find_package(Python3 COMPONENTS Interpreter)
find_program(VSF_QEMU_SYSTEM_ARM qemu-system-arm)
if(Python3_FOUND AND VSF_QEMU_SYSTEM_ARM)
    add_test(
        NAME hal_integ_arm_versatilepb_sdio
        COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_LIST_DIR}/run_qemu_sdio.py"
            --qemu "${VSF_QEMU_SYSTEM_ARM}"
            --elf "$<TARGET_FILE:${VSF_TARGET_NAME}>"
    )
    set_tests_properties(hal_integ_arm_versatilepb_sdio PROPERTIES
        TIMEOUT 30
        LABELS "integration;hal;hal_integ;qemu;sdio"
    )
endif()
