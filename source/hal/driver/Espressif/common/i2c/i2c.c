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

#if VSF_HAL_USE_I2C == ENABLED

#include "hal/vsf_hal.h"

#include "driver/i2c_master.h"
#include "driver/i2c_slave.h"
#include "esp_idf_version.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

/*============================ MACROS ========================================*/

#ifndef VSF_HW_I2C_CFG_MULTI_CLASS
#   define VSF_HW_I2C_CFG_MULTI_CLASS           VSF_I2C_CFG_MULTI_CLASS
#endif

#ifndef VSF_HW_I2C_TIMEOUT_MS
#   define VSF_HW_I2C_TIMEOUT_MS                200
#endif
#ifndef VSF_HW_I2C_TASK_STACK_SIZE
#   define VSF_HW_I2C_TASK_STACK_SIZE           3072
#endif

#define VSF_I2C_CFG_IMP_PREFIX                  vsf_hw
#define VSF_I2C_CFG_IMP_UPCASE_PREFIX           VSF_HW

#if !CONFIG_I2C_ENABLE_SLAVE_DRIVER_VERSION_2 && (ESP_IDF_VERSION < ESP_IDF_VERSION_VAL(6, 0, 0))
#   define __VSF_HW_I2C_SLAVE_V1                1
#else
#   define __VSF_HW_I2C_SLAVE_V1                0
#endif

/*============================ TYPES =========================================*/

typedef struct VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) {
#if VSF_HW_I2C_CFG_MULTI_CLASS == ENABLED
    vsf_i2c_t               vsf_i2c;
#endif
    i2c_port_num_t          port;
    vsf_hw_i2c_pins_t       pins;
    vsf_i2c_cfg_t           cfg;
    vsf_i2c_irq_mask_t      irq_mask;
    struct {
        bool                    is_master;
        bool                    is_initialized;
        bool                    is_enabled;
        volatile bool           is_busy;
    } state;
    struct {
        i2c_master_bus_handle_t bus;
        i2c_master_dev_handle_t raw_dev;
        i2c_master_dev_handle_t cached_dev;
        uint16_t                cached_addr;
        bool                    cached_10bit;
        uint16_t                transferred;
        struct {
            uint16_t                addr;
            vsf_i2c_cmd_t           cmd;
            uint16_t                count;
            uint8_t                 *buf;
        } req;
    } master;
    struct {
        i2c_slave_dev_handle_t  dev;
        uint8_t                 *rx_buf;
        uint16_t                req_count;
        uint16_t                tx_count;
        uint16_t                transferred;
        volatile bool           rx_pending;
        volatile bool           tx_pending;
    } slave;
    struct {
        SemaphoreHandle_t       req_sem;
        TaskHandle_t            task_handle;
        volatile bool           in_flight;
        volatile bool           cancel_requested;
        volatile bool           task_stop;
    } worker;
} VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t);

/*============================ IMPLEMENTATION ================================*/

static void __vsf_hw_i2c_notify(vsf_hw_i2c_t *i2c_ptr, vsf_i2c_irq_mask_t events)
{
    vsf_i2c_irq_mask_t active = events & i2c_ptr->irq_mask;
    if ((active != 0) && (i2c_ptr->cfg.isr.handler_fn != NULL)) {
        i2c_ptr->cfg.isr.handler_fn(i2c_ptr->cfg.isr.target_ptr, (vsf_i2c_t *)i2c_ptr, active);
    }
}

static esp_err_t __vsf_hw_i2c_get_dev(
    vsf_hw_i2c_t *i2c_ptr,
    uint16_t address,
    bool is_10bit,
    i2c_master_dev_handle_t *out_dev
) {
    if ((i2c_ptr->master.cached_dev != NULL) && (i2c_ptr->master.cached_addr == address) &&
        (i2c_ptr->master.cached_10bit == is_10bit)) {
        *out_dev = i2c_ptr->master.cached_dev;
        return ESP_OK;
    }

    if (i2c_ptr->master.cached_dev != NULL) {
        (void)i2c_master_bus_rm_device(i2c_ptr->master.cached_dev);
        i2c_ptr->master.cached_dev = NULL;
    }

    i2c_device_config_t dev_cfg = {
        .dev_addr_length    = is_10bit ? I2C_ADDR_BIT_LEN_10 : I2C_ADDR_BIT_LEN_7,
        .device_address     = address,
        .scl_speed_hz       = i2c_ptr->cfg.clock_hz,
    };
    esp_err_t err = i2c_master_bus_add_device(i2c_ptr->master.bus, &dev_cfg, &i2c_ptr->master.cached_dev);
    if (err == ESP_OK) {
        i2c_ptr->master.cached_addr = address;
        i2c_ptr->master.cached_10bit = is_10bit;
        *out_dev = i2c_ptr->master.cached_dev;
    }
    return err;
}

