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

#if VSF_HAL_USE_SPI == ENABLED

#include "hal/vsf_hal.h"

#include "driver/spi_master.h"
#include "driver/spi_slave.h"
#include "driver/gpio.h"
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_memory_utils.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include <string.h>

/*============================ MACROS ========================================*/

#ifndef VSF_HW_SPI_CFG_MULTI_CLASS
#define VSF_HW_SPI_CFG_MULTI_CLASS VSF_SPI_CFG_MULTI_CLASS
#endif

#ifndef VSF_HW_SPI_MAX_CLOCK_HZ
#define VSF_HW_SPI_MAX_CLOCK_HZ 20000000UL
#endif
#ifndef VSF_HW_SPI_MAX_TRANSFER_SIZE
#define VSF_HW_SPI_MAX_TRANSFER_SIZE 4092
#endif
#ifndef VSF_HW_SPI_TASK_STACK_SIZE
#define VSF_HW_SPI_TASK_STACK_SIZE 3072
#endif
#ifndef VSF_HW_SPI_SLAVE_FIFO_TIMEOUT_MS
#define VSF_HW_SPI_SLAVE_FIFO_TIMEOUT_MS 500U
#endif
#ifndef VSF_HW_SPI_SLAVE_POLL_SLICE_MS
#define VSF_HW_SPI_SLAVE_POLL_SLICE_MS 20U
#endif

#define VSF_SPI_CFG_IMP_PREFIX        vsf_hw
#define VSF_SPI_CFG_IMP_UPCASE_PREFIX VSF_HW

/*============================ TYPES =========================================*/

typedef struct VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) {
#if VSF_HW_SPI_CFG_MULTI_CLASS == ENABLED
    vsf_spi_t vsf_spi;
#endif
    spi_host_device_t host;
    vsf_hw_spi_pins_t pins;
    vsf_spi_cfg_t cfg;
    vsf_spi_irq_mask_t irq_mask;
    struct {
        bool is_master;
        bool is_initialized;
        bool is_enabled;
        volatile bool is_busy;
    } state;
    struct {
        spi_device_handle_t dev;
        volatile bool in_flight;
    } master;
    struct {
        spi_slave_transaction_t trans;
        uint8_t *dma_tx;
        uint8_t *dma_rx;
        size_t dma_cap;
        volatile bool in_flight;
        volatile bool armed;
    } slave;
    struct {
        SemaphoreHandle_t req_sem;
        TaskHandle_t task_handle;
        volatile bool task_stop;
    } worker;
    struct {
        const void *out_buf;
        void *in_buf;
        uint32_t req_count;
        uint32_t sent_count;
        uint32_t received_count;
        volatile bool cancelled;
    } xfer;
} VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t);

/*============================ IMPLEMENTATION ================================*/

static uint8_t __vsf_hw_spi_word_bytes(vsf_spi_mode_t mode)
{
    uint32_t datasize = mode & VSF_SPI_DATASIZE_MASK;
    if (datasize == VSF_SPI_DATASIZE_32) {
        return 4U;
    } else if (datasize == VSF_SPI_DATASIZE_16) {
        return 2U;
    }
    return 1U;
}

static uint8_t __vsf_hw_spi_idf_mode(vsf_spi_mode_t mode)
{
    switch (mode & VSF_SPI_MODE_MASK) {
    case VSF_SPI_MODE_1:
        return 1;
    case VSF_SPI_MODE_2:
        return 2;
    case VSF_SPI_MODE_3:
        return 3;
    case VSF_SPI_MODE_0:
    default:
        return 0;
    }
}

static bool __vsf_hw_spi_validate_slave_buffers(const void *out_buf, const void *in_buf, uint32_t byte_len)
{
    if ((byte_len == 0U) || ((byte_len & (VSF_HW_SPI_SLAVE_DMA_LENGTH_ALIGN - 1U)) != 0U)) {
        return false;
    }
    if (in_buf != NULL) {
        if ((((uintptr_t)in_buf & (VSF_HW_SPI_SLAVE_DMA_BUFFER_ALIGN - 1U)) != 0U) || !esp_ptr_dma_capable(in_buf)) {
            return false;
        }
    }
    if (out_buf != NULL) {
        if ((((uintptr_t)out_buf & (VSF_HW_SPI_SLAVE_DMA_BUFFER_ALIGN - 1U)) != 0U) || !esp_ptr_dma_capable(out_buf)) {
            return false;
        }
    }
    return true;
}

