/*****************************************************************************
 *   Copyright(C)2009-2022 by VSF Team                                       *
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

#include "hal/vsf_hal_cfg.h"

#if VSF_HAL_USE_USART == ENABLED

#include "hal/vsf_hal.h"

#include "driver/uart.h"
#include "driver/gpio.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

/*============================ MACROS ========================================*/

#ifndef VSF_HW_USART_CFG_MULTI_CLASS
#   define VSF_HW_USART_CFG_MULTI_CLASS         VSF_USART_CFG_MULTI_CLASS
#endif

#ifndef VSF_HW_USART_RX_BUF_SIZE
#   define VSF_HW_USART_RX_BUF_SIZE             2048
#endif
#ifndef VSF_HW_USART_TX_BUF_SIZE
#   define VSF_HW_USART_TX_BUF_SIZE             2048
#endif
#ifndef VSF_HW_USART_EVT_QUEUE_SIZE
#   define VSF_HW_USART_EVT_QUEUE_SIZE          32
#endif
#ifndef VSF_HW_USART_TASK_STACK_SIZE
#   define VSF_HW_USART_TASK_STACK_SIZE         3072
#endif

#define VSF_USART_CFG_IMP_PREFIX                vsf_hw
#define VSF_USART_CFG_IMP_UPCASE_PREFIX         VSF_HW

/*============================ TYPES =========================================*/

typedef struct VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) {
#if VSF_HW_USART_CFG_MULTI_CLASS == ENABLED
    vsf_usart_t             vsf_usart;
#endif
    uart_port_t             port;
    vsf_hw_usart_pins_t     pins;
    vsf_usart_cfg_t         cfg;
    vsf_usart_irq_mask_t    irq_mask;
    struct {
        volatile bool           is_installed;
        volatile bool           is_enabled;
    } state;
    struct {
        QueueHandle_t           evt_queue;
        TaskHandle_t            task_handle;
        volatile bool           task_stop;
    } worker;
    struct {
        uint8_t                 *buf;
        uint32_t                total;
        volatile uint32_t       done;
        volatile bool           active;
    } rx;
    struct {
        const uint8_t           *buf;
        uint32_t                total;
        volatile uint32_t       done;
        volatile bool           active;
    } tx;
} VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t);

/*============================ IMPLEMENTATION ================================*/

static void __vsf_hw_usart_notify(vsf_hw_usart_t *usart_ptr, vsf_usart_irq_mask_t events)
{
    vsf_usart_irq_mask_t active = events & usart_ptr->irq_mask;
    if ((active != 0) && (usart_ptr->cfg.isr.handler_fn != NULL)) {
        usart_ptr->cfg.isr.handler_fn(usart_ptr->cfg.isr.target_ptr,
                                      (vsf_usart_t *)usart_ptr, active);
    }
}

static void __vsf_hw_usart_pump_rx(vsf_hw_usart_t *usart_ptr, bool timeout_flag)
{
    if (!usart_ptr->state.is_enabled) {
        return;
    }

    if (usart_ptr->rx.active) {
        uint32_t rem = usart_ptr->rx.total - usart_ptr->rx.done;
        if (rem > 0) {
            int n = uart_read_bytes(usart_ptr->port,
                                    usart_ptr->rx.buf + usart_ptr->rx.done,
                                    rem, 0);
            if (n > 0) {
                usart_ptr->rx.done += (uint32_t)n;
            }
        }
        if (usart_ptr->rx.done >= usart_ptr->rx.total) {
            usart_ptr->rx.active = false;
            __vsf_hw_usart_notify(usart_ptr, VSF_USART_IRQ_MASK_RX_CPL);
        } else if (timeout_flag) {
            __vsf_hw_usart_notify(usart_ptr, VSF_USART_IRQ_MASK_RX_TIMEOUT);
        }
    } else {
        size_t buffered = 0;
        if ((uart_get_buffered_data_len(usart_ptr->port, &buffered) == ESP_OK) && (buffered > 0)) {
            vsf_usart_irq_mask_t evt = VSF_USART_IRQ_MASK_RX;
            if (timeout_flag) {
                evt |= VSF_USART_IRQ_MASK_RX_TIMEOUT;
            }
            __vsf_hw_usart_notify(usart_ptr, evt);
        }
    }
}

