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
#include <string.h>

/*============================ TYPES =========================================*/

typedef struct __mock_sthal_timer_t {
    vsf_timer_t                  base;
    vsf_timer_irq_mask_t         enabled_irq;
    vsf_timer_irq_mask_t         disabled_irq;
    uint32_t                     irq_enable_calls;
    uint32_t                     irq_disable_calls;
    uint32_t                     req_start_calls;
    vsf_err_t                    req_start_ret;
    uint8_t                      last_req_channel;
    vsf_timer_channel_request_t *last_req_ptr;
    uint32_t                     ctrl_calls;
    uint8_t                      last_ctrl_channel;
    vsf_timer_channel_ctrl_t     last_ctrl_cmd;
    void                        *last_ctrl_param;
    uint32_t                     capture_value_to_return;
} __mock_sthal_timer_t;

/*============================ LOCAL VARIABLES ===============================*/

static uint32_t __sthal_test_tick_ms = 0;

/*============================ MOCK TIMER OPS ================================*/

static void __mock_timer_irq_enable(vsf_timer_t         *timer_ptr,
                                    vsf_timer_irq_mask_t irq_mask)
{
    __mock_sthal_timer_t *mock = (__mock_sthal_timer_t *)timer_ptr;
    mock->enabled_irq          = irq_mask;
    mock->irq_enable_calls++;
}

static void __mock_timer_irq_disable(vsf_timer_t         *timer_ptr,
                                     vsf_timer_irq_mask_t irq_mask)
{
    __mock_sthal_timer_t *mock = (__mock_sthal_timer_t *)timer_ptr;
    mock->disabled_irq         = irq_mask;
    mock->irq_disable_calls++;
}

static vsf_err_t __mock_timer_channel_request_start(
    vsf_timer_t *timer_ptr, uint8_t channel,
    vsf_timer_channel_request_t *request_ptr)
{
    __mock_sthal_timer_t *mock = (__mock_sthal_timer_t *)timer_ptr;
    mock->last_req_channel     = channel;
    mock->last_req_ptr         = request_ptr;
    mock->req_start_calls++;
    return mock->req_start_ret;
}

static vsf_err_t __mock_timer_channel_ctrl(vsf_timer_t             *timer_ptr,
                                           uint8_t                  channel,
                                           vsf_timer_channel_ctrl_t ctrl,
                                           void                    *param)
{
    __mock_sthal_timer_t *mock = (__mock_sthal_timer_t *)timer_ptr;
    mock->last_ctrl_channel    = channel;
    mock->last_ctrl_cmd        = ctrl;
    mock->last_ctrl_param      = param;
    mock->ctrl_calls++;

    if (ctrl == VSF_TIMER_CHANNEL_CTRL_READ_CAPTURE_VALUE) {
        if (param == NULL) {
            return VSF_ERR_INVALID_PARAMETER;
        }
        *(uint32_t *)param = mock->capture_value_to_return;
    }
    return VSF_ERR_NONE;
}

static const vsf_timer_op_t __mock_timer_op = {
    .irq_enable            = __mock_timer_irq_enable,
    .irq_disable           = __mock_timer_irq_disable,
    .channel_request_start = __mock_timer_channel_request_start,
    .channel_ctrl          = __mock_timer_channel_ctrl,
};

static void __sthal_clobber_stack(void)
{
    volatile uint8_t scratch[256];
    for (size_t i = 0; i < sizeof(scratch); i++) {
        scratch[i] = (uint8_t)(0xA5U ^ i);
    }
}

static int __sthal_check_tim_base_start_dma(void)
{
    __mock_sthal_timer_t mock;
    memset(&mock, 0, sizeof(mock));
    mock.base.op      = &__mock_timer_op;
    mock.req_start_ret = VSF_ERR_NONE;

    TIM_HandleTypeDef htim;
    memset(&htim, 0, sizeof(htim));
    htim.Instance = &mock.base;
    htim.State    = HAL_TIM_STATE_READY;

    static const uint32_t periods[3] = { 100U, 200U, 300U };
    if (HAL_TIM_Base_Start_DMA(&htim, periods, 3U) != HAL_OK) {
        fprintf(stderr, "HAL_TIM_Base_Start_DMA success path failed\n");
        return 1;
    }
    __sthal_clobber_stack();

    if ((htim.State != HAL_TIM_STATE_BUSY) ||
        (mock.enabled_irq != VSF_TIMER_IRQ_MASK_REQUEST_CPL) ||
        (mock.last_req_channel != 0U) ||
        (mock.last_req_ptr != &htim.ChannelRequest) ||
        (mock.last_req_ptr->length != 3U) ||
        (mock.last_req_ptr->period_buffer != periods) ||
        (mock.last_req_ptr->period_buffer[0] != 100U) ||
        (mock.last_req_ptr->period_buffer[2] != 300U)) {
        fprintf(stderr, "HAL_TIM_Base_Start_DMA request state/lifetime mismatch\n");
        return 1;
    }

    if (HAL_TIM_Base_Start_DMA(&htim, periods, 3U) != HAL_BUSY) {
        fprintf(stderr, "HAL_TIM_Base_Start_DMA should return HAL_BUSY when busy\n");
        return 1;
    }

    htim.State = HAL_TIM_STATE_READY;
    if ((HAL_TIM_Base_Start_DMA(&htim, NULL, 1U) != HAL_ERROR) ||
        (htim.State != HAL_TIM_STATE_READY)) {
        fprintf(stderr, "HAL_TIM_Base_Start_DMA NULL buffer guard failed\n");
        return 1;
    }

    memset(&mock, 0, sizeof(mock));
    mock.base.op       = &__mock_timer_op;
    mock.req_start_ret = VSF_ERR_FAIL;
    htim.State         = HAL_TIM_STATE_READY;
    if (HAL_TIM_Base_Start_DMA(&htim, periods, 3U) != HAL_ERROR) {
        fprintf(stderr, "HAL_TIM_Base_Start_DMA error path did not return HAL_ERROR\n");
        return 1;
    }
    if ((htim.State != HAL_TIM_STATE_READY) ||
        (mock.irq_disable_calls != 1U) ||
        (mock.disabled_irq != VSF_TIMER_IRQ_MASK_REQUEST_CPL)) {
        fprintf(stderr, "HAL_TIM_Base_Start_DMA error path did not restore state/irq\n");
        return 1;
    }

    return 0;
}