static bool __vsf_hw_spi_ensure_slave_dma_bufs(vsf_hw_spi_t *spi_ptr, size_t byte_len)
{
    if (spi_ptr->slave.in_flight) {
        return false;
    }

    size_t needed = (byte_len < 256U) ? 256U : ((byte_len + 3U) & ~3U);
    if ((spi_ptr->slave.dma_tx != NULL) && (spi_ptr->slave.dma_rx != NULL) && (spi_ptr->slave.dma_cap >= needed)) {
        return true;
    }

    uint8_t *new_tx = heap_caps_aligned_alloc(16U, needed, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    uint8_t *new_rx = heap_caps_aligned_alloc(16U, needed, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
    if ((new_tx == NULL) || (new_rx == NULL)) {
        if (new_tx != NULL) {
            heap_caps_free(new_tx);
        }
        if (new_rx != NULL) {
            heap_caps_free(new_rx);
        }
        return false;
    }

    if (spi_ptr->slave.dma_tx != NULL) {
        heap_caps_free(spi_ptr->slave.dma_tx);
    }
    if (spi_ptr->slave.dma_rx != NULL) {
        heap_caps_free(spi_ptr->slave.dma_rx);
    }
    spi_ptr->slave.dma_tx = new_tx;
    spi_ptr->slave.dma_rx = new_rx;
    spi_ptr->slave.dma_cap = needed;
    return true;
}

static void IRAM_ATTR __vsf_hw_spi_slave_post_setup_cb(spi_slave_transaction_t *trans)
{
    vsf_hw_spi_t *spi_ptr = (vsf_hw_spi_t *)trans->user;
    if (spi_ptr != NULL) {
        spi_ptr->slave.armed = true;
    }
}

static void __vsf_hw_spi_notify_cpl(vsf_hw_spi_t *spi_ptr)
{
    vsf_spi_irq_mask_t evt = spi_ptr->irq_mask &
                             (VSF_SPI_IRQ_MASK_CPL | VSF_SPI_IRQ_MASK_TX_CPL | VSF_SPI_IRQ_MASK_RX_CPL);
    if ((evt != 0) && (spi_ptr->cfg.isr.handler_fn != NULL)) {
        spi_ptr->cfg.isr.handler_fn(spi_ptr->cfg.isr.target_ptr, (vsf_spi_t *)spi_ptr, evt);
    }
}

static void __vsf_hw_spi_notify_err(vsf_hw_spi_t *spi_ptr)
{
    vsf_spi_irq_mask_t evt = spi_ptr->irq_mask & VSF_SPI_IRQ_MASK_ERR;
    if ((evt != 0) && (spi_ptr->cfg.isr.handler_fn != NULL)) {
        spi_ptr->cfg.isr.handler_fn(spi_ptr->cfg.isr.target_ptr, (vsf_spi_t *)spi_ptr, evt);
    }
}

static esp_err_t __vsf_hw_spi_slave_xfer(vsf_hw_spi_t *spi_ptr, const void *tx_ptr, void *rx_ptr,
                                         uint32_t units, uint8_t word_bytes, uint32_t timeout_ms,
                                         uint32_t *xfer_units_out)
{
    uint32_t byte_len = units * word_bytes;
    if (!__vsf_hw_spi_ensure_slave_dma_bufs(spi_ptr, byte_len)) {
        return ESP_ERR_NO_MEM;
    }

    if (tx_ptr != NULL) {
        memcpy(spi_ptr->slave.dma_tx, tx_ptr, byte_len);
    } else {
        memset(spi_ptr->slave.dma_tx, 0, byte_len);
    }
    memset(spi_ptr->slave.dma_rx, 0, byte_len);

    memset(&spi_ptr->slave.trans, 0, sizeof(spi_ptr->slave.trans));
    spi_ptr->slave.trans.length = byte_len * 8U;
    spi_ptr->slave.trans.tx_buffer = spi_ptr->slave.dma_tx;
    spi_ptr->slave.trans.rx_buffer = spi_ptr->slave.dma_rx;
    spi_ptr->slave.trans.user = spi_ptr;

    spi_ptr->slave.armed = false;
    spi_ptr->slave.in_flight = true;

    if (spi_slave_queue_trans(spi_ptr->host, &spi_ptr->slave.trans, pdMS_TO_TICKS(50)) != ESP_OK) {
        spi_ptr->slave.in_flight = false;
        return ESP_FAIL;
    }

    spi_slave_transaction_t *ret_trans = NULL;
    esp_err_t rerr = ESP_ERR_TIMEOUT;
    if (timeout_ms == 0U) {
        while (!spi_ptr->worker.task_stop && !spi_ptr->xfer.cancelled) {
            rerr = spi_slave_get_trans_result(spi_ptr->host, &ret_trans,
                                              pdMS_TO_TICKS(VSF_HW_SPI_SLAVE_POLL_SLICE_MS));
            if (rerr != ESP_ERR_TIMEOUT) {
                break;
            }
        }
        if ((rerr == ESP_ERR_TIMEOUT) && (spi_ptr->worker.task_stop || spi_ptr->xfer.cancelled)) {
            rerr = spi_slave_get_trans_result(spi_ptr->host, &ret_trans, 0);
        }
    } else {
        uint32_t waited_ms = 0U;
        while (waited_ms < timeout_ms) {
            rerr = spi_slave_get_trans_result(spi_ptr->host, &ret_trans,
                                              pdMS_TO_TICKS(VSF_HW_SPI_SLAVE_POLL_SLICE_MS));
            if (rerr != ESP_ERR_TIMEOUT) {
                break;
            }
            waited_ms += VSF_HW_SPI_SLAVE_POLL_SLICE_MS;
        }
    }

    if (rerr == ESP_OK) {
        spi_ptr->slave.in_flight = false;
        uint32_t xfer_units = (uint32_t)(spi_ptr->slave.trans.trans_len / (word_bytes * 8U));
        if (xfer_units > units) {
            xfer_units = units;
        }
        if ((rx_ptr != NULL) && (xfer_units > 0U) && !((timeout_ms == 0U) && spi_ptr->xfer.cancelled)) {
            memcpy(rx_ptr, spi_ptr->slave.dma_rx, xfer_units * word_bytes);
        }
        if (xfer_units_out != NULL) {
            *xfer_units_out = xfer_units;
        }
    } else if (rerr != ESP_ERR_TIMEOUT) {
        spi_ptr->slave.in_flight = false;
    }
    return rerr;
}

static void __vsf_hw_spi_task(void *arg)
{
    vsf_hw_spi_t *spi_ptr = (vsf_hw_spi_t *)arg;

    while (!spi_ptr->worker.task_stop) {
        if (xSemaphoreTake(spi_ptr->worker.req_sem, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        if (spi_ptr->worker.task_stop) {
            break;
        }
        if (!spi_ptr->state.is_busy) {
            continue;
        }

        uint8_t word_bytes = __vsf_hw_spi_word_bytes(spi_ptr->cfg.mode);
        uint32_t byte_len = spi_ptr->xfer.req_count * word_bytes;
        size_t bits = (size_t)byte_len * 8U;

        if (spi_ptr->state.is_master) {
            /* Strict zero-alloc VSF HAL path:
             * - byte_len <= 4 uses ESP-IDF SPI_TRANS_USE_RXDATA (inline 4B buffer, zero heap alloc, zero tail overwrite).
             * - byte_len > 4 with rx_buf != NULL was validated in _spi_request_transfer() for 4B DMA alignment. */
            bool use_inline_rx = (spi_ptr->xfer.in_buf != NULL) && (byte_len <= 4U);
            spi_transaction_t trans = {
                .flags = use_inline_rx ? SPI_TRANS_USE_RXDATA : 0U,
                .length = bits,
                .rxlength = (spi_ptr->xfer.in_buf != NULL) ? bits : 0U,
                .tx_buffer = spi_ptr->xfer.out_buf,
                .rx_buffer = use_inline_rx ? NULL : spi_ptr->xfer.in_buf,
            };
            spi_ptr->master.in_flight = true;
            esp_err_t err = spi_device_transmit(spi_ptr->master.dev, &trans);
            spi_ptr->master.in_flight = false;

            if ((err == ESP_OK) && use_inline_rx) {
                memcpy(spi_ptr->xfer.in_buf, trans.rx_data, byte_len);
            }

            bool cancelled = spi_ptr->xfer.cancelled;
            spi_ptr->state.is_busy = false;
            if (!cancelled) {
                if (err == ESP_OK) {
                    spi_ptr->xfer.sent_count = spi_ptr->xfer.req_count;
                    spi_ptr->xfer.received_count = (spi_ptr->xfer.in_buf != NULL) ? spi_ptr->xfer.req_count : 0;
                    __vsf_hw_spi_notify_cpl(spi_ptr);
                } else {
                    __vsf_hw_spi_notify_err(spi_ptr);
                }
            }
        } else {
            uint32_t xfer_units = 0U;
            esp_err_t rerr = __vsf_hw_spi_slave_xfer(spi_ptr, spi_ptr->xfer.out_buf, spi_ptr->xfer.in_buf,
                                                     spi_ptr->xfer.req_count, word_bytes, 0U, &xfer_units);
            bool cancelled = spi_ptr->xfer.cancelled;
            spi_ptr->state.is_busy = false;
            if (rerr == ESP_OK) {
                if (!cancelled) {
                    spi_ptr->xfer.sent_count = (spi_ptr->xfer.out_buf != NULL) ? xfer_units : 0U;
                    spi_ptr->xfer.received_count = (spi_ptr->xfer.in_buf != NULL) ? xfer_units : 0U;
                    __vsf_hw_spi_notify_cpl(spi_ptr);
                }
            } else if (rerr != ESP_ERR_TIMEOUT) {
                if (!cancelled) {
                    __vsf_hw_spi_notify_err(spi_ptr);
                }
            }
        }
    }

    spi_ptr->worker.task_handle = NULL;
    vTaskDelete(NULL);
}

static void __vsf_hw_spi_teardown(vsf_hw_spi_t *spi_ptr)
{
    if (!spi_ptr->state.is_master && spi_ptr->slave.in_flight) {
        return;
    }

    if (spi_ptr->worker.task_handle != NULL) {
        spi_ptr->worker.task_stop = true;
        if (spi_ptr->worker.req_sem != NULL) {
            xSemaphoreGive(spi_ptr->worker.req_sem);
        }
        for (int i = 0; (i < 50) && (spi_ptr->worker.task_handle != NULL); i++) {
            vTaskDelay(pdMS_TO_TICKS(1));
        }
    }
    if (spi_ptr->worker.req_sem != NULL) {
        vSemaphoreDelete(spi_ptr->worker.req_sem);
        spi_ptr->worker.req_sem = NULL;
    }

    if (spi_ptr->state.is_initialized) {
        if (spi_ptr->state.is_master) {
            if (spi_ptr->master.dev != NULL) {
                (void)spi_bus_remove_device(spi_ptr->master.dev);
                spi_ptr->master.dev = NULL;
            }
            (void)spi_bus_free(spi_ptr->host);
            if (((spi_ptr->cfg.mode & VSF_SPI_CS_MODE_MASK) == VSF_SPI_CS_SOFTWARE_MODE) &&
                (spi_ptr->pins.cs_pin >= 0)) {
                (void)gpio_reset_pin((gpio_num_t)spi_ptr->pins.cs_pin);
            }
        } else {
            (void)spi_slave_free(spi_ptr->host);
        }
        spi_ptr->state.is_initialized = false;
    }

    if (!spi_ptr->slave.in_flight) {
        if (spi_ptr->slave.dma_tx != NULL) {
            heap_caps_free(spi_ptr->slave.dma_tx);
            spi_ptr->slave.dma_tx = NULL;
        }
        if (spi_ptr->slave.dma_rx != NULL) {
            heap_caps_free(spi_ptr->slave.dma_rx);
            spi_ptr->slave.dma_rx = NULL;
        }
        spi_ptr->slave.dma_cap = 0U;
    }
}

vsf_err_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_init)(VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) * spi_ptr,
                                                          vsf_spi_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(NULL != spi_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);

    if (spi_ptr->slave.in_flight) {
        return VSF_ERR_BUSY;
    }

    if (spi_ptr->state.is_initialized) {
        __vsf_hw_spi_teardown(spi_ptr);
    }

    bool is_master = ((cfg_ptr->mode & VSF_SPI_DIR_MODE_MASK) == VSF_SPI_MASTER);
    uint32_t clk_hz = cfg_ptr->clock_hz;
    if (is_master && ((clk_hz == 0) || (clk_hz > VSF_HW_SPI_MAX_CLOCK_HZ))) {
        return VSF_ERR_NOT_SUPPORT;
    }

    spi_bus_config_t bus_cfg = {
        .mosi_io_num = spi_ptr->pins.mosi_pin,
        .miso_io_num = spi_ptr->pins.miso_pin,
        .sclk_io_num = spi_ptr->pins.sck_pin,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = VSF_HW_SPI_MAX_TRANSFER_SIZE,
    };

    uint8_t idf_mode = __vsf_hw_spi_idf_mode(cfg_ptr->mode);
    bool lsb_first = ((cfg_ptr->mode & VSF_SPI_BIT_ORDER_MASK) == VSF_SPI_LSB_FIRST);
    bool hw_cs = ((cfg_ptr->mode & VSF_SPI_CS_MODE_MASK) == VSF_SPI_CS_HARDWARE_MODE);

    if (is_master) {
        if (spi_bus_initialize(spi_ptr->host, &bus_cfg, SPI_DMA_CH_AUTO) != ESP_OK) {
            return VSF_ERR_FAIL;
        }
        spi_device_interface_config_t dev_cfg = {
            .clock_speed_hz = (int)clk_hz,
            .mode = idf_mode,
            .spics_io_num = hw_cs ? spi_ptr->pins.cs_pin : -1,
            .flags = lsb_first ? SPI_DEVICE_BIT_LSBFIRST : 0,
            .queue_size = 2,
        };
        if (spi_bus_add_device(spi_ptr->host, &dev_cfg, &spi_ptr->master.dev) != ESP_OK) {
            (void)spi_bus_free(spi_ptr->host);
            return VSF_ERR_FAIL;
        }
        if (!hw_cs && (spi_ptr->pins.cs_pin >= 0)) {
            (void)gpio_set_level((gpio_num_t)spi_ptr->pins.cs_pin, 1);
            gpio_config_t cs_cfg = {
                .pin_bit_mask = (1ULL << spi_ptr->pins.cs_pin),
                .mode = GPIO_MODE_OUTPUT,
                .pull_up_en = GPIO_PULLUP_ENABLE,
            };
            (void)gpio_config(&cs_cfg);
        }
    } else {
        spi_slave_interface_config_t slave_cfg = {
            .spics_io_num = spi_ptr->pins.cs_pin,
            .flags = lsb_first ? SPI_SLAVE_BIT_LSBFIRST : 0,
            .queue_size = 2,
            .mode = idf_mode,
            .post_setup_cb = __vsf_hw_spi_slave_post_setup_cb,
        };
        if (spi_ptr->pins.cs_pin < 0) {
            return VSF_ERR_INVALID_PARAMETER;
        }
        if (spi_slave_initialize(spi_ptr->host, &bus_cfg, &slave_cfg, SPI_DMA_CH_AUTO) != ESP_OK) {
            return VSF_ERR_FAIL;
        }
        if (!__vsf_hw_spi_ensure_slave_dma_bufs(spi_ptr, 256U)) {
            (void)spi_slave_free(spi_ptr->host);
            return VSF_ERR_NOT_ENOUGH_RESOURCES;
        }
    }

    spi_ptr->cfg = *cfg_ptr;
    if (is_master && (spi_ptr->master.dev != NULL)) {
        int actual_khz = 0;
        if ((spi_device_get_actual_freq(spi_ptr->master.dev, &actual_khz) == ESP_OK) && (actual_khz > 0)) {
            spi_ptr->cfg.clock_hz = (uint32_t)actual_khz * 1000U;
        }
    }
    spi_ptr->state.is_master = is_master;
    spi_ptr->state.is_initialized = true;
    spi_ptr->state.is_busy = false;
    spi_ptr->slave.armed = false;
    spi_ptr->xfer.cancelled = false;
    spi_ptr->xfer.sent_count = 0;
    spi_ptr->xfer.received_count = 0;

    spi_ptr->worker.req_sem = xSemaphoreCreateBinary();
    if (spi_ptr->worker.req_sem == NULL) {
        __vsf_hw_spi_teardown(spi_ptr);
        return VSF_ERR_NOT_ENOUGH_RESOURCES;
    }

    char task_name[16];
    snprintf(task_name, sizeof(task_name), "vsf_spi%d", (int)spi_ptr->host + 1);
    spi_ptr->worker.task_stop = false;
    if (xTaskCreatePinnedToCore(__vsf_hw_spi_task, task_name, VSF_HW_SPI_TASK_STACK_SIZE, spi_ptr,
                                tskIDLE_PRIORITY + VSF_ARCH_RTOS_CFG_BASE_PRIORITY, &spi_ptr->worker.task_handle,
                                VSF_ARCH_RTOS_CFG_CORE_ID) != pdPASS) {
        __vsf_hw_spi_teardown(spi_ptr);
        return VSF_ERR_NOT_ENOUGH_RESOURCES;
    }

    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_fini)(VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) * spi_ptr)
{
    VSF_HAL_ASSERT(NULL != spi_ptr);
    if (!spi_ptr->state.is_master && spi_ptr->slave.in_flight) {
        return;
    }
    spi_ptr->state.is_enabled = false;
    spi_ptr->state.is_busy = false;
    spi_ptr->irq_mask = 0;
    __vsf_hw_spi_teardown(spi_ptr);
}

vsf_err_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX,
                       _spi_get_configuration)(VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) * spi_ptr,
                                               vsf_spi_cfg_t *cfg_ptr)
{
    VSF_HAL_ASSERT(NULL != spi_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    *cfg_ptr = spi_ptr->cfg;
    return VSF_ERR_NONE;
}

fsm_rt_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_enable)(VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) * spi_ptr)
{
    VSF_HAL_ASSERT(NULL != spi_ptr);
    spi_ptr->state.is_enabled = true;
    return fsm_rt_cpl;
}