static void __vsf_hw_usart_pump_tx(vsf_hw_usart_t *usart_ptr)
{
    if (!usart_ptr->state.is_enabled || !usart_ptr->tx.active) {
        return;
    }

    uint32_t rem = usart_ptr->tx.total - usart_ptr->tx.done;
    if (rem > 0) {
        int written = uart_write_bytes(usart_ptr->port,
                                       usart_ptr->tx.buf + usart_ptr->tx.done,
                                       rem);
        if (written > 0) {
            usart_ptr->tx.done += (uint32_t)written;
        }
    }

    if (usart_ptr->tx.done >= usart_ptr->tx.total) {
        if (usart_ptr->irq_mask & VSF_USART_IRQ_MASK_TX_CPL) {
            esp_err_t wait_err = uart_wait_tx_done(usart_ptr->port, pdMS_TO_TICKS(100));
            if (wait_err == ESP_OK) {
                if (usart_ptr->tx.active) {
                    usart_ptr->tx.active = false;
                    __vsf_hw_usart_notify(usart_ptr, VSF_USART_IRQ_MASK_TX_CPL);
                }
            } else if (wait_err != ESP_ERR_TIMEOUT) {
                usart_ptr->tx.active = false;
            }
        } else {
            usart_ptr->tx.active = false;
            __vsf_hw_usart_notify(usart_ptr, VSF_USART_IRQ_MASK_TX_CPL);
        }
    }
}

static void __vsf_hw_usart_task(void *arg)
{
    vsf_hw_usart_t *usart_ptr = (vsf_hw_usart_t *)arg;
    uart_event_t evt;

    while (!usart_ptr->worker.task_stop) {
        TickType_t wait_ticks = usart_ptr->tx.active ? pdMS_TO_TICKS(2) : portMAX_DELAY;
        if (xQueueReceive(usart_ptr->worker.evt_queue, &evt, wait_ticks) == pdTRUE) {
            if (usart_ptr->worker.task_stop) {
                break;
            }
            switch (evt.type) {
            case UART_DATA:
                __vsf_hw_usart_pump_rx(usart_ptr, evt.timeout_flag);
                break;
            case UART_FIFO_OVF:
            case UART_BUFFER_FULL:
                (void)uart_flush_input(usart_ptr->port);
                xQueueReset(usart_ptr->worker.evt_queue);
                __vsf_hw_usart_notify(usart_ptr, VSF_USART_IRQ_MASK_RX_OVERFLOW_ERR);
                break;
            case UART_FRAME_ERR:
                __vsf_hw_usart_notify(usart_ptr, VSF_USART_IRQ_MASK_FRAME_ERR);
                break;
            case UART_PARITY_ERR:
                __vsf_hw_usart_notify(usart_ptr, VSF_USART_IRQ_MASK_PARITY_ERR);
                break;
            case UART_BREAK:
                __vsf_hw_usart_notify(usart_ptr, VSF_USART_IRQ_MASK_BREAK_ERR);
                break;
            default:
                break;
            }
        }
        __vsf_hw_usart_pump_tx(usart_ptr);
    }

    usart_ptr->worker.task_handle = NULL;
    vTaskDelete(NULL);
}

static uart_hw_flowcontrol_t __vsf_hw_usart_flow_ctrl(vsf_usart_mode_t mode, const vsf_hw_usart_pins_t *pins)
{
    uint32_t hw = mode & VSF_USART_HWCONTROL_MASK;
    if ((hw == VSF_USART_RTS_CTS_HWCONTROL) && (pins->rts_pin >= 0) && (pins->cts_pin >= 0)) {
        return UART_HW_FLOWCTRL_CTS_RTS;
    } else if ((hw == VSF_USART_RTS_HWCONTROL) && (pins->rts_pin >= 0)) {
        return UART_HW_FLOWCTRL_RTS;
    } else if ((hw == VSF_USART_CTS_HWCONTROL) && (pins->cts_pin >= 0)) {
        return UART_HW_FLOWCTRL_CTS;
    }
    return UART_HW_FLOWCTRL_DISABLE;
}

