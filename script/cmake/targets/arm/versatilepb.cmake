set(VSF_HAL_CHIP_VENDOR     arm)
set(VSF_HAL_CHIP_SERIES     versatilepb)
set(VSF_HAL_CHIP_NAME       versatilepb)

set(VSF_TARGET_DEFINITIONS
    "__ARM__"
    "__VERSATILEPB__"

    ${VSF_TARGET_DEFINITIONS}
)

include(${VSF_CMAKE_ROOT}/targets/arm/__arm9.cmake)

set(CMAKE_C_FLAGS
    "-mcpu=arm926ej-s ${CMAKE_C_FLAGS}"
    CACHE INTERNAL "C compiler common flags"
)
set(CMAKE_CXX_FLAGS
    "-mcpu=arm926ej-s ${CMAKE_CXX_FLAGS}"
    CACHE INTERNAL "C++ compiler common flags"
)
set(CMAKE_ASM_FLAGS
    "-mcpu=arm926ej-s ${CMAKE_ASM_FLAGS}"
    CACHE INTERNAL "asm compiler common flags"
)

set(VSF_USART_USE_PL011_UART 1)
