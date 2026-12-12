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

#include "hal/vsf_hal_cfg.h"

#if defined(VSF_HAL_USE_SIMBUS) && VSF_HAL_USE_SIMBUS == ENABLED

#if !(defined(_WIN32) || defined(__linux__) || defined(__APPLE__))
#error "SimBus IPC is host-OS only"
#endif

#include "./vsf_sim_bus_ipc.h"

#include <stdio.h>
#include <string.h>

#if defined(_WIN32)
#include <Windows.h>
#else
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#endif

/*============================ MACROS ========================================*/

#define __VSF_SIM_BUS_IPC_OBJ_NAME_MAX 192u
#define __VSF_SIM_BUS_IPC_CMD_CAP      2048u

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

#if !defined(_WIN32)
typedef struct timespec vsf_sim_timespec_t;
#endif

/*============================ PROTOTYPES ====================================*/

static void __vsf_sim_bus_ipc_init_shm(vsf_sim_bus_shm_t *shm);
static void __vsf_sim_bus_ipc_register_endpoint(vsf_sim_bus_ipc_t *ipc);

/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static void __vsf_sim_bus_ipc_init_shm(vsf_sim_bus_shm_t *shm)
{
    memset(shm, 0, sizeof(*shm));
    shm->magic = VSF_SIM_BUS_SHM_MAGIC;
    shm->version = VSF_SIM_BUS_SHM_VERSION;
    shm->total_size = (uint32_t)sizeof(*shm);
    for (uint32_t i = 0u; i < VSF_SIM_BUS_HAL_CFG_USART_NUM; i++) {
        shm->usart[i].dir[0].rts_ready = 1u;
        shm->usart[i].dir[1].rts_ready = 1u;
    }
    for (uint32_t i = 0u; i < VSF_SIM_BUS_HAL_CFG_I2C_NUM; i++) {
        shm->i2c[i].force_data_nack_after = 0xFFFFu;
    }
}

static void __vsf_sim_bus_ipc_register_endpoint(vsf_sim_bus_ipc_t *ipc)
{
    uint8_t other = (uint8_t)(1u - ipc->side);
    vsf_sim_bus_peer_state_t *self_peer = &ipc->shm->peer[ipc->side];
    self_peer->pid = vsf_sim_bus_ipc_current_pid();
    self_peer->epoch = self_peer->epoch + 1u;
    self_peer->connected = 1u;
    ipc->last_peer_epoch = ipc->shm->peer[other].epoch;
}