vsf_err_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_init)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    vsf_usart_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);

    if ((cfg_ptr->baudrate == 0) || (cfg_ptr->baudrate > SOC_UART_BITRATE_MAX)) {
        return VSF_ERR_NOT_SUPPORT;
    }

    uart_word_length_t word_len = UART_DATA_8_BITS;
    switch (cfg_ptr->mode & VSF_USART_BIT_LENGTH_MASK) {
    case VSF_USART_5_BIT_LENGTH:    word_len = UART_DATA_5_BITS; break;
    case VSF_USART_6_BIT_LENGTH:    word_len = UART_DATA_6_BITS; break;
    case VSF_USART_7_BIT_LENGTH:    word_len = UART_DATA_7_BITS; break;
    case VSF_USART_8_BIT_LENGTH:
    default:                        word_len = UART_DATA_8_BITS; break;
    }

    uart_parity_t parity = UART_PARITY_DISABLE;
    switch (cfg_ptr->mode & VSF_USART_PARITY_MASK) {
    case VSF_USART_EVEN_PARITY:     parity = UART_PARITY_EVEN;    break;
    case VSF_USART_ODD_PARITY:      parity = UART_PARITY_ODD;     break;
    case VSF_USART_NO_PARITY:
    default:                        parity = UART_PARITY_DISABLE; break;
    }

    uart_stop_bits_t stop_bits = UART_STOP_BITS_1;
    switch (cfg_ptr->mode & VSF_USART_STOPBIT_MASK) {
    case VSF_USART_1_5_STOPBIT:     stop_bits = UART_STOP_BITS_1_5; break;
    case VSF_USART_2_STOPBIT:       stop_bits = UART_STOP_BITS_2;   break;
    case VSF_USART_1_STOPBIT:
    default:                        stop_bits = UART_STOP_BITS_1;   break;
    }

    uart_hw_flowcontrol_t flow = __vsf_hw_usart_flow_ctrl(cfg_ptr->mode, &usart_ptr->pins);

    uart_config_t uart_cfg = {
        .baud_rate              = (int)cfg_ptr->baudrate,
        .data_bits              = word_len,
        .parity                 = parity,
        .stop_bits              = stop_bits,
        .flow_ctrl              = flow,
        .rx_flow_ctrl_thresh    = 64,
        .source_clk             = UART_SCLK_DEFAULT,
    };

    if (!usart_ptr->state.is_installed) {
        esp_err_t err = uart_driver_install(usart_ptr->port,
                                            VSF_HW_USART_RX_BUF_SIZE,
                                            VSF_HW_USART_TX_BUF_SIZE,
                                            VSF_HW_USART_EVT_QUEUE_SIZE,
                                            &usart_ptr->worker.evt_queue, 0);
        if (err != ESP_OK) {
            return VSF_ERR_FAIL;
        }
        usart_ptr->state.is_installed = true;
    }

    if (uart_param_config(usart_ptr->port, &uart_cfg) != ESP_OK) {
        return VSF_ERR_FAIL;
    }
    if (uart_set_pin(usart_ptr->port,
                     usart_ptr->pins.tx_pin,
                     usart_ptr->pins.rx_pin,
                     (flow & UART_HW_FLOWCTRL_RTS) ? usart_ptr->pins.rts_pin : UART_PIN_NO_CHANGE,
                     (flow & UART_HW_FLOWCTRL_CTS) ? usart_ptr->pins.cts_pin : UART_PIN_NO_CHANGE) != ESP_OK) {
        return VSF_ERR_FAIL;
    }
    (void)uart_flush_input(usart_ptr->port);
    if (usart_ptr->worker.evt_queue != NULL) {
        xQueueReset(usart_ptr->worker.evt_queue);
    }

    usart_ptr->cfg = *cfg_ptr;
    usart_ptr->rx.active = false;
    usart_ptr->tx.active = false;
    usart_ptr->rx.done = 0;
    usart_ptr->tx.done = 0;
    if ((cfg_ptr->rx_timeout > 0) && (cfg_ptr->rx_timeout <= 126)) {
        (void)uart_set_rx_timeout(usart_ptr->port, (uint8_t)cfg_ptr->rx_timeout);
    }

    if ((cfg_ptr->isr.handler_fn != NULL) && (usart_ptr->worker.task_handle == NULL)) {
        char task_name[16];
        snprintf(task_name, sizeof(task_name), "vsf_uart%d", (int)usart_ptr->port);
        usart_ptr->worker.task_stop = false;
        BaseType_t ok = xTaskCreatePinnedToCore(
            __vsf_hw_usart_task, task_name, VSF_HW_USART_TASK_STACK_SIZE, usart_ptr,
            tskIDLE_PRIORITY + VSF_ARCH_RTOS_CFG_BASE_PRIORITY + 1,
            &usart_ptr->worker.task_handle, VSF_ARCH_RTOS_CFG_CORE_ID);
        if (ok != pdPASS) {
            return VSF_ERR_NOT_ENOUGH_RESOURCES;
        }
    }

    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_fini)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);

    usart_ptr->state.is_enabled = false;
    usart_ptr->rx.active = false;
    usart_ptr->tx.active = false;
    usart_ptr->irq_mask = 0;

    if (usart_ptr->worker.task_handle != NULL) {
        uart_event_t wake = { .type = UART_EVENT_MAX, .size = 0 };
        usart_ptr->worker.task_stop = true;
        if (usart_ptr->worker.evt_queue != NULL) {
            (void)xQueueSend(usart_ptr->worker.evt_queue, &wake, 0);
        }
        for (int i = 0; (i < 50) && (usart_ptr->worker.task_handle != NULL); i++) {
            vTaskDelay(pdMS_TO_TICKS(1));
        }
    }

    if (usart_ptr->state.is_installed) {
        (void)uart_driver_delete(usart_ptr->port);
        usart_ptr->state.is_installed = false;
        usart_ptr->worker.evt_queue = NULL;
    }
}