fsm_rt_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_disable)(VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) * spi_ptr)
{
    VSF_HAL_ASSERT(NULL != spi_ptr);
    if (spi_ptr->state.is_busy || spi_ptr->slave.in_flight) {
        return fsm_rt_err;
    }
    spi_ptr->state.is_enabled = false;
    return fsm_rt_cpl;
}

void VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_irq_enable)(VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) * spi_ptr,
                                                           vsf_spi_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(NULL != spi_ptr);
    spi_ptr->irq_mask |= irq_mask;
}

void VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_irq_disable)(VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) * spi_ptr,
                                                            vsf_spi_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(NULL != spi_ptr);
    spi_ptr->irq_mask &= ~irq_mask;
}

vsf_spi_irq_mask_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX,
                                _spi_irq_clear)(VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) * spi_ptr,
                                                vsf_spi_irq_mask_t irq_mask)
{
    VSF_HAL_ASSERT(NULL != spi_ptr);
    VSF_UNUSED_PARAM(irq_mask);
    return 0;
}

vsf_spi_status_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX,
                              _spi_status)(VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) * spi_ptr)
{
    VSF_HAL_ASSERT(NULL != spi_ptr);
    return (vsf_spi_status_t){
        .is_busy = (spi_ptr->state.is_busy || spi_ptr->slave.in_flight) ? 1U : 0U,
    };
}

