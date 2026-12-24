/*****************************************************************************
 *   Copyright(C)2009-2026 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
 *  You may obtain a copy of the License at                                  *
 *                                                                           *
 *     http://www.apache.org/licenses/LICENSE-2.0                            *
 *                                                                           *
 *  Unless required by applicable law or agreed to in writing, software      *
 *  distributed under the License is distributed on an "AS IS" BASIS,        *
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. *
 *  See the License for the specific language governing permissions and      *
 *  limitations under the License.                                           *
 *                                                                           *
 ****************************************************************************/

/*============================ INCLUDES ======================================*/

#include "sthal.h"

#include <stdio.h>

/*============================ LOCAL VARIABLES ===============================*/

static uint32_t __sthal_test_tick_ms = 0;

/*============================ ARCH / HAL STUBS ==============================*/

bool vsf_arch_init(void)
{
    return true;
}

bool vsf_hal_init(void)
{
    return true;
}

vsf_systimer_tick_t vsf_systimer_get(void)
{
    return (vsf_systimer_tick_t)__sthal_test_tick_ms;
}

vsf_systimer_tick_t vsf_systimer_tick_to_ms(vsf_systimer_tick_t tick)
{
    return tick;
}

/*============================ MAIN ==========================================*/

static int __sthal_check_fixed_macros(void)
{
    if (UART_MODE_RX != (VSF_USART_RX_ENABLE | VSF_USART_TX_DISABLE) ||
        UART_MODE_TX != (VSF_USART_TX_ENABLE | VSF_USART_RX_DISABLE) ||
        USART_MODE_RX != (VSF_USART_RX_ENABLE | VSF_USART_TX_DISABLE) ||
        USART_MODE_TX != (VSF_USART_TX_ENABLE | VSF_USART_RX_DISABLE) ||
        IRDA_MODE_RX != (VSF_USART_RX_ENABLE | VSF_USART_TX_DISABLE) ||
        IRDA_MODE_TX != (VSF_USART_TX_ENABLE | VSF_USART_RX_DISABLE) ||
        SMARTCARD_MODE_RX != (VSF_USART_RX_ENABLE | VSF_USART_TX_DISABLE) ||
        SMARTCARD_MODE_TX != (VSF_USART_TX_ENABLE | VSF_USART_RX_DISABLE)) {
        fprintf(stderr, "sthal TX/RX mode macro inversion detected\n");
        return 1;
    }

    /* Reference I2C macros to guard against self-referential definitions */
    volatile uint32_t i2c_gc  = (uint32_t)I2C_GENERALCALL_ENABLE;
    volatile uint32_t i2c_ns  = (uint32_t)I2C_NOSTRETCH_ENABLE;
    volatile uint32_t i2c_rx  = (uint32_t)I2C_DIRECTION_RECEIVE;
    volatile uint32_t i2c_tx  = (uint32_t)I2C_DIRECTION_TRANSMIT;
    (void)i2c_gc;
    (void)i2c_ns;
    (void)i2c_rx;
    (void)i2c_tx;

    return 0;
}

int main(void)
{
    if (__sthal_check_fixed_macros() != 0) {
        return 1;
    }

    if (HAL_Init() != HAL_OK) {
        fprintf(stderr, "HAL_Init failed\n");
        return 1;
    }

    if (HAL_GetHalVersion() == 0U) {
        fprintf(stderr, "HAL_GetHalVersion returned 0\n");
        return 1;
    }

    __sthal_test_tick_ms = 100U;
    if (__sthal_check_timeout(100U, HAL_MAX_DELAY)) {
        fprintf(stderr, "HAL_MAX_DELAY should never time out\n");
        return 1;
    }
    if (!__sthal_check_timeout(100U, 0U)) {
        fprintf(stderr, "timeout == 0 should time out immediately\n");
        return 1;
    }
    __sthal_test_tick_ms = 105U;
    if (__sthal_check_timeout(100U, 10U)) {
        fprintf(stderr, "5ms elapsed should not exceed 10ms timeout\n");
        return 1;
    }
    __sthal_test_tick_ms = 111U;
    if (!__sthal_check_timeout(100U, 10U)) {
        fprintf(stderr, "11ms elapsed should exceed 10ms timeout\n");
        return 1;
    }

    if (HAL_DeInit() != HAL_OK) {
        fprintf(stderr, "HAL_DeInit failed\n");
        return 1;
    }

    printf("hal_sthal_smoke: PASS\n");
    return 0;
}