static esp_err_t __vsf_hw_i2c_master_xfer_sync(
    vsf_hw_i2c_t *i2c_ptr,
    uint16_t address,
    vsf_i2c_cmd_t cmd,
    uint16_t count,
    uint8_t *buffer_ptr
) {
    bool is_read = ((cmd & VSF_I2C_CMD_RW_MASK) == VSF_I2C_CMD_READ);
    bool has_start = ((cmd & (VSF_I2C_CMD_START | VSF_I2C_CMD_RESTART)) != 0);
    bool has_stop = ((cmd & VSF_I2C_CMD_STOP) != 0);
    bool is_10bit = ((cmd & VSF_I2C_CMD_BITS_MASK) == VSF_I2C_CMD_10_BITS);

    if (has_start && has_stop && (count == 0)) {
        return i2c_master_probe(i2c_ptr->master.bus, address, VSF_HW_I2C_TIMEOUT_MS);
    }

    if (has_start && has_stop) {
        i2c_master_dev_handle_t dev = NULL;
        esp_err_t err = __vsf_hw_i2c_get_dev(i2c_ptr, address, is_10bit, &dev);
        if (err != ESP_OK) {
            return err;
        }
        if (is_read) {
            return i2c_master_receive(dev, buffer_ptr, count, VSF_HW_I2C_TIMEOUT_MS);
        }
        return i2c_master_transmit(dev, buffer_ptr, count, VSF_HW_I2C_TIMEOUT_MS);
    }

    // Partial START / NO_STOP / NO_START / RESTART sequence via raw operations
    if (is_10bit || (i2c_ptr->master.raw_dev == NULL)) {
        return ESP_ERR_NOT_SUPPORTED;
    }

    i2c_operation_job_t jobs[4];
    size_t job_cnt = 0;
    uint8_t addr_byte = (uint8_t)((address << 1) | (is_read ? 1U : 0U));

    if (has_start) {
        jobs[job_cnt++] = (i2c_operation_job_t){ .command = I2C_MASTER_CMD_START };
        jobs[job_cnt++] = (i2c_operation_job_t){
            .command = I2C_MASTER_CMD_WRITE,
            .write = { .ack_check = true, .data = &addr_byte, .total_bytes = 1 },
        };
    }
    if (count > 0) {
        if (is_read) {
            jobs[job_cnt++] = (i2c_operation_job_t){
                .command = I2C_MASTER_CMD_READ,
                .read = {
                    .ack_value      = has_stop ? I2C_NACK_VAL : I2C_ACK_VAL,
                    .data           = buffer_ptr,
                    .total_bytes    = count,
                },
            };
        } else {
            jobs[job_cnt++] = (i2c_operation_job_t){
                .command = I2C_MASTER_CMD_WRITE,
                .write = { .ack_check = true, .data = buffer_ptr, .total_bytes = count },
            };
        }
    }
    if (has_stop) {
        jobs[job_cnt++] = (i2c_operation_job_t){ .command = I2C_MASTER_CMD_STOP };
    }
    if (job_cnt == 0) {
        return ESP_OK;
    }

    return i2c_master_execute_defined_operations(i2c_ptr->master.raw_dev, jobs, job_cnt, VSF_HW_I2C_TIMEOUT_MS);
}