vsf_err_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_cs_active)(VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) * spi_ptr,
                                                               uint_fast8_t index)
{
    VSF_HAL_ASSERT(NULL != spi_ptr);
    if ((index != 0) || !spi_ptr->state.is_master || (spi_ptr->pins.cs_pin < 0)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if ((spi_ptr->cfg.mode & VSF_SPI_CS_MODE_MASK) == VSF_SPI_CS_SOFTWARE_MODE) {
        (void)gpio_set_level((gpio_num_t)spi_ptr->pins.cs_pin, 0);
    }
    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_cs_inactive)(VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) * spi_ptr,
                                                                 uint_fast8_t index)
{
    VSF_HAL_ASSERT(NULL != spi_ptr);
    if ((index != 0) || !spi_ptr->state.is_master || (spi_ptr->pins.cs_pin < 0)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if ((spi_ptr->cfg.mode & VSF_SPI_CS_MODE_MASK) == VSF_SPI_CS_SOFTWARE_MODE) {
        (void)gpio_set_level((gpio_num_t)spi_ptr->pins.cs_pin, 1);
    }
    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_fifo_transfer)(VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) * spi_ptr,
                                                              void *out_buffer_ptr, uint_fast32_t *out_offset_ptr,
                                                              void *in_buffer_ptr, uint_fast32_t *in_offset_ptr,
                                                              uint_fast32_t count)
{
    VSF_HAL_ASSERT(NULL != spi_ptr);
    VSF_HAL_ASSERT((out_buffer_ptr != NULL) || (in_buffer_ptr != NULL));

    if (!spi_ptr->state.is_initialized || !spi_ptr->state.is_enabled || (count == 0)) {
        return;
    }

    uint8_t word_bytes = __vsf_hw_spi_word_bytes(spi_ptr->cfg.mode);
    uint_fast32_t out_off = (out_offset_ptr != NULL) ? *out_offset_ptr : 0;
    uint_fast32_t in_off = (in_offset_ptr != NULL) ? *in_offset_ptr : 0;
    uint_fast32_t done = vsf_min(out_buffer_ptr ? out_off : in_off, in_buffer_ptr ? in_off : out_off);
    if (done >= count) {
        return;
    }

    uint32_t rem = (uint32_t)(count - done);
    uint32_t byte_len = rem * word_bytes;
    const void *tx_ptr = (out_buffer_ptr != NULL) ? ((const uint8_t *)out_buffer_ptr + out_off * word_bytes) : NULL;
    void *rx_ptr = (in_buffer_ptr != NULL) ? ((uint8_t *)in_buffer_ptr + in_off * word_bytes) : NULL;

    if (spi_ptr->state.is_master) {
        spi_transaction_t trans = {
            .length = byte_len * 8U,
            .rxlength = (rx_ptr != NULL) ? (byte_len * 8U) : 0,
            .tx_buffer = tx_ptr,
            .rx_buffer = rx_ptr,
        };
        if (spi_device_polling_transmit(spi_ptr->master.dev, &trans) == ESP_OK) {
            if (out_offset_ptr != NULL) {
                *out_offset_ptr += rem;
            }
            if (in_offset_ptr != NULL) {
                *in_offset_ptr += rem;
            }
        }
    } else {
        if (spi_ptr->state.is_busy || spi_ptr->slave.in_flight ||
            !__vsf_hw_spi_validate_slave_buffers(tx_ptr, rx_ptr, byte_len)) {
            return;
        }
        uint32_t xfer_units = 0U;
        if (__vsf_hw_spi_slave_xfer(spi_ptr, tx_ptr, rx_ptr, rem, word_bytes,
                                    VSF_HW_SPI_SLAVE_FIFO_TIMEOUT_MS, &xfer_units) == ESP_OK) {
            if (out_offset_ptr != NULL) {
                *out_offset_ptr += xfer_units;
            }
            if (in_offset_ptr != NULL) {
                *in_offset_ptr += xfer_units;
            }
        }
    }
}

