# CMakeLists head

set(ARCH_FOR_arm9                 armv5te         )
set(ARCH_FOR_cortex-m0            armv6s-m        )
set(ARCH_FOR_cortex-m0plus        armv6s-m        )
set(ARCH_FOR_cortex-m3            armv7-m         )
set(ARCH_FOR_cortex-m4            armv7e-m        )
set(ARCH_FOR_cortex-m7            armv7e-m        )
set(ARCH_FOR_cortex-m23           armv8-m.base    )
set(ARCH_FOR_cortex-m33           armv8-m.main+dsp)
set(ARCH_FOR_cortex-m33f          armv8-m.main+dsp+fp)
set(ARCH_FOR_cortex-m33+nodsp     armv8-m.main    )
set(ARCH_FOR_cortex-r4            armv7-r         )
# TODO support cortex-a

set(ARCH_SUB_FOR_arm9             arm9            )
set(ARCH_SUB_FOR_cortex-m0        cortex-m        )
set(ARCH_SUB_FOR_cortex-m0plus    cortex-m        )
set(ARCH_SUB_FOR_cortex-m3        cortex-m        )
set(ARCH_SUB_FOR_cortex-m4        cortex-m        )
set(ARCH_SUB_FOR_cortex-m7        cortex-m        )
set(ARCH_SUB_FOR_cortex-m23       cortex-m        )
set(ARCH_SUB_FOR_cortex-m33       cortex-m        )
set(ARCH_SUB_FOR_cortex-m33+nodsp cortex-m        )
set(ARCH_SUB_FOR_cortex-r4        cortex-r        )
# TODO support cortex-a


if(ARCH_FOR_${VSF_ARCH_NAME})
    set(ARCH_FLAG -march=${ARCH_FOR_${VSF_ARCH_NAME}${VSF_ARCH_EXTENSIONS}})
    set(ARCH_SUB ${ARCH_SUB_FOR_${VSF_ARCH_NAME}})
endif()


get_filename_component(ARM_LINKER_NAME "${CMAKE_LINKER}" NAME_WE)
string(TOLOWER "${ARM_LINKER_NAME}" ARM_LINKER_NAME)

if(CMAKE_C_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$" AND NOT MSVC)
    target_compile_options( ${VSF_LIB_NAME}
        INTERFACE -mabi=aapcs
        INTERFACE ${ARCH_FLAG}
    )

    if(NOT ARM_LINKER_NAME STREQUAL "armlink")
        target_link_options( ${VSF_LIB_NAME}
            INTERFACE -mabi=aapcs
            INTERFACE ${ARCH_FLAG}
        )
    endif()
endif()

if(ARM_LINKER_NAME STREQUAL "armlink" AND VSF_ARMLINK_CPU)
    target_link_options(${VSF_LIB_NAME} INTERFACE "LINKER:--cpu=${VSF_ARMLINK_CPU}")
endif()

add_subdirectory_existed(${ARCH_SUB})