static vsf_i2c_irq_mask_t __vsf_hw_i2c_classify_error(vsf_hw_i2c_t *i2c_ptr, esp_err_t err, uint16_t address,
                                                      bool is_probe, bool is_read)
{
    if (err == ESP_ERR_NOT_FOUND) {
        return VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK;
    }
    if (err == ESP_ERR_TIMEOUT) {
        (void)i2c_master_bus_reset(i2c_ptr->master.bus);
        return VSF_I2C_IRQ_MASK_MASTER_ARBITRATION_LOST;
    }
    if (err == ESP_ERR_INVALID_STATE) {
        if (is_probe) {
            return VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK;
        }
        esp_err_t probe_err = i2c_master_probe(i2c_ptr->master.bus, address, 20);
        if (probe_err == ESP_ERR_NOT_FOUND) {
            return VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK;
        }
        if ((probe_err == ESP_OK) && !is_read) {
            return VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT;
        }
        (void)i2c_master_bus_reset(i2c_ptr->master.bus);
        return VSF_I2C_IRQ_MASK_MASTER_ARBITRATION_LOST;
    }
    return VSF_I2C_IRQ_MASK_MASTER_ARBITRATION_LOST;
}

static void __vsf_hw_i2c_task(void *arg)
{
    vsf_hw_i2c_t *i2c_ptr = (vsf_hw_i2c_t *)arg;

    while (!i2c_ptr->worker.task_stop) {
        if (xSemaphoreTake(i2c_ptr->worker.req_sem, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        if (i2c_ptr->worker.task_stop) {
            break;
        }
        if (!i2c_ptr->state.is_busy || i2c_ptr->worker.cancel_requested) {
            i2c_ptr->state.is_busy = false;
            continue;
        }

        i2c_ptr->worker.in_flight = true;
        uint16_t req_addr = i2c_ptr->master.req.addr;
        vsf_i2c_cmd_t req_cmd = i2c_ptr->master.req.cmd;
        uint16_t req_count = i2c_ptr->master.req.count;
        uint8_t *req_buf = i2c_ptr->master.req.buf;

        esp_err_t err = __vsf_hw_i2c_master_xfer_sync(i2c_ptr, req_addr, req_cmd, req_count, req_buf);

        bool cancelled = i2c_ptr->worker.cancel_requested || i2c_ptr->worker.task_stop;
        if (!cancelled) {
            if (err == ESP_OK) {
                i2c_ptr->master.transferred = req_count;
                i2c_ptr->state.is_busy = false;
                i2c_ptr->worker.in_flight = false;
                __vsf_hw_i2c_notify(i2c_ptr, VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE);
            } else {
                bool is_probe = (req_count == 0u);
                bool is_read = ((req_cmd & VSF_I2C_CMD_RW_MASK) == VSF_I2C_CMD_READ);
                vsf_i2c_irq_mask_t err_mask = __vsf_hw_i2c_classify_error(i2c_ptr, err, req_addr, is_probe, is_read);
                i2c_ptr->master.transferred = 0;
                i2c_ptr->state.is_busy = false;
                i2c_ptr->worker.in_flight = false;
                __vsf_hw_i2c_notify(i2c_ptr, err_mask);
            }
        } else {
            i2c_ptr->master.transferred = 0;
            i2c_ptr->state.is_busy = false;
            i2c_ptr->worker.in_flight = false;
        }
    }

    i2c_ptr->worker.task_handle = NULL;
    vTaskDelete(NULL);
}

static bool IRAM_ATTR __vsf_hw_i2c_slave_rx_cb(
    i2c_slave_dev_handle_t i2c_slave,
    const i2c_slave_rx_done_event_data_t *evt_data,
    void *arg
) {
    VSF_UNUSED_PARAM(i2c_slave);
    vsf_hw_i2c_t *i2c_ptr = (vsf_hw_i2c_t *)arg;

    uintptr_t irq_state = vsf_hal_irq_enter();
#if __VSF_HW_I2C_SLAVE_V1
    VSF_UNUSED_PARAM(evt_data);
    i2c_ptr->slave.rx_pending = false;
    i2c_ptr->state.is_busy = false;
    i2c_ptr->slave.transferred = i2c_ptr->slave.req_count;
    __vsf_hw_i2c_notify(i2c_ptr, VSF_I2C_IRQ_MASK_SLAVE_TRANSFER_COMPLETE | VSF_I2C_IRQ_MASK_SLAVE_RX);
#else
    if (i2c_ptr->slave.rx_pending) {
        uint16_t copy_len = 0;
        if ((i2c_ptr->slave.rx_buf != NULL) && (evt_data != NULL) && (evt_data->buffer != NULL)) {
            uint32_t avail = evt_data->length;
            copy_len = (avail < i2c_ptr->slave.req_count) ? (uint16_t)avail : i2c_ptr->slave.req_count;
            for (uint16_t i = 0; i < copy_len; i++) {
                i2c_ptr->slave.rx_buf[i] = evt_data->buffer[i];
            }
        }
        i2c_ptr->slave.rx_buf = NULL;
        i2c_ptr->slave.rx_pending = false;
        if (!i2c_ptr->slave.tx_pending) {
            i2c_ptr->state.is_busy = false;
        }
        i2c_ptr->slave.transferred = copy_len;
        __vsf_hw_i2c_notify(i2c_ptr, VSF_I2C_IRQ_MASK_SLAVE_TRANSFER_COMPLETE | VSF_I2C_IRQ_MASK_SLAVE_RX);
    }
#endif
    vsf_hal_irq_leave(irq_state);
    return false;
}

#if !__VSF_HW_I2C_SLAVE_V1
static bool IRAM_ATTR __vsf_hw_i2c_slave_tx_cb(
    i2c_slave_dev_handle_t i2c_slave,
    const i2c_slave_request_event_data_t *evt_data,
    void *arg
) {
    VSF_UNUSED_PARAM(i2c_slave);
    VSF_UNUSED_PARAM(evt_data);
    vsf_hw_i2c_t *i2c_ptr = (vsf_hw_i2c_t *)arg;

    uintptr_t irq_state = vsf_hal_irq_enter();
    if (i2c_ptr->slave.tx_pending) {
        i2c_ptr->slave.tx_pending = false;
        i2c_ptr->slave.transferred = i2c_ptr->slave.tx_count;
        if (!i2c_ptr->slave.rx_pending) {
            i2c_ptr->state.is_busy = false;
            __vsf_hw_i2c_notify(i2c_ptr, VSF_I2C_IRQ_MASK_SLAVE_TRANSFER_COMPLETE | VSF_I2C_IRQ_MASK_SLAVE_TX);
        } else {
            __vsf_hw_i2c_notify(i2c_ptr, VSF_I2C_IRQ_MASK_SLAVE_TX);
        }
    }
    vsf_hal_irq_leave(irq_state);
    return false;
}
#endif

static void __vsf_hw_i2c_teardown(vsf_hw_i2c_t *i2c_ptr)
{
    if (i2c_ptr->worker.task_handle != NULL) {
        i2c_ptr->worker.task_stop = true;
        i2c_ptr->worker.cancel_requested = true;
        if (i2c_ptr->worker.req_sem != NULL) {
            xSemaphoreGive(i2c_ptr->worker.req_sem);
        }
        for (int i = 0; (i < (VSF_HW_I2C_TIMEOUT_MS + 50)) && (i2c_ptr->worker.task_handle != NULL); i++) {
            vTaskDelay(pdMS_TO_TICKS(1));
        }
    }
    if ((i2c_ptr->worker.task_handle != NULL) || i2c_ptr->worker.in_flight || i2c_ptr->slave.rx_pending) {
        /* Never free in-flight buffers, semaphores, or bus handles while worker/ISR is still active. */
        return;
    }
    if (i2c_ptr->worker.req_sem != NULL) {
        vSemaphoreDelete(i2c_ptr->worker.req_sem);
        i2c_ptr->worker.req_sem = NULL;
    }

    if (i2c_ptr->state.is_initialized) {
        if (i2c_ptr->state.is_master) {
            if (i2c_ptr->master.cached_dev != NULL) {
                (void)i2c_master_bus_rm_device(i2c_ptr->master.cached_dev);
                i2c_ptr->master.cached_dev = NULL;
            }
            if (i2c_ptr->master.raw_dev != NULL) {
                (void)i2c_master_bus_rm_device(i2c_ptr->master.raw_dev);
                i2c_ptr->master.raw_dev = NULL;
            }
            if (i2c_ptr->master.bus != NULL) {
                (void)i2c_del_master_bus(i2c_ptr->master.bus);
                i2c_ptr->master.bus = NULL;
            }
        } else if (i2c_ptr->slave.dev != NULL) {
            (void)i2c_del_slave_device(i2c_ptr->slave.dev);
            i2c_ptr->slave.dev = NULL;
        }
        i2c_ptr->state.is_initialized = false;
    }
}

vsf_err_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_init)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr,
    vsf_i2c_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);

    if (i2c_ptr->state.is_initialized) {
        __vsf_hw_i2c_teardown(i2c_ptr);
    }

    bool is_master = ((cfg_ptr->mode & VSF_I2C_MODE_MASK) == VSF_I2C_MODE_MASTER);
    if ((cfg_ptr->clock_hz == 0) || (cfg_ptr->clock_hz > 1000000UL)) {
        return VSF_ERR_NOT_SUPPORT;
    }

    if (is_master) {
        i2c_master_bus_config_t bus_cfg = {
            .i2c_port                   = i2c_ptr->port,
            .sda_io_num                 = i2c_ptr->pins.sda_pin,
            .scl_io_num                 = i2c_ptr->pins.scl_pin,
            .clk_source                 = I2C_CLK_SRC_DEFAULT,
            .glitch_ignore_cnt          = 7,
            .flags.enable_internal_pullup = true,
        };
        if (i2c_new_master_bus(&bus_cfg, &i2c_ptr->master.bus) != ESP_OK) {
            return VSF_ERR_FAIL;
        }
        i2c_device_config_t raw_cfg = {
            .dev_addr_length    = I2C_ADDR_BIT_LEN_7,
            .device_address     = I2C_DEVICE_ADDRESS_NOT_USED,
            .scl_speed_hz       = cfg_ptr->clock_hz,
        };
        if (i2c_master_bus_add_device(i2c_ptr->master.bus, &raw_cfg, &i2c_ptr->master.raw_dev) != ESP_OK) {
            (void)i2c_del_master_bus(i2c_ptr->master.bus);
            i2c_ptr->master.bus = NULL;
            return VSF_ERR_FAIL;
        }

        i2c_ptr->worker.req_sem = xSemaphoreCreateBinary();
        if (i2c_ptr->worker.req_sem == NULL) {
            __vsf_hw_i2c_teardown(i2c_ptr);
            return VSF_ERR_NOT_ENOUGH_RESOURCES;
        }
        char task_name[16];
        snprintf(task_name, sizeof(task_name), "vsf_i2c%d", (int)i2c_ptr->port);
        i2c_ptr->worker.task_stop = false;
        if (xTaskCreatePinnedToCore(
                __vsf_hw_i2c_task, task_name, VSF_HW_I2C_TASK_STACK_SIZE, i2c_ptr,
                tskIDLE_PRIORITY + VSF_ARCH_RTOS_CFG_BASE_PRIORITY + 1,
                &i2c_ptr->worker.task_handle, VSF_ARCH_RTOS_CFG_CORE_ID) != pdPASS) {
            __vsf_hw_i2c_teardown(i2c_ptr);
            return VSF_ERR_NOT_ENOUGH_RESOURCES;
        }
    } else {
        i2c_slave_config_t slave_cfg = {
            .i2c_port       = i2c_ptr->port,
            .sda_io_num     = i2c_ptr->pins.sda_pin,
            .scl_io_num     = i2c_ptr->pins.scl_pin,
            .clk_source     = I2C_CLK_SRC_DEFAULT,
            .send_buf_depth = 256,
#if !__VSF_HW_I2C_SLAVE_V1
            .receive_buf_depth = 256,
#endif
            .slave_addr     = cfg_ptr->slave_addr,
            .addr_bit_len   = ((cfg_ptr->mode & VSF_I2C_ADDR_MASK) == VSF_I2C_ADDR_10_BITS)
                                ? I2C_ADDR_BIT_LEN_10 : I2C_ADDR_BIT_LEN_7,
        };
        if (i2c_new_slave_device(&slave_cfg, &i2c_ptr->slave.dev) != ESP_OK) {
            return VSF_ERR_FAIL;
        }
        i2c_slave_event_callbacks_t cbs = {
#if __VSF_HW_I2C_SLAVE_V1
            .on_recv_done = __vsf_hw_i2c_slave_rx_cb,
#else
            .on_request = __vsf_hw_i2c_slave_tx_cb,
            .on_receive = __vsf_hw_i2c_slave_rx_cb,
#endif
        };
        (void)i2c_slave_register_event_callbacks(i2c_ptr->slave.dev, &cbs, i2c_ptr);
    }

    i2c_ptr->cfg = *cfg_ptr;
    i2c_ptr->state.is_master = is_master;
    i2c_ptr->state.is_initialized = true;
    i2c_ptr->state.is_busy = false;
    i2c_ptr->worker.in_flight = false;
    i2c_ptr->worker.cancel_requested = false;
    i2c_ptr->slave.rx_pending = false;
    i2c_ptr->slave.tx_pending = false;
    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_fini)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    i2c_ptr->state.is_enabled = false;
    __vsf_hw_i2c_teardown(i2c_ptr);
}