vsf_err_t vsf_sim_bus_ipc_init_loopback(vsf_sim_bus_ipc_t *ipc_a, vsf_sim_bus_ipc_t *ipc_b, vsf_sim_bus_shm_t *shm)
{
    VSF_ASSERT(ipc_a != NULL);
    VSF_ASSERT(ipc_b != NULL);
    VSF_ASSERT(shm != NULL);
    memset(ipc_a, 0, sizeof(*ipc_a));
    memset(ipc_b, 0, sizeof(*ipc_b));
    __vsf_sim_bus_ipc_init_shm(shm);

    ipc_a->shm = shm;
    ipc_a->side = VSF_SIM_BUS_SIDE_A;
    ipc_a->is_loopback = true;
    ipc_a->is_owner = true;
    ipc_a->open = true;

    ipc_b->shm = shm;
    ipc_b->side = VSF_SIM_BUS_SIDE_B;
    ipc_b->is_loopback = true;
    ipc_b->is_owner = false;
    ipc_b->open = true;

    __vsf_sim_bus_ipc_register_endpoint(ipc_a);
    __vsf_sim_bus_ipc_register_endpoint(ipc_b);
    ipc_a->last_peer_epoch = shm->peer[VSF_SIM_BUS_SIDE_B].epoch;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_sim_bus_ipc_open(vsf_sim_bus_ipc_t *ipc, const char *bus_name, uint8_t side, bool create_owner)
{
    VSF_ASSERT(ipc != NULL);
    VSF_ASSERT(bus_name != NULL);
    if ((bus_name[0] == '\0') || (side > VSF_SIM_BUS_SIDE_B)) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    memset(ipc, 0, sizeof(*ipc));
    ipc->side = side;
    ipc->is_owner = create_owner;
    int written = snprintf(ipc->bus_name, sizeof(ipc->bus_name), "%s", bus_name);
    if ((written < 0) || ((size_t)written >= sizeof(ipc->bus_name))) {
        return VSF_ERR_INVALID_PARAMETER;
    }

#if defined(_WIN32)
    char shm_name[__VSF_SIM_BUS_IPC_OBJ_NAME_MAX];
    char mtx_name[__VSF_SIM_BUS_IPC_OBJ_NAME_MAX];
    char ev0_name[__VSF_SIM_BUS_IPC_OBJ_NAME_MAX];
    char ev1_name[__VSF_SIM_BUS_IPC_OBJ_NAME_MAX];
    int n_shm = snprintf(shm_name, sizeof(shm_name), "Local\\vsf_sim_bus_%s_shm", bus_name);
    int n_mtx = snprintf(mtx_name, sizeof(mtx_name), "Local\\vsf_sim_bus_%s_mtx", bus_name);
    int n_ev0 = snprintf(ev0_name, sizeof(ev0_name), "Local\\vsf_sim_bus_%s_ev0", bus_name);
    int n_ev1 = snprintf(ev1_name, sizeof(ev1_name), "Local\\vsf_sim_bus_%s_ev1", bus_name);
    if ((n_shm < 0) || ((size_t)n_shm >= sizeof(shm_name)) || (n_mtx < 0) || ((size_t)n_mtx >= sizeof(mtx_name)) ||
        (n_ev0 < 0) || ((size_t)n_ev0 >= sizeof(ev0_name)) || (n_ev1 < 0) || ((size_t)n_ev1 >= sizeof(ev1_name))) {
        return VSF_ERR_INVALID_PARAMETER;
    }

    HANDLE h_shm = NULL;
    if (create_owner) {
        h_shm = CreateFileMappingA(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0u, (DWORD)sizeof(vsf_sim_bus_shm_t),
                                   shm_name);
    } else {
        h_shm = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, shm_name);
    }
    if (h_shm == NULL) {
        return VSF_ERR_NOT_AVAILABLE;
    }

    bool already_exists = create_owner && (GetLastError() == ERROR_ALREADY_EXISTS);
    vsf_sim_bus_shm_t *shm = (vsf_sim_bus_shm_t *)MapViewOfFile(h_shm, FILE_MAP_ALL_ACCESS, 0u, 0u,
                                                                sizeof(vsf_sim_bus_shm_t));
    if (shm == NULL) {
        CloseHandle(h_shm);
        return VSF_ERR_FAIL;
    }

    HANDLE h_mtx = create_owner ? CreateMutexA(NULL, FALSE, mtx_name) : OpenMutexA(SYNCHRONIZE, FALSE, mtx_name);
    HANDLE h_ev0 = create_owner ? CreateEventA(NULL, FALSE, FALSE, ev0_name)
                                : OpenEventA(EVENT_ALL_ACCESS, FALSE, ev0_name);
    HANDLE h_ev1 = create_owner ? CreateEventA(NULL, FALSE, FALSE, ev1_name)
                                : OpenEventA(EVENT_ALL_ACCESS, FALSE, ev1_name);

    if ((h_mtx == NULL) || (h_ev0 == NULL) || (h_ev1 == NULL)) {
        if (h_mtx != NULL) {
            CloseHandle(h_mtx);
        }
        if (h_ev0 != NULL) {
            CloseHandle(h_ev0);
        }
        if (h_ev1 != NULL) {
            CloseHandle(h_ev1);
        }
        UnmapViewOfFile(shm);
        CloseHandle(h_shm);
        return VSF_ERR_NOT_AVAILABLE;
    }

    ipc->shm = shm;
    ipc->os_shm = h_shm;
    ipc->os_mtx = h_mtx;
    ipc->os_ev[0] = h_ev0;
    ipc->os_ev[1] = h_ev1;
    ipc->open = true;

    vsf_err_t lock_err = vsf_sim_bus_ipc_lock(ipc);
    if (lock_err != VSF_ERR_NONE) {
        vsf_sim_bus_ipc_close(ipc);
        return lock_err;
    }

    if (create_owner && !already_exists) {
        __vsf_sim_bus_ipc_init_shm(shm);
    } else if ((shm->magic != VSF_SIM_BUS_SHM_MAGIC) || (shm->version != VSF_SIM_BUS_SHM_VERSION) ||
               (shm->total_size != (uint32_t)sizeof(*shm))) {
        vsf_sim_bus_ipc_unlock(ipc);
        vsf_sim_bus_ipc_close(ipc);
        return VSF_ERR_INVALID_PARAMETER;
    }

    __vsf_sim_bus_ipc_register_endpoint(ipc);
    vsf_sim_bus_ipc_unlock(ipc);
    vsf_sim_bus_ipc_signal_peer(ipc);
    return VSF_ERR_NONE;
#else
    char shm_name[__VSF_SIM_BUS_IPC_OBJ_NAME_MAX];
    char sem_mtx_name[__VSF_SIM_BUS_IPC_OBJ_NAME_MAX];
    char sem_ev0_name[__VSF_SIM_BUS_IPC_OBJ_NAME_MAX];
    char sem_ev1_name[__VSF_SIM_BUS_IPC_OBJ_NAME_MAX];
    snprintf(shm_name, sizeof(shm_name), "/vsf_sim_bus_%s_shm", bus_name);
    snprintf(sem_mtx_name, sizeof(sem_mtx_name), "/vsf_sim_bus_%s_mtx", bus_name);
    snprintf(sem_ev0_name, sizeof(sem_ev0_name), "/vsf_sim_bus_%s_ev0", bus_name);
    snprintf(sem_ev1_name, sizeof(sem_ev1_name), "/vsf_sim_bus_%s_ev1", bus_name);

    int fd = shm_open(shm_name, create_owner ? (O_CREAT | O_RDWR) : O_RDWR, 0600);
    if (fd < 0) {
        return VSF_ERR_NOT_AVAILABLE;
    }
    if (create_owner && (ftruncate(fd, (off_t)sizeof(vsf_sim_bus_shm_t)) != 0)) {
        close(fd);
        return VSF_ERR_FAIL;
    }
    void *mapped = mmap(NULL, sizeof(vsf_sim_bus_shm_t), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    if (mapped == MAP_FAILED) {
        return VSF_ERR_FAIL;
    }
    sem_t *mtx = sem_open(sem_mtx_name, create_owner ? O_CREAT : 0, 0600, 1u);
    sem_t *ev0 = sem_open(sem_ev0_name, create_owner ? O_CREAT : 0, 0600, 0u);
    sem_t *ev1 = sem_open(sem_ev1_name, create_owner ? O_CREAT : 0, 0600, 0u);
    if ((mtx == SEM_FAILED) || (ev0 == SEM_FAILED) || (ev1 == SEM_FAILED)) {
        if (mtx != SEM_FAILED) {
            sem_close(mtx);
        }
        if (ev0 != SEM_FAILED) {
            sem_close(ev0);
        }
        if (ev1 != SEM_FAILED) {
            sem_close(ev1);
        }
        munmap(mapped, sizeof(vsf_sim_bus_shm_t));
        return VSF_ERR_NOT_AVAILABLE;
    }

    ipc->shm = (vsf_sim_bus_shm_t *)mapped;
    ipc->os_mtx = mtx;
    ipc->os_ev[0] = ev0;
    ipc->os_ev[1] = ev1;
    ipc->open = true;

    vsf_err_t lock_err = vsf_sim_bus_ipc_lock(ipc);
    if (lock_err != VSF_ERR_NONE) {
        vsf_sim_bus_ipc_close(ipc);
        return lock_err;
    }
    if (create_owner && (ipc->shm->magic != VSF_SIM_BUS_SHM_MAGIC)) {
        __vsf_sim_bus_ipc_init_shm(ipc->shm);
    }
    __vsf_sim_bus_ipc_register_endpoint(ipc);
    vsf_sim_bus_ipc_unlock(ipc);
    vsf_sim_bus_ipc_signal_peer(ipc);
    return VSF_ERR_NONE;
#endif
}

void vsf_sim_bus_ipc_close(vsf_sim_bus_ipc_t *ipc)
{
    VSF_ASSERT(ipc != NULL);
    if (!ipc->open) {
        return;
    }
    if ((ipc->shm != NULL) && (vsf_sim_bus_ipc_lock(ipc) == VSF_ERR_NONE)) {
        ipc->shm->peer[ipc->side].connected = 0u;
        vsf_sim_bus_ipc_unlock(ipc);
        vsf_sim_bus_ipc_signal_peer(ipc);
    }

    if (!ipc->is_loopback) {
#if defined(_WIN32)
        if (ipc->os_ev[0] != NULL) {
            CloseHandle((HANDLE)ipc->os_ev[0]);
        }
        if (ipc->os_ev[1] != NULL) {
            CloseHandle((HANDLE)ipc->os_ev[1]);
        }
        if (ipc->os_mtx != NULL) {
            CloseHandle((HANDLE)ipc->os_mtx);
        }
        if (ipc->shm != NULL) {
            UnmapViewOfFile(ipc->shm);
        }
        if (ipc->os_shm != NULL) {
            CloseHandle((HANDLE)ipc->os_shm);
        }
#else
        if (ipc->os_ev[0] != NULL) {
            sem_close((sem_t *)ipc->os_ev[0]);
        }
        if (ipc->os_ev[1] != NULL) {
            sem_close((sem_t *)ipc->os_ev[1]);
        }
        if (ipc->os_mtx != NULL) {
            sem_close((sem_t *)ipc->os_mtx);
        }
        if (ipc->shm != NULL) {
            munmap(ipc->shm, sizeof(vsf_sim_bus_shm_t));
        }
        if (ipc->is_owner) {
            char name_buf[__VSF_SIM_BUS_IPC_OBJ_NAME_MAX];
            snprintf(name_buf, sizeof(name_buf), "/vsf_sim_bus_%s_shm", ipc->bus_name);
            shm_unlink(name_buf);
            snprintf(name_buf, sizeof(name_buf), "/vsf_sim_bus_%s_mtx", ipc->bus_name);
            sem_unlink(name_buf);
            snprintf(name_buf, sizeof(name_buf), "/vsf_sim_bus_%s_ev0", ipc->bus_name);
            sem_unlink(name_buf);
            snprintf(name_buf, sizeof(name_buf), "/vsf_sim_bus_%s_ev1", ipc->bus_name);
            sem_unlink(name_buf);
        }
#endif
    }

    memset(ipc, 0, sizeof(*ipc));
}

vsf_err_t vsf_sim_bus_ipc_lock(vsf_sim_bus_ipc_t *ipc)
{
    VSF_ASSERT(ipc != NULL);
    if (!ipc->open || (ipc->shm == NULL)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (ipc->is_loopback) {
        return VSF_ERR_NONE;
    }
#if defined(_WIN32)
    DWORD wr = WaitForSingleObject((HANDLE)ipc->os_mtx, VSF_SIM_BUS_HAL_CFG_LOCK_TIMEOUT_MS);
    if (wr == WAIT_OBJECT_0) {
        return VSF_ERR_NONE;
    }
    if (wr == WAIT_ABANDONED) {
        ipc->shm->abandoned_locks++;
        return VSF_ERR_NONE;
    }
    if (wr == WAIT_TIMEOUT) {
        return VSF_ERR_TIMEOUT;
    }
    return VSF_ERR_IO;
#else
    if (sem_wait((sem_t *)ipc->os_mtx) == 0) {
        return VSF_ERR_NONE;
    }
    return VSF_ERR_IO;
#endif
}

void vsf_sim_bus_ipc_unlock(vsf_sim_bus_ipc_t *ipc)
{
    VSF_ASSERT(ipc != NULL);
    if (!ipc->open || ipc->is_loopback) {
        return;
    }
#if defined(_WIN32)
    (void)ReleaseMutex((HANDLE)ipc->os_mtx);
#else
    (void)sem_post((sem_t *)ipc->os_mtx);
#endif
}

void vsf_sim_bus_ipc_signal_peer(vsf_sim_bus_ipc_t *ipc)
{
    VSF_ASSERT(ipc != NULL);
    if (!ipc->open || ipc->is_loopback) {
        return;
    }
    uint8_t peer = (uint8_t)(1u - ipc->side);
#if defined(_WIN32)
    if (ipc->os_ev[peer] != NULL) {
        (void)SetEvent((HANDLE)ipc->os_ev[peer]);
    }
#else
    if (ipc->os_ev[peer] != NULL) {
        (void)sem_post((sem_t *)ipc->os_ev[peer]);
    }
#endif
}

vsf_err_t vsf_sim_bus_ipc_wait_self(vsf_sim_bus_ipc_t *ipc, uint32_t timeout_ms)
{
    VSF_ASSERT(ipc != NULL);
    if (!ipc->open) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (ipc->is_loopback) {
        return VSF_ERR_NONE;
    }
#if defined(_WIN32)
    DWORD wr = WaitForSingleObject((HANDLE)ipc->os_ev[ipc->side], timeout_ms);
    if (wr == WAIT_OBJECT_0) {
        return VSF_ERR_NONE;
    }
    if (wr == WAIT_TIMEOUT) {
        return VSF_ERR_TIMEOUT;
    }
    return VSF_ERR_IO;
#else
    vsf_sim_timespec_t ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += (time_t)(timeout_ms / 1000u);
    ts.tv_nsec += (long)((timeout_ms % 1000u) * 1000000u);
    if (ts.tv_nsec >= 1000000000L) {
        ts.tv_sec += 1;
        ts.tv_nsec -= 1000000000L;
    }
    if (sem_timedwait((sem_t *)ipc->os_ev[ipc->side], &ts) == 0) {
        return VSF_ERR_NONE;
    }
    return (errno == ETIMEDOUT) ? VSF_ERR_TIMEOUT : VSF_ERR_IO;
#endif
}

uint64_t vsf_sim_bus_ipc_advance_time_ns(vsf_sim_bus_ipc_t *ipc, uint64_t delta_ns)
{
    VSF_ASSERT(ipc != NULL);
    if (!ipc->open || (ipc->shm == NULL)) {
        return 0u;
    }
    vsf_err_t err = vsf_sim_bus_ipc_lock(ipc);
    if (err != VSF_ERR_NONE) {
        return 0u;
    }
    ipc->shm->bus_time_ns += delta_ns;
    uint64_t now_ns = ipc->shm->bus_time_ns;
    vsf_sim_bus_ipc_unlock(ipc);
    return now_ns;
}

uint64_t vsf_sim_bus_ipc_now_ns(vsf_sim_bus_ipc_t *ipc)
{
    VSF_ASSERT(ipc != NULL);
    if (!ipc->open || (ipc->shm == NULL)) {
        return 0u;
    }
    return ipc->shm->bus_time_ns;
}

bool vsf_sim_bus_ipc_peer_alive(const vsf_sim_bus_ipc_t *ipc)
{
    VSF_ASSERT(ipc != NULL);
    if (!ipc->open || (ipc->shm == NULL)) {
        return false;
    }
    uint8_t other = (uint8_t)(1u - ipc->side);
    uint32_t connected = ipc->shm->peer[other].connected;
    uint32_t pid = ipc->shm->peer[other].pid;
    if ((connected == 0u) || (pid == 0u)) {
        return false;
    }
    if (ipc->is_loopback) {
        return true;
    }
#if defined(_WIN32)
    HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, (DWORD)pid);
    if (h == NULL) {
        return false;
    }
    DWORD wr = WaitForSingleObject(h, 0u);
    CloseHandle(h);
    return wr == WAIT_TIMEOUT;
#else
    return kill((pid_t)pid, 0) == 0;
#endif
}

/* NULL-OK(restarted_out) restarted_out 为 NULL 表示不读取对端重启标记。 */
bool vsf_sim_bus_ipc_check_peer(vsf_sim_bus_ipc_t *ipc, bool *restarted_out)
{
    VSF_ASSERT(ipc != NULL);
    if (restarted_out != NULL) {
        *restarted_out = false;
    }
    if (!ipc->open || (ipc->shm == NULL)) {
        return false;
    }

    uint8_t other = (uint8_t)(1u - ipc->side);
    uint32_t peer_epoch = ipc->shm->peer[other].epoch;
    bool alive = vsf_sim_bus_ipc_peer_alive(ipc);
    if (!alive) {
        if (ipc->shm->peer[other].connected != 0u) {
            if (vsf_sim_bus_ipc_lock(ipc) == VSF_ERR_NONE) {
                ipc->shm->peer[other].connected = 0u;
                vsf_sim_bus_ipc_unlock(ipc);
            }
            ipc->peer_disconnect_count++;
        }
        return false;
    }

    if ((peer_epoch != 0u) && (peer_epoch != ipc->last_peer_epoch)) {
        if (ipc->last_peer_epoch != 0u) {
            ipc->peer_restart_count++;
            if (restarted_out != NULL) {
                *restarted_out = true;
            }
        }
        ipc->last_peer_epoch = peer_epoch;
    }
    return true;
}

uint32_t vsf_sim_bus_ipc_current_pid(void)
{
#if defined(_WIN32)
    return (uint32_t)GetCurrentProcessId();
#else
    return (uint32_t)getpid();
#endif
}

void vsf_sim_bus_ipc_sleep_ms(uint32_t ms)
{
#if defined(_WIN32)
    Sleep((DWORD)ms);
#else
    usleep((useconds_t)(ms * 1000u));
#endif
}

/* NULL-OK(args) args 为 NULL 表示不附加命令行参数。 */
vsf_err_t vsf_sim_bus_proc_spawn(vsf_sim_bus_proc_t *proc, const char *exe_path, const char *args)
{
    VSF_ASSERT(proc != NULL);
    VSF_ASSERT(exe_path != NULL);
    if (exe_path[0] == '\0') {
        return VSF_ERR_INVALID_PARAMETER;
    }
    memset(proc, 0, sizeof(*proc));

#if defined(_WIN32)
    char cmd_utf8[__VSF_SIM_BUS_IPC_CMD_CAP];
    int written = snprintf(cmd_utf8, sizeof(cmd_utf8), "\"%s\"%s%s", exe_path, (args != NULL) ? " " : "",
                           (args != NULL) ? args : "");
    if ((written <= 0) || ((size_t)written >= sizeof(cmd_utf8))) {
        return VSF_ERR_NOT_ENOUGH_RESOURCES;
    }
    wchar_t cmd_wide[__VSF_SIM_BUS_IPC_CMD_CAP];
    if (MultiByteToWideChar(CP_UTF8, 0u, cmd_utf8, -1, cmd_wide, (int)(sizeof(cmd_wide) / sizeof(cmd_wide[0]))) <= 0) {
        return VSF_ERR_FAIL;
    }

    STARTUPINFOW si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = sizeof(si);
    if (!CreateProcessW(NULL, cmd_wide, NULL, NULL, FALSE, 0u, NULL, NULL, &si, &pi)) {
        return VSF_ERR_FAIL;
    }
    CloseHandle(pi.hThread);
    proc->os_handle = pi.hProcess;
    proc->pid = (uint32_t)pi.dwProcessId;
    proc->running = true;
    return VSF_ERR_NONE;
#else
    pid_t child = fork();
    if (child < 0) {
        return VSF_ERR_FAIL;
    }
    if (child == 0) {
        char *argv_buf[64];
        char args_copy[__VSF_SIM_BUS_IPC_CMD_CAP];
        size_t argc_val = 0u;
        argv_buf[argc_val++] = (char *)exe_path;
        if (args != NULL) {
            snprintf(args_copy, sizeof(args_copy), "%s", args);
            char *tok = strtok(args_copy, " ");
            while ((tok != NULL) && (argc_val + 1u < 64u)) {
                argv_buf[argc_val++] = tok;
                tok = strtok(NULL, " ");
            }
        }
        argv_buf[argc_val] = NULL;
        execv(exe_path, argv_buf);
        _exit(127);
    }
    proc->pid = (uint32_t)child;
    proc->running = true;
    return VSF_ERR_NONE;
#endif
}

/* NULL-OK(exit_code_out) exit_code_out 为 NULL 表示不读取进程退出码。 */
vsf_err_t vsf_sim_bus_proc_wait(vsf_sim_bus_proc_t *proc, uint32_t timeout_ms, int *exit_code_out)
{
    VSF_ASSERT(proc != NULL);
    if (!proc->running) {
        return VSF_ERR_NONE;
    }
#if defined(_WIN32)
    HANDLE h = (HANDLE)proc->os_handle;
    if (h == NULL) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    DWORD wr = WaitForSingleObject(h, timeout_ms);
    if (wr == WAIT_TIMEOUT) {
        return VSF_ERR_TIMEOUT;
    }
    if (wr != WAIT_OBJECT_0) {
        return VSF_ERR_IO;
    }
    DWORD code = 0u;
    (void)GetExitCodeProcess(h, &code);
    if (exit_code_out != NULL) {
        *exit_code_out = (int)code;
    }
    CloseHandle(h);
    proc->os_handle = NULL;
    proc->running = false;
    return VSF_ERR_NONE;
#else
    int status = 0;
    uint32_t waited = 0u;
    for (;;) {
        pid_t r = waitpid((pid_t)proc->pid, &status, WNOHANG);
        if (r > 0) {
            if (exit_code_out != NULL) {
                *exit_code_out = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
            }
            proc->running = false;
            return VSF_ERR_NONE;
        }
        if (r < 0) {
            proc->running = false;
            return VSF_ERR_IO;
        }
        if (waited >= timeout_ms) {
            return VSF_ERR_TIMEOUT;
        }
        usleep(5000u);
        waited += 5u;
    }
#endif
}

vsf_err_t vsf_sim_bus_proc_kill(vsf_sim_bus_proc_t *proc, uint32_t exit_code)
{
    VSF_ASSERT(proc != NULL);
    if (!proc->running) {
        return VSF_ERR_NONE;
    }
#if defined(_WIN32)
    HANDLE h = (HANDLE)proc->os_handle;
    if (h == NULL) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (!TerminateProcess(h, (UINT)exit_code)) {
        return VSF_ERR_FAIL;
    }
    (void)WaitForSingleObject(h, 5000u);
    CloseHandle(h);
    proc->os_handle = NULL;
    proc->running = false;
    return VSF_ERR_NONE;
#else
    VSF_UNUSED_PARAM(exit_code);
    if (kill((pid_t)proc->pid, SIGKILL) != 0) {
        return VSF_ERR_FAIL;
    }
    int status = 0;
    (void)waitpid((pid_t)proc->pid, &status, 0);
    proc->running = false;
    return VSF_ERR_NONE;
#endif
}

#endif
