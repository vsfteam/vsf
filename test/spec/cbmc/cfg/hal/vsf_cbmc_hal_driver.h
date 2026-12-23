#if !defined(__VSF_HEADER_ONLY_SHOW_ARCH_INFO__) && !defined(__VSF_HAL_SHOW_VENDOR_INFO__)

#ifndef VSF_CBMC_VSF_HAL_DRIVER_H
#define VSF_CBMC_VSF_HAL_DRIVER_H

#include "hal/driver/common/template/vsf_template_gpio.h"
#include "hal/driver/common/template/vsf_template_spi.h"
#include "hal/driver/common/template/vsf_template_usart.h"

#define VSF_GPIO_CFG_DEC_PREFIX        mock
#define VSF_GPIO_CFG_DEC_UPCASE_PREFIX MOCK
#include "hal/driver/common/gpio/gpio_template.h"

#define VSF_SPI_CFG_DEC_PREFIX        mock
#define VSF_SPI_CFG_DEC_UPCASE_PREFIX MOCK
#include "hal/driver/common/spi/spi_template.h"

#define VSF_USART_CFG_DEC_PREFIX        mock
#define VSF_USART_CFG_DEC_UPCASE_PREFIX MOCK
#include "hal/driver/common/usart/usart_template.h"

#if VSF_HAL_USE_RNG == ENABLED
#include "hal/driver/common/template/vsf_template_rng.h"
#define VSF_RNG_CFG_DEC_PREFIX          mock
#define VSF_RNG_CFG_DEC_UPCASE_PREFIX   MOCK
#include "hal/driver/common/rng/rng_template.h"
#endif

#endif

#endif