vsf_err_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_get_configuration)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr,
    vsf_i2c_cfg_t *cfg_ptr
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    VSF_HAL_ASSERT(NULL != cfg_ptr);
    *cfg_ptr = i2c_ptr->cfg;
    return VSF_ERR_NONE;
}

fsm_rt_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_enable)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    i2c_ptr->state.is_enabled = true;
    return fsm_rt_cpl;
}

fsm_rt_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_disable)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    i2c_ptr->state.is_enabled = false;
    if (i2c_ptr->state.is_master) {
        i2c_ptr->worker.cancel_requested = true;
        if (i2c_ptr->worker.in_flight) {
            return fsm_rt_on_going;
        }
        i2c_ptr->state.is_busy = false;
        return fsm_rt_cpl;
    }
    if (i2c_ptr->state.is_busy || i2c_ptr->slave.rx_pending) {
        return fsm_rt_on_going;
    }
    return fsm_rt_cpl;
}

void VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_irq_enable)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr,
    vsf_i2c_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    i2c_ptr->irq_mask |= irq_mask;
}

void VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_irq_disable)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr,
    vsf_i2c_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    i2c_ptr->irq_mask &= ~irq_mask;
}

vsf_i2c_irq_mask_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_irq_clear)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr,
    vsf_i2c_irq_mask_t irq_mask
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    VSF_UNUSED_PARAM(irq_mask);
    return 0;
}

