if(NOT ARM_CMSIS_PATH)
    set(ARM_CMSIS_PATH ${VSF_SRC_PATH}/utilities/compiler/arm/3rd-party/CMSIS)
endif()

set(VSF_ARCH_SERIES         arm)
set(VSF_ARCH_NAME           cortex-m33)

if(NOT DEFINED VSF_ARMLINK_CPU)
    set(VSF_ARMLINK_CPU Cortex-M33)
endif()

list(APPEND VSF_TARGET_INCLUDE_DIRECTORIES
    ${ARM_CMSIS_PATH}/CMSIS/Core/Include
    ${ARM_CMSIS_PATH}/CMSIS/DSP/Include
    ${ARM_CMSIS_PATH}/CMSIS/NN/Include
)

vsf_add_compile_definitions(
    __CPU_ARM__
)

if(CMAKE_C_COMPILER_ID STREQUAL "ARMClang")
    target_compile_options(${VSF_LIB_NAME} INTERFACE -mcpu=cortex-m33 -mthumb)
elseif(CMAKE_C_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$" AND NOT MSVC)
    set(CMAKE_C_FLAGS
        "-mcpu=cortex-m33 -mthumb ${CMAKE_C_FLAGS}"
        CACHE INTERNAL "C compiler common flags"
    )
    set(CMAKE_CXX_FLAGS
        "-mcpu=cortex-m33 -mthumb ${CMAKE_CXX_FLAGS}"
        CACHE INTERNAL "C++ compiler common flags"
    )
    set(CMAKE_ASM_FLAGS
        "-mcpu=cortex-m33 -mthumb ${CMAKE_ASM_FLAGS}"
        CACHE INTERNAL "asm compiler common flags"
    )
endif()
