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

#ifndef __VSF_SIM_BUS_IPC_H__
#define __VSF_SIM_BUS_IPC_H__

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"

#if defined(VSF_HAL_USE_SIMBUS) && VSF_HAL_USE_SIMBUS == ENABLED

#include "./vsf_sim_bus_hal_cfg.h"
#include "utilities/vsf_utilities.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#define VSF_SIM_BUS_SHM_MAGIC   0x56534248u
#define VSF_SIM_BUS_SHM_VERSION 1u
#define VSF_SIM_BUS_SIDE_A      0u
#define VSF_SIM_BUS_SIDE_B      1u
#define VSF_SIM_BUS_NAME_MAX    128u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct vsf_sim_bus_peer_state_t {
    uint32_t pid;
    uint32_t epoch;
    uint32_t connected;
} vsf_sim_bus_peer_state_t;

typedef struct vsf_sim_bus_usart_dir_t {
    uint8_t buf[VSF_SIM_BUS_HAL_CFG_USART_WIRE_SIZE];
    uint32_t head;
    uint32_t tail;
    uint32_t count;
    uint32_t rts_ready;
    uint32_t single_wire_pause;
    uint32_t baudrate;
    uint32_t corrupt_next_count;
    uint8_t corrupt_xor_mask;
    uint8_t inject_frame_err;
    uint8_t inject_parity_err;
    uint8_t break_pending;
    uint32_t break_seq;
} vsf_sim_bus_usart_dir_t;

typedef struct vsf_sim_bus_usart_wire_t {
    vsf_sim_bus_usart_dir_t dir[2];
} vsf_sim_bus_usart_wire_t;

typedef struct vsf_sim_bus_spi_ring_t {
    uint8_t buf[VSF_SIM_BUS_HAL_CFG_SPI_WIRE_SIZE];
    uint32_t head;
    uint32_t tail;
    uint32_t count;
} vsf_sim_bus_spi_ring_t;

typedef struct vsf_sim_bus_spi_wire_t {
    uint32_t nss_active;
    uint32_t nss_frame_seq;
    uint32_t frame_clock_bytes;
    uint32_t slave_expect_seq;
    uint32_t slave_ready;
    uint32_t slave_underrun_count;
    vsf_sim_bus_spi_ring_t mosi;
    vsf_sim_bus_spi_ring_t miso;
} vsf_sim_bus_spi_wire_t;

typedef enum vsf_sim_bus_i2c_wire_state_t {
    VSF_SIM_BUS_I2C_WIRE_IDLE = 0,
    VSF_SIM_BUS_I2C_WIRE_REQ_PENDING,
    VSF_SIM_BUS_I2C_WIRE_STRETCHING,
    VSF_SIM_BUS_I2C_WIRE_DONE,
} vsf_sim_bus_i2c_wire_state_t;

typedef struct vsf_sim_bus_i2c_wire_t {
    uint32_t state;
    uint16_t address;
    uint8_t is_read;
    uint8_t has_start;
    uint8_t has_restart;
    uint8_t has_stop;
    uint8_t addr_acked;
    uint8_t stretch_active;
    uint16_t count;
    uint16_t acked_count;
    uint32_t clock_hz;
    uint64_t stretch_until_ns;
    uint32_t slave_present;
    uint16_t slave_addr;
    uint8_t force_addr_nack;
    uint16_t force_data_nack_after;
    uint16_t reserved;
    uint32_t timeout_count;
    uint8_t tx_buf[VSF_SIM_BUS_HAL_CFG_I2C_BUF_SIZE];
    uint8_t rx_buf[VSF_SIM_BUS_HAL_CFG_I2C_BUF_SIZE];
} vsf_sim_bus_i2c_wire_t;

typedef struct vsf_sim_bus_gpio_side_t {
    uint32_t out_dir;
    uint32_t out_val;
    uint32_t open_drain;
    uint32_t pull_up;
    uint32_t pull_down;
} vsf_sim_bus_gpio_side_t;

