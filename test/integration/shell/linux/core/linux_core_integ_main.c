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

#define __VSF_EDA_CLASS_INHERIT__
#include "vsf.h"
#include "component/test/vsf_test/vsf_test.h"

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

/*============================ LOCAL VARIABLES ===============================*/

static uint8_t __s_heap_buf[VSF_HEAP_SIZE];
static uint8_t __s_stdio_rx_buf[256];
static uint8_t __s_stdio_tx_buf[256];

static vsf_mem_stream_t __s_stdio_rx = {
    .op             = &vsf_mem_stream_op,
    .buffer         = __s_stdio_rx_buf,
    .size           = sizeof(__s_stdio_rx_buf),
};

static vsf_mem_stream_t __s_stdio_tx = {
    .op             = &vsf_mem_stream_op,
    .buffer         = __s_stdio_tx_buf,
    .size           = sizeof(__s_stdio_tx_buf),
};

static vsf_eda_t __s_boot_eda;
static int __s_argc = 0;
static char **__s_argv = NULL;
static volatile bool __s_done = false;
static volatile int __s_exit_code = 1;

/*============================ PROTOTYPES ====================================*/

extern vsf_err_t linux_core_integ_start_linux(vsf_stream_t *in, vsf_stream_t *out);
extern void vsf_plug_in_on_kernel_idle(void);

/*============================ IMPLEMENTATION ================================*/

vsf_mem_t vsf_service_req___heap_memory_buffer___from_usr(void)
{
    vsf_mem_t mem = {
        .buffer = __s_heap_buf,
        .size   = sizeof(__s_heap_buf),
    };
    return mem;
}

bool vsf_driver_init(void)
{
    return true;
}

int __vsf_arch_trace(int level, const char *format, ...)
{
    VSF_UNUSED_PARAM(level);
    VSF_UNUSED_PARAM(format);
    return 0;
}

int __wrap_vsnprintf(char *buf, size_t size, const char *fmt, va_list ap)
{
    return vsnprintf(buf, size, fmt, ap);
}

int __wrap_snprintf(char *buf, size_t size, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(buf, size, fmt, ap);
    va_end(ap);
    return r;
}

#if defined(__WIN__) && defined(__CPU_X64__)
__attribute__((naked)) int SetJumpUser(void *env)
{
    __asm__(
        "popq %rdx\n"
        "movq %rbx, 0x00(%rcx)\n"
        "movq %rsp, 0x08(%rcx)\n"
        "movq %rbp, 0x10(%rcx)\n"
        "movq %rdi, 0x18(%rcx)\n"
        "movq %rsi, 0x20(%rcx)\n"
        "movq %r12, 0x28(%rcx)\n"
        "movq %r13, 0x30(%rcx)\n"
        "movq %r14, 0x38(%rcx)\n"
        "movq %r15, 0x40(%rcx)\n"
        "movq %rdx, 0x48(%rcx)\n"
        "stmxcsr 0x50(%rcx)\n"
        "movdqu %xmm6, 0x58(%rcx)\n"
        "movdqu %xmm7, 0x68(%rcx)\n"
        "movdqu %xmm8, 0x78(%rcx)\n"
        "movdqu %xmm9, 0x88(%rcx)\n"
        "movdqu %xmm10, 0x98(%rcx)\n"
        "movdqu %xmm11, 0xa8(%rcx)\n"
        "movdqu %xmm12, 0xb8(%rcx)\n"
        "movdqu %xmm13, 0xc8(%rcx)\n"
        "movdqu %xmm14, 0xd8(%rcx)\n"
        "movdqu %xmm15, 0xe8(%rcx)\n"
        "xorl %eax, %eax\n"
        "jmpq *%rdx\n"
    );
}

__attribute__((naked)) void LongJumpUser(void *env, int val)
{
    __asm__(
        "movq 0x00(%rcx), %rbx\n"
        "movq 0x08(%rcx), %rsp\n"
        "movq 0x10(%rcx), %rbp\n"
        "movq 0x18(%rcx), %rdi\n"
        "movq 0x20(%rcx), %rsi\n"
        "movq 0x28(%rcx), %r12\n"
        "movq 0x30(%rcx), %r13\n"
        "movq 0x38(%rcx), %r14\n"
        "movq 0x40(%rcx), %r15\n"
        "ldmxcsr 0x50(%rcx)\n"
        "movdqu 0x58(%rcx), %xmm6\n"
        "movdqu 0x68(%rcx), %xmm7\n"
        "movdqu 0x78(%rcx), %xmm8\n"
        "movdqu 0x88(%rcx), %xmm9\n"
        "movdqu 0x98(%rcx), %xmm10\n"
        "movdqu 0xa8(%rcx), %xmm11\n"
        "movdqu 0xb8(%rcx), %xmm12\n"
        "movdqu 0xc8(%rcx), %xmm13\n"
        "movdqu 0xd8(%rcx), %xmm14\n"
        "movdqu 0xe8(%rcx), %xmm15\n"
        "movl %edx, %eax\n"
        "testl %eax, %eax\n"
        "jnz 1f\n"
        "movl $1, %eax\n"
        "1:\n"
        "jmpq *0x48(%rcx)\n"
    );
}
#endif

size_t linux_core_integ_heap_used(void)
{
    vsf_heap_statistics_t stat = { 0 };
    vsf_heap_statistics(&stat);
    return (size_t)stat.used_size;
}

int linux_core_integ_run_vsf_test(void)
{
    static vsf_test_t engine;
    vsf_test_init(&engine, NULL);
    int rc = vsf_test_cli_run(&engine, __s_argc, __s_argv);
    fflush(stdout);
    __s_exit_code = rc;
    __s_done = true;
    return rc;
}

static void __boot_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_UNUSED_PARAM(eda);
    if (evt == VSF_EVT_INIT) {
        VSF_STREAM_INIT(&__s_stdio_rx);
        VSF_STREAM_INIT(&__s_stdio_tx);
        vsf_err_t err = linux_core_integ_start_linux(
            &__s_stdio_rx.use_as__vsf_stream_t,
            &__s_stdio_tx.use_as__vsf_stream_t);
        VSF_ASSERT(VSF_ERR_NONE == err);
    }
}

int main(int argc, char **argv)
{
    __s_argc = argc;
    __s_argv = argv;

    __vsf_kernel_os_start();

    __s_boot_eda.fn.evthandler = __boot_evthandler;
    vsf_err_t err = vsf_eda_init(&__s_boot_eda, vsf_prio_0);
    VSF_ASSERT(VSF_ERR_NONE == err);

    while (!__s_done) {
        __vsf_kernel_os_run_priority(vsf_prio_0);
        if (__s_done) {
            break;
        }
        vsf_plug_in_on_kernel_idle();
    }

    return __s_exit_code;
}