vsf_i2c_status_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_status)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    return (vsf_i2c_status_t) {
        .is_busy = i2c_ptr->state.is_busy ? 1U : 0U,
    };
}

fsm_rt_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_master_fifo_transfer)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr,
    uint16_t address,
    vsf_i2c_cmd_t cmd,
    uint_fast16_t count,
    uint8_t *buffer_ptr,
    vsf_i2c_cmd_t *cur_cmd_ptr,
    uint_fast16_t *offset_ptr
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    if (!i2c_ptr->state.is_initialized || !i2c_ptr->state.is_enabled || !i2c_ptr->state.is_master) {
        return fsm_rt_err;
    }

    esp_err_t err = __vsf_hw_i2c_master_xfer_sync(i2c_ptr, address, cmd, (uint16_t)count, buffer_ptr);
    if (cur_cmd_ptr != NULL) {
        *cur_cmd_ptr = cmd;
    }
    if (offset_ptr != NULL) {
        *offset_ptr = (err == ESP_OK) ? count : 0;
    }
    i2c_ptr->master.transferred = (err == ESP_OK) ? (uint16_t)count : 0;
    return (err == ESP_OK) ? fsm_rt_cpl : fsm_rt_err;
}

vsf_err_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_master_request)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr,
    uint16_t address,
    vsf_i2c_cmd_t cmd,
    uint_fast16_t count,
    uint8_t *buffer_ptr
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    if (!i2c_ptr->state.is_initialized || !i2c_ptr->state.is_enabled || !i2c_ptr->state.is_master) {
        return VSF_ERR_NOT_READY;
    }
    if ((count > 0) && (buffer_ptr == NULL)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (!(cmd & VSF_I2C_CMD_STOP)) {
        return VSF_ERR_NOT_SUPPORT;
    }
    if (i2c_ptr->state.is_busy || i2c_ptr->worker.in_flight) {
        return VSF_ERR_BUSY;
    }

    i2c_ptr->master.req.addr = address;
    i2c_ptr->master.req.cmd = cmd;
    i2c_ptr->master.req.count = (uint16_t)count;
    i2c_ptr->master.req.buf = buffer_ptr;
    i2c_ptr->worker.cancel_requested = false;
    i2c_ptr->master.transferred = 0;
    i2c_ptr->state.is_busy = true;
    xSemaphoreGive(i2c_ptr->worker.req_sem);

    return VSF_ERR_NONE;
}

