set(VSF_HAL_CHIP_VENDOR     Artery)
set(VSF_HAL_CHIP_SERIES     AT32F43X)
set(VSF_HAL_CHIP_NAME       AT32F435)

set(VSF_TARGET_DEFINITIONS
    "__Artery__"
    "__AT32F435__"
    "AT32F435ZMT7"
    "USE_STDPERIPH_DRIVER"

    ${VSF_TARGET_DEFINITIONS}
)

include(${VSF_CMAKE_ROOT}/targets/arm/__cortex_m4.cmake)
