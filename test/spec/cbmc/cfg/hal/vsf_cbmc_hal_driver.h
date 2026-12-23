#if defined(VSF_CBMC_USE_SWI_TEMPLATE) && !defined(VSF_CBMC_SWI_DRIVER_DECLARED)
#define VSF_CBMC_SWI_DRIVER_DECLARED
typedef int IRQn_Type;
#define VSF_DEV_SWI_NUM  1
#define VSF_DEV_SWI_LIST 0
extern void NVIC_DisableIRQ(IRQn_Type irq);
extern void NVIC_EnableIRQ(IRQn_Type irq);
extern void NVIC_SetPriority(IRQn_Type irq, uint32_t priority);
extern void NVIC_SetPendingIRQ(IRQn_Type irq);
#endif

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

#endif

#endif