uint_fast16_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_master_get_transferred_count)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    return i2c_ptr->master.transferred;
}

uint_fast16_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_slave_fifo_transfer)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr,
    bool transmit_or_receive,
    uint_fast16_t count,
    uint8_t *buffer_ptr
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    if (!i2c_ptr->state.is_initialized || !i2c_ptr->state.is_enabled || i2c_ptr->state.is_master ||
        (buffer_ptr == NULL) || (count == 0)) {
        return 0;
    }
#if __VSF_HW_I2C_SLAVE_V1
    if (transmit_or_receive) {
        if (i2c_slave_transmit(i2c_ptr->slave.dev, buffer_ptr, (int)count, VSF_HW_I2C_TIMEOUT_MS) == ESP_OK) {
            i2c_ptr->slave.transferred = (uint16_t)count;
            return count;
        }
    } else {
        if (i2c_slave_receive(i2c_ptr->slave.dev, buffer_ptr, count) == ESP_OK) {
            i2c_ptr->slave.transferred = (uint16_t)count;
            return count;
        }
    }
#else
    if (transmit_or_receive) {
        uint32_t written = 0;
        if (i2c_slave_write(i2c_ptr->slave.dev, buffer_ptr, (uint32_t)count, &written, VSF_HW_I2C_TIMEOUT_MS) == ESP_OK) {
            i2c_ptr->slave.transferred = (uint16_t)written;
            return (uint_fast16_t)written;
        }
    }