vsf_err_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX,
                       _spi_request_transfer)(VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) * spi_ptr,
                                              void *out_buffer_ptr, void *in_buffer_ptr, uint_fast32_t count)
{
    VSF_HAL_ASSERT(NULL != spi_ptr);
    if (!spi_ptr->state.is_initialized || !spi_ptr->state.is_enabled ||
        ((out_buffer_ptr == NULL) && (in_buffer_ptr == NULL)) || (count == 0)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (spi_ptr->state.is_busy || spi_ptr->slave.in_flight) {
        return VSF_ERR_BUSY;
    }

    uint8_t word_bytes = __vsf_hw_spi_word_bytes(spi_ptr->cfg.mode);
    uint32_t byte_len = (uint32_t)count * word_bytes;
    if (byte_len > VSF_HW_SPI_MAX_TRANSFER_SIZE) {
        return VSF_ERR_NOT_SUPPORT;
    }
    if (!spi_ptr->state.is_master && !__vsf_hw_spi_validate_slave_buffers(out_buffer_ptr, in_buffer_ptr, byte_len)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (spi_ptr->state.is_master && (in_buffer_ptr != NULL) && (byte_len > 4U)) {
        /* ESP32 Master DMA writes RX in 32-bit words; reject unaligned length/buffer rather
         * than allocating on the hot path or silently clobbering caller tail memory. */
        if (((byte_len & 3U) != 0U) || (((uintptr_t)in_buffer_ptr & 3U) != 0U) || !esp_ptr_dma_capable(in_buffer_ptr)) {
            return VSF_ERR_INVALID_PARAMETER;
        }
    }

    spi_ptr->xfer.out_buf = out_buffer_ptr;
    spi_ptr->xfer.in_buf = in_buffer_ptr;
    spi_ptr->xfer.req_count = (uint32_t)count;
    spi_ptr->xfer.sent_count = 0;
    spi_ptr->xfer.received_count = 0;
    spi_ptr->slave.armed = false;
    spi_ptr->xfer.cancelled = false;
    spi_ptr->state.is_busy = true;
    xSemaphoreGive(spi_ptr->worker.req_sem);

    return VSF_ERR_NONE;
}

vsf_err_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX,
                       _spi_cancel_transfer)(VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) * spi_ptr)
{
    VSF_HAL_ASSERT(NULL != spi_ptr);
    spi_ptr->xfer.cancelled = true;
    if (spi_ptr->state.is_master) {
        spi_ptr->state.is_busy = false;
        for (int i = 0; (i < 20) && spi_ptr->master.in_flight; i++) {
            vTaskDelay(pdMS_TO_TICKS(1));
        }
    } else {
        for (int i = 0; (i < 25) && spi_ptr->state.is_busy; i++) {
            vTaskDelay(pdMS_TO_TICKS(1));
        }
    }
    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX,
                  _spi_get_transferred_count)(VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) * spi_ptr,
                                              uint_fast32_t *sent_count, uint_fast32_t *received_count)
{
    VSF_HAL_ASSERT(NULL != spi_ptr);
    if (sent_count != NULL) {
        *sent_count = spi_ptr->xfer.sent_count;
    }
    if (received_count != NULL) {
        *received_count = spi_ptr->xfer.received_count;
    }
}