vsf_err_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_get_configuration)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    vsf_usart_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    *cfg_ptr = usart_ptr->cfg;
    return VSF_ERR_NONE;
}

fsm_rt_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_enable)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    usart_ptr->state.is_enabled = true;
    return fsm_rt_cpl;
}

fsm_rt_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_disable)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    usart_ptr->state.is_enabled = false;
    return fsm_rt_cpl;
}

void VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_irq_enable)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    vsf_usart_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    usart_ptr->irq_mask |= irq_mask;
}

void VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_irq_disable)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    vsf_usart_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    usart_ptr->irq_mask &= ~irq_mask;
}

vsf_usart_irq_mask_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_irq_clear)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    vsf_usart_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    VSF_UNUSED_PARAM(irq_mask);
    return 0;
}

vsf_usart_status_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_status)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    size_t rx_len = 0;
    if (usart_ptr->state.is_installed) {
        (void)uart_get_buffered_data_len(usart_ptr->port, &rx_len);
    }
    return (vsf_usart_status_t) {
        .is_tx_busy     = usart_ptr->tx.active ? 1U : 0U,
        .is_rx_busy     = usart_ptr->rx.active ? 1U : 0U,
        .is_busy        = (usart_ptr->tx.active || usart_ptr->rx.active) ? 1U : 0U,
        .rx_fifo_level  = (uint32_t)(rx_len > 255U ? 255U : rx_len),
    };
}

uint_fast32_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_rxfifo_get_data_count)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    size_t len = 0;
    if (usart_ptr->state.is_installed) {
        (void)uart_get_buffered_data_len(usart_ptr->port, &len);
    }
    return (uint_fast32_t)len;
}

uint_fast32_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_rxfifo_read)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    void *buffer_ptr,
    uint_fast32_t count
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    if (!usart_ptr->state.is_installed || (buffer_ptr == NULL) || (count == 0)) {
        return 0;
    }
    int n = uart_read_bytes(usart_ptr->port, buffer_ptr, count, 0);
    return (n > 0) ? (uint_fast32_t)n : 0;
}

uint_fast32_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_txfifo_get_free_count)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    size_t free_sz = 0;
    if (usart_ptr->state.is_installed) {
        (void)uart_get_tx_buffer_free_size(usart_ptr->port, &free_sz);
    }
    return (uint_fast32_t)free_sz;
}