#endif
    return 0;
}

vsf_err_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_slave_request)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr,
    bool transmit_or_receive,
    uint_fast16_t count,
    uint8_t *buffer_ptr
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    if (!i2c_ptr->state.is_initialized || !i2c_ptr->state.is_enabled || i2c_ptr->state.is_master ||
        (buffer_ptr == NULL) || (count == 0)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (transmit_or_receive) {
#if __VSF_HW_I2C_SLAVE_V1
        esp_err_t err = i2c_slave_transmit(i2c_ptr->slave.dev, buffer_ptr, (int)count, VSF_HW_I2C_TIMEOUT_MS);
        uint16_t tx_done = (uint16_t)count;
        if (err == ESP_OK) {
            i2c_ptr->slave.transferred = tx_done;
            if (!i2c_ptr->slave.rx_pending) {
                i2c_ptr->state.is_busy = false;
                __vsf_hw_i2c_notify(i2c_ptr, VSF_I2C_IRQ_MASK_SLAVE_TRANSFER_COMPLETE | VSF_I2C_IRQ_MASK_SLAVE_TX);
            } else {
                __vsf_hw_i2c_notify(i2c_ptr, VSF_I2C_IRQ_MASK_SLAVE_TX);
            }
            return VSF_ERR_NONE;
        }
#else
        /* Under ESP-IDF slave v2, i2c_slave_write() only queues bytes into the
         * TX FIFO/ringbuffer and returns immediately before the master clocks
         * SCL. Arm tx_pending and defer SLAVE_TRANSFER_COMPLETE to on_request. */
        uint32_t written = 0;
        i2c_ptr->slave.tx_count = (uint16_t)count;
        i2c_ptr->slave.tx_pending = true;
        i2c_ptr->state.is_busy = true;
        esp_err_t err = i2c_slave_write(i2c_ptr->slave.dev, buffer_ptr, (uint32_t)count, &written, VSF_HW_I2C_TIMEOUT_MS);
        if (err == ESP_OK) {
            i2c_ptr->slave.tx_count = (uint16_t)written;
            return VSF_ERR_NONE;
        }
        i2c_ptr->slave.tx_pending = false;
#endif
        if (!i2c_ptr->slave.rx_pending) {
            i2c_ptr->state.is_busy = false;
        }
        return VSF_ERR_FAIL;
    } else {
        i2c_ptr->slave.req_count = (uint16_t)count;
        i2c_ptr->slave.transferred = 0;
        i2c_ptr->slave.rx_pending = true;
        i2c_ptr->state.is_busy = true;
#if __VSF_HW_I2C_SLAVE_V1
        esp_err_t err = i2c_slave_receive(i2c_ptr->slave.dev, buffer_ptr, count);
        if (err != ESP_OK) {
            i2c_ptr->slave.rx_pending = false;
            i2c_ptr->state.is_busy = false;
            return VSF_ERR_FAIL;
        }
#else
        i2c_ptr->slave.rx_buf = buffer_ptr;
#endif
        return VSF_ERR_NONE;
    }
}