vsf_spi_capability_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX,
                                  _spi_capability)(VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) * spi_ptr)
{
    VSF_HAL_ASSERT(NULL != spi_ptr);
    return (vsf_spi_capability_t){
        .irq_mask = VSF_SPI_IRQ_MASK_CPL | VSF_SPI_IRQ_MASK_TX_CPL | VSF_SPI_IRQ_MASK_RX_CPL | VSF_SPI_IRQ_MASK_ERR,
        .support_hardware_cs = 1,
        .support_software_cs = 1,
        .cs_count = 1,
        .max_clock_hz = VSF_HW_SPI_MAX_CLOCK_HZ,
        .min_clock_hz = 100000UL,
    };
}

vsf_err_t VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_ctrl)(VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) * spi_ptr,
                                                          vsf_spi_ctrl_t ctrl, void *param)
{
    VSF_HAL_ASSERT(NULL != spi_ptr);
    switch (ctrl) {
    case VSF_HW_SPI_CTRL_SET_PINS:
        if ((param == NULL) || spi_ptr->state.is_initialized || spi_ptr->slave.in_flight) {
            return VSF_ERR_INVALID_PARAMETER;
        }
        spi_ptr->pins = *(const vsf_hw_spi_pins_t *)param;
        return VSF_ERR_NONE;
    case VSF_HW_SPI_CTRL_GET_SLAVE_ARMED:
        if (param == NULL) {
            return VSF_ERR_INVALID_PARAMETER;
        }
        *(bool *)param = spi_ptr->slave.armed;
        return VSF_ERR_NONE;
    default:
        return VSF_ERR_NOT_SUPPORT;
    }
}