uint_fast32_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_txfifo_write)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    void *buffer_ptr,
    uint_fast32_t count
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    if (!usart_ptr->state.is_installed || !usart_ptr->state.is_enabled || (buffer_ptr == NULL) || (count == 0)) {
        return 0;
    }
    int n = uart_write_bytes(usart_ptr->port, (const char *)buffer_ptr, count);
    return (n > 0) ? (uint_fast32_t)n : 0;
}

vsf_err_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_request_rx)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    void *buffer_ptr,
    uint_fast32_t count
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    if (!usart_ptr->state.is_installed || (buffer_ptr == NULL) || (count == 0)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (usart_ptr->rx.active) {
        return VSF_ERR_BUSY;
    }

    usart_ptr->rx.buf = (uint8_t *)buffer_ptr;
    usart_ptr->rx.total = (uint32_t)count;
    usart_ptr->rx.done = 0;
    usart_ptr->rx.active = true;

    // Drain already-buffered bytes immediately via event task wake
    if (usart_ptr->worker.evt_queue != NULL) {
        uart_event_t wake = { .type = UART_DATA, .size = 0, .timeout_flag = false };
        (void)xQueueSend(usart_ptr->worker.evt_queue, &wake, 0);
    }
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_request_tx)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    void *buffer_ptr,
    uint_fast32_t count
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    if (!usart_ptr->state.is_installed || (buffer_ptr == NULL) || (count == 0)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (usart_ptr->tx.active) {
        return VSF_ERR_BUSY;
    }

    usart_ptr->tx.buf = (const uint8_t *)buffer_ptr;
    usart_ptr->tx.total = (uint32_t)count;
    usart_ptr->tx.done = 0;
    usart_ptr->tx.active = true;

    int written = uart_write_bytes(usart_ptr->port, (const char *)buffer_ptr, count);
    if (written > 0) {
        usart_ptr->tx.done = (uint32_t)written;
    }

    if (usart_ptr->worker.evt_queue != NULL) {
        uart_event_t wake = { .type = UART_EVENT_MAX, .size = 0 };
        (void)xQueueSend(usart_ptr->worker.evt_queue, &wake, 0);
    }
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_cancel_rx)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    usart_ptr->rx.active = false;
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_cancel_tx)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    usart_ptr->tx.active = false;
    return VSF_ERR_NONE;
}

int_fast32_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_get_rx_count)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    return (int_fast32_t)usart_ptr->rx.done;
}

int_fast32_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_get_tx_count)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    return (int_fast32_t)usart_ptr->tx.done;
}

vsf_usart_capability_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_capability)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);
    return (vsf_usart_capability_t) {
        .irq_mask                    = VSF_USART_IRQ_ALL_BITS_MASK,
        .max_baudrate                = SOC_UART_BITRATE_MAX,
        .min_baudrate                = 300,
        .min_data_bits               = 5,
        .max_data_bits               = 8,
        .txfifo_depth                = SOC_UART_FIFO_LEN,
        .rxfifo_depth                = SOC_UART_FIFO_LEN,
        .support_rx_timeout          = 1,
        .support_send_break          = 1,
        .support_set_and_clear_break = 0,
        .support_sync_clock          = 0,
    };
}