uint_fast16_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_slave_get_transferred_count)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    return i2c_ptr->slave.transferred;
}

vsf_i2c_capability_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_capability)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    return (vsf_i2c_capability_t){
        .irq_mask = VSF_I2C_IRQ_MASK_MASTER_TRANSFER_COMPLETE | VSF_I2C_IRQ_MASK_MASTER_ARBITRATION_LOST |
                    VSF_I2C_IRQ_MASK_MASTER_ADDRESS_NACK | VSF_I2C_IRQ_MASK_MASTER_TX_NACK_DETECT |
                    VSF_I2C_IRQ_MASK_SLAVE_TRANSFER_COMPLETE | VSF_I2C_IRQ_MASK_SLAVE_TX | VSF_I2C_IRQ_MASK_SLAVE_RX,
        .support_no_start = 1,
        .support_no_stop = 0,
        .support_restart = 0,
        .max_transfer_size = 0xFFFF,
        .min_transfer_size = 0,
    };
}

vsf_err_t VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_ctrl)(
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t) *i2c_ptr,
    vsf_i2c_ctrl_t ctrl,
    void *param
) {
    VSF_HAL_ASSERT(NULL != i2c_ptr);
    switch (ctrl) {
    case VSF_HW_I2C_CTRL_SET_PINS:
        if ((param == NULL) || i2c_ptr->state.is_initialized) {
            return VSF_ERR_INVALID_PARAMETER;
        }
        i2c_ptr->pins = *(const vsf_hw_i2c_pins_t *)param;
        return VSF_ERR_NONE;
    default:
        return VSF_ERR_NOT_SUPPORT;
    }
}

/*============================ INCLUDES ======================================*/

#define VSF_I2C_CFG_REIMPLEMENT_API_CAPABILITY          ENABLED
#define VSF_I2C_CFG_REIMPLEMENT_API_CTRL                ENABLED
#define VSF_I2C_CFG_REIMPLEMENT_API_GET_CONFIGURATION   ENABLED
#define VSF_I2C_CFG_REIMPLEMENT_API_IRQ_CLEAR           ENABLED

#define VSF_I2C_CFG_IMP_LV0(__IDX, __HAL_OP)                                    \
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c_t)                                \
    VSF_MCONNECT(VSF_I2C_CFG_IMP_PREFIX, _i2c, __IDX) = {                       \
        .port = (i2c_port_num_t)__IDX,                                          \
        .pins =                                                                 \
            {                                                                   \
                .sda_pin = VSF_MCONNECT(VSF_I2C_CFG_IMP_UPCASE_PREFIX, _I2C,    \
                                        __IDX, _SDA_PIN),                       \
                .scl_pin = VSF_MCONNECT(VSF_I2C_CFG_IMP_UPCASE_PREFIX, _I2C,    \
                                        __IDX, _SCL_PIN),                       \
            },                                                                  \
        __HAL_OP};

#include "hal/driver/common/i2c/i2c_template.inc"

#endif      // VSF_HAL_USE_I2C