/*============================ INCLUDES ======================================*/

#define VSF_SPI_CFG_REIMPLEMENT_API_CAPABILITY        ENABLED
#define VSF_SPI_CFG_REIMPLEMENT_API_CTRL              ENABLED
#define VSF_SPI_CFG_REIMPLEMENT_API_GET_CONFIGURATION ENABLED
#define VSF_SPI_CFG_REIMPLEMENT_API_IRQ_CLEAR         ENABLED

#define VSF_SPI_CFG_IMP_LV0(__IDX, __HAL_OP)     \
    VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi_t) \
    VSF_MCONNECT(VSF_SPI_CFG_IMP_PREFIX, _spi, __IDX) = {                       \
        .host = (spi_host_device_t)((__IDX) - 1),                               \
        .pins =                                                                 \
            {                                                                   \
                .sck_pin = VSF_MCONNECT(VSF_SPI_CFG_IMP_UPCASE_PREFIX, _SPI,    \
                                        __IDX, _SCK_PIN),                       \
                .miso_pin = VSF_MCONNECT(VSF_SPI_CFG_IMP_UPCASE_PREFIX, _SPI,   \
                                         __IDX, _MISO_PIN),                     \
                .mosi_pin = VSF_MCONNECT(VSF_SPI_CFG_IMP_UPCASE_PREFIX, _SPI,   \
                                         __IDX, _MOSI_PIN),                     \
                .cs_pin = VSF_MCONNECT(VSF_SPI_CFG_IMP_UPCASE_PREFIX, _SPI,     \
                                       __IDX, _CS_PIN),                         \
            },                                                                  \
        __HAL_OP};

#include "hal/driver/common/spi/spi_template.inc"

#endif  // VSF_HAL_USE_SPI