static int __sthal_check_tim_channel_ctrl(void)
{
    static const uint32_t channels[4] = {
        TIM_CHANNEL_1, TIM_CHANNEL_2, TIM_CHANNEL_3, TIM_CHANNEL_4
    };
    static const uint32_t bad_channels[3] = {
        TIM_CHANNEL_ALL, 1U, 0x10U
    };

    __mock_sthal_timer_t mock;
    memset(&mock, 0, sizeof(mock));
    mock.base.op = &__mock_timer_op;

    TIM_HandleTypeDef htim;
    memset(&htim, 0, sizeof(htim));
    htim.Instance = &mock.base;

    TIM_ClearInputConfigTypeDef clear_cfg;
    memset(&clear_cfg, 0, sizeof(clear_cfg));
    clear_cfg.ClearInputState = 1U;

    for (uint8_t i = 0; i < 4U; i++) {
        htim.Lock = HAL_UNLOCKED;
        if (HAL_TIM_ConfigOCrefClear(&htim, &clear_cfg, channels[i]) != HAL_OK) {
            fprintf(stderr, "HAL_TIM_ConfigOCrefClear failed on channel %u\n", i);
            return 1;
        }
        if ((mock.last_ctrl_channel != i) ||
            (mock.last_ctrl_cmd != VSF_TIMER_CHANNEL_CTRL_OUTPUT_CAPTURE_CLEAR) ||
            (mock.last_ctrl_param != &clear_cfg)) {
            fprintf(stderr, "HAL_TIM_ConfigOCrefClear forwarded wrong channel/param\n");
            return 1;
        }

        mock.capture_value_to_return = 0x5A000000U + i;
        uint32_t cap = HAL_TIM_ReadCapturedValue(&htim, channels[i]);
        if ((mock.last_ctrl_channel != i) ||
            (mock.last_ctrl_cmd != VSF_TIMER_CHANNEL_CTRL_READ_CAPTURE_VALUE) ||
            (cap != mock.capture_value_to_return)) {
            fprintf(stderr, "HAL_TIM_ReadCapturedValue mismatch on channel %u\n", i);
            return 1;
        }
    }

    uint32_t calls_before = mock.ctrl_calls;
    for (size_t i = 0; i < sizeof(bad_channels) / sizeof(bad_channels[0]); i++) {
        htim.Lock = HAL_UNLOCKED;
        if ((HAL_TIM_ConfigOCrefClear(&htim, &clear_cfg, bad_channels[i]) != HAL_ERROR) ||
            (htim.Lock != HAL_UNLOCKED)) {
            fprintf(stderr, "HAL_TIM_ConfigOCrefClear accepted invalid channel\n");
            return 1;
        }
        if (HAL_TIM_ReadCapturedValue(&htim, bad_channels[i]) != 0U) {
            fprintf(stderr, "HAL_TIM_ReadCapturedValue accepted invalid channel\n");
            return 1;
        }
    }
    if (mock.ctrl_calls != calls_before) {
        fprintf(stderr, "Invalid TIM channel should not invoke vsf_timer_channel_ctrl\n");
        return 1;
    }

    return 0;
}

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

    if (__sthal_check_tim_base_start_dma() != 0) {
        return 1;
    }

    if (__sthal_check_tim_channel_ctrl() != 0) {
        return 1;
    }

    if (HAL_DeInit() != HAL_OK) {
        fprintf(stderr, "HAL_DeInit failed\n");
        return 1;
    }

    printf("hal_sthal_smoke: PASS\n");
    return 0;
}