vsf_err_t VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_ctrl)(
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t) *usart_ptr,
    vsf_usart_ctrl_t ctrl,
    void *param
) {
    VSF_HAL_ASSERT(NULL != usart_ptr);

    switch (ctrl) {
    case VSF_USART_CTRL_SEND_BREAK: {
        if (!usart_ptr->state.is_installed) {
            return VSF_ERR_FAIL;
        }
        (void)uart_wait_tx_done(usart_ptr->port, pdMS_TO_TICKS(100));
        uint32_t baud = (usart_ptr->cfg.baudrate != 0u) ? usart_ptr->cfg.baudrate : 115200u;
        uint32_t break_us = (14000000u + baud - 1u) / baud;
        if (break_us < 120u) {
            break_us = 120u;
        }
        if (uart_set_line_inverse(usart_ptr->port, UART_SIGNAL_TXD_INV) != ESP_OK) {
            return VSF_ERR_FAIL;
        }
        if (break_us >= 2000u) {
            vTaskDelay(pdMS_TO_TICKS((break_us + 999u) / 1000u));
        } else {
            esp_rom_delay_us(break_us);
        }
        if (uart_set_line_inverse(usart_ptr->port, UART_SIGNAL_INV_DISABLE) != ESP_OK) {
            return VSF_ERR_FAIL;
        }
        return VSF_ERR_NONE;
    }
    case VSF_HW_USART_CTRL_SET_PINS: {
        if (param == NULL) {
            return VSF_ERR_INVALID_PARAMETER;
        }
        usart_ptr->pins = *(const vsf_hw_usart_pins_t *)param;
        if (usart_ptr->state.is_installed) {
            uart_hw_flowcontrol_t flow = __vsf_hw_usart_flow_ctrl(usart_ptr->cfg.mode, &usart_ptr->pins);
            if (uart_set_pin(usart_ptr->port,
                             usart_ptr->pins.tx_pin,
                             usart_ptr->pins.rx_pin,
                             (flow & UART_HW_FLOWCTRL_RTS) ? usart_ptr->pins.rts_pin : UART_PIN_NO_CHANGE,
                             (flow & UART_HW_FLOWCTRL_CTS) ? usart_ptr->pins.cts_pin : UART_PIN_NO_CHANGE) != ESP_OK) {
                return VSF_ERR_FAIL;
            }
        }
        return VSF_ERR_NONE;
    }
    case VSF_HW_USART_CTRL_SET_LOOPBACK: {
        bool enable = (param != NULL) && (*(const bool *)param);
        if (!usart_ptr->state.is_installed) {
            return VSF_ERR_NOT_READY;
        }
        esp_err_t err = uart_set_loop_back(usart_ptr->port, enable);
        if (err == ESP_OK) {
            (void)uart_flush_input(usart_ptr->port);
            if (usart_ptr->worker.evt_queue != NULL) {
                xQueueReset(usart_ptr->worker.evt_queue);
            }
            return VSF_ERR_NONE;
        }
        return VSF_ERR_FAIL;
    }
    default:
        return VSF_ERR_NOT_SUPPORT;
    }
}

/*============================ INCLUDES ======================================*/

#define VSF_USART_CFG_IRQ_MASK_CHECK_UNIQUE             VSF_HAL_CHECK_MODE_STRICT
#define VSF_USART_CFG_REIMPLEMENT_API_CAPABILITY        ENABLED
#define VSF_USART_CFG_REIMPLEMENT_API_REQUEST           ENABLED
#define VSF_USART_CFG_REIMPLEMENT_API_CTRL              ENABLED
#define VSF_USART_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED
#define VSF_USART_CFG_REIMPLEMENT_API_IRQ_CLEAR         ENABLED

#define VSF_USART_CFG_IMP_LV0(__IDX, __HAL_OP)                                  \
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart_t)                            \
    VSF_MCONNECT(VSF_USART_CFG_IMP_PREFIX, _usart, __IDX) = {                   \
        .port = (uart_port_t)__IDX,                                             \
        .pins =                                                                 \
            {                                                                   \
                .tx_pin = VSF_MCONNECT(VSF_USART_CFG_IMP_UPCASE_PREFIX,         \
                                       _USART, __IDX, _TX_PIN),                 \
                .rx_pin = VSF_MCONNECT(VSF_USART_CFG_IMP_UPCASE_PREFIX,         \
                                       _USART, __IDX, _RX_PIN),                 \
                .rts_pin = VSF_MCONNECT(VSF_USART_CFG_IMP_UPCASE_PREFIX,        \
                                        _USART, __IDX, _RTS_PIN),               \
                .cts_pin = VSF_MCONNECT(VSF_USART_CFG_IMP_UPCASE_PREFIX,        \
                                        _USART, __IDX, _CTS_PIN),               \
            },                                                                  \
        __HAL_OP};

#include "hal/driver/common/usart/usart_template.inc"

#endif      // VSF_HAL_USE_USART