typedef struct vsf_sim_bus_gpio_wire_t {
    vsf_sim_bus_gpio_side_t side[2];
    uint32_t ext_drive_mask;
    uint32_t ext_drive_val;
    uint32_t resolved_level;
} vsf_sim_bus_gpio_wire_t;

typedef struct vsf_sim_bus_shm_t {
    uint32_t magic;
    uint32_t version;
    uint32_t total_size;
    uint32_t abandoned_locks;
    uint64_t bus_time_ns;
    vsf_sim_bus_peer_state_t peer[2];
    vsf_sim_bus_usart_wire_t usart[VSF_SIM_BUS_HAL_CFG_USART_NUM];
    vsf_sim_bus_spi_wire_t spi[VSF_SIM_BUS_HAL_CFG_SPI_NUM];
    vsf_sim_bus_i2c_wire_t i2c[VSF_SIM_BUS_HAL_CFG_I2C_NUM];
    vsf_sim_bus_gpio_wire_t gpio;
} vsf_sim_bus_shm_t;

typedef struct vsf_sim_bus_ipc_t {
    vsf_sim_bus_shm_t *shm;
    uint8_t side;
    bool is_loopback;
    bool is_owner;
    bool open;
    uint32_t last_peer_epoch;
    uint32_t peer_disconnect_count;
    uint32_t peer_restart_count;
    char bus_name[VSF_SIM_BUS_NAME_MAX];
    void *os_shm;
    void *os_mtx;
    void *os_ev[2];
} vsf_sim_bus_ipc_t;

typedef struct vsf_sim_bus_proc_t {
    void *os_handle;
    uint32_t pid;
    bool running;
} vsf_sim_bus_proc_t;

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ PROTOTYPES ====================================*/

extern vsf_err_t vsf_sim_bus_ipc_init_loopback(vsf_sim_bus_ipc_t *ipc_a, vsf_sim_bus_ipc_t *ipc_b,
                                               vsf_sim_bus_shm_t *shm);
extern vsf_err_t vsf_sim_bus_ipc_open(vsf_sim_bus_ipc_t *ipc, const char *bus_name, uint8_t side, bool create_owner);
extern void vsf_sim_bus_ipc_close(vsf_sim_bus_ipc_t *ipc);
extern vsf_err_t vsf_sim_bus_ipc_lock(vsf_sim_bus_ipc_t *ipc);
extern void vsf_sim_bus_ipc_unlock(vsf_sim_bus_ipc_t *ipc);
extern void vsf_sim_bus_ipc_signal_peer(vsf_sim_bus_ipc_t *ipc);
extern vsf_err_t vsf_sim_bus_ipc_wait_self(vsf_sim_bus_ipc_t *ipc, uint32_t timeout_ms);
extern uint64_t vsf_sim_bus_ipc_advance_time_ns(vsf_sim_bus_ipc_t *ipc, uint64_t delta_ns);
extern uint64_t vsf_sim_bus_ipc_now_ns(vsf_sim_bus_ipc_t *ipc);
/* NULL-OK(restarted_out) restarted_out 为 NULL 表示不读取对端重启标记。 */
extern bool vsf_sim_bus_ipc_check_peer(vsf_sim_bus_ipc_t *ipc, bool *restarted_out);
extern bool vsf_sim_bus_ipc_peer_alive(const vsf_sim_bus_ipc_t *ipc);
extern uint32_t vsf_sim_bus_ipc_current_pid(void);
extern void vsf_sim_bus_ipc_sleep_ms(uint32_t ms);

/* NULL-OK(args) args 为 NULL 表示不附加命令行参数。 */
extern vsf_err_t vsf_sim_bus_proc_spawn(vsf_sim_bus_proc_t *proc, const char *exe_path, const char *args);
/* NULL-OK(exit_code_out) exit_code_out 为 NULL 表示不读取进程退出码。 */
extern vsf_err_t vsf_sim_bus_proc_wait(vsf_sim_bus_proc_t *proc, uint32_t timeout_ms, int *exit_code_out);
extern vsf_err_t vsf_sim_bus_proc_kill(vsf_sim_bus_proc_t *proc, uint32_t exit_code);

#ifdef __cplusplus
}
#endif

#endif

#endif
