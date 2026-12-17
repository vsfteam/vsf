cmake_minimum_required(VERSION 3.16)
cmake_policy(SET CMP0076 NEW)
cmake_policy(SET CMP0079 NEW)

get_filename_component(VSF_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../../../../../.." ABSOLUTE)
set(ENV{VSF_PATH} "${VSF_PATH}")

set(CMAKE_C_FLAGS "-O2 -g" CACHE INTERNAL "C compiler common flags")
set(CMAKE_CXX_FLAGS "-O2 -g" CACHE INTERNAL "C++ compiler common flags")
include("${VSF_PATH}/script/cmake/compilers/gnuarmemb.cmake")
set(CMAKE_EXE_LINKER_FLAGS "-Wl,--gc-sections --specs=${GCC_SPEC}.specs" CACHE STRING "exe link flags" FORCE)

project(vsf_cortex_m_systimer C ASM)
enable_testing()

find_program(QEMU_ARM qemu-system-arm REQUIRED)

set(__SAVED_C_FLAGS "${CMAKE_C_FLAGS}")
set(__SAVED_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
set(__SAVED_ASM_FLAGS "${CMAKE_ASM_FLAGS}")

function(vsf_add_cm_demo demo_name)
    set(CMAKE_C_FLAGS "${__SAVED_C_FLAGS}" CACHE INTERNAL "C compiler common flags" FORCE)
    set(CMAKE_CXX_FLAGS "${__SAVED_CXX_FLAGS}" CACHE INTERNAL "C++ compiler common flags" FORCE)
    set(CMAKE_ASM_FLAGS "${__SAVED_ASM_FLAGS}" CACHE INTERNAL "asm compiler common flags" FORCE)

    set(VSF_CM_DEMO_NAME "${demo_name}")
    set(VSF_CM_APP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/application/${demo_name}")
    set(VSF_CM_BOARD_DIR "${CMAKE_CURRENT_SOURCE_DIR}/board")
    set(VSF_CM_LINKER_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/linker.ld")

    add_subdirectory(
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/${demo_name}"
    )

    add_test(
        NAME "cm_systimer_${demo_name}"
        COMMAND "${QEMU_ARM}"
            -M mps2-an500
            -nographic
            -monitor none
            -serial stdio
            -semihosting-config enable=on,target=native
            -kernel "$<TARGET_FILE:cm_systimer_${demo_name}>"
    )
    set_tests_properties("cm_systimer_${demo_name}" PROPERTIES
        TIMEOUT 20
        LABELS "module;hal"
    )
endfunction()

function(vsf_add_cm_demo_icount target_suffix app_name)
    set(CMAKE_C_FLAGS "${__SAVED_C_FLAGS}" CACHE INTERNAL "C compiler common flags" FORCE)
    set(CMAKE_CXX_FLAGS "${__SAVED_CXX_FLAGS}" CACHE INTERNAL "C++ compiler common flags" FORCE)
    set(CMAKE_ASM_FLAGS "${__SAVED_ASM_FLAGS}" CACHE INTERNAL "asm compiler common flags" FORCE)

    set(VSF_CM_DEMO_NAME "${target_suffix}")
    set(VSF_CM_APP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/application/${app_name}")
    set(VSF_CM_BOARD_DIR "${CMAKE_CURRENT_SOURCE_DIR}/board")
    set(VSF_CM_LINKER_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/linker.ld")

    add_subdirectory(
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/${target_suffix}"
    )

    target_compile_definitions("cm_systimer_${target_suffix}" PRIVATE
        VSF_TEST_SYSTIMER_ICOUNT=1
    )

    add_test(
        NAME "cm_systimer_${target_suffix}"
        COMMAND "${QEMU_ARM}"
            -M mps2-an500
            -icount shift=3,align=off,sleep=off
            -nographic
            -monitor none
            -serial stdio
            -semihosting-config enable=on,target=native
            -kernel "$<TARGET_FILE:cm_systimer_${target_suffix}>"
    )
    set_tests_properties("cm_systimer_${target_suffix}" PROPERTIES
        TIMEOUT 20
        LABELS "module;hal"
    )
endfunction()

vsf_add_cm_demo(tickless_normal)
vsf_add_cm_demo(tick_1khz)
vsf_add_cm_demo(tick_10khz)
vsf_add_cm_demo(normal_tick)
vsf_add_cm_demo(none_tick)
vsf_add_cm_demo(none_notimer)
vsf_add_cm_demo(arch_normal)
vsf_add_cm_demo(arch_normal_weak)
vsf_add_cm_demo(arch_tick)
vsf_add_cm_demo(arch_none)
vsf_add_cm_demo(repro_icsr_rmw)
vsf_add_cm_demo(systick_4bugs)
vsf_add_cm_demo_icount(systick_4bugs_icount systick_4bugs)
vsf_add_cm_demo(systick_multiprio)
