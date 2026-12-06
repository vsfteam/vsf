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

#include "vsf.h"
#include "./vsf_board.h"

#include <stdio.h>
#include <stdlib.h>

/*============================ MACROS ========================================*/

#define __SEMIHOSTING_SYS_EXIT_EXTENDED                 0x20UL
#define __ADP_STOPPED_APPLICATION_EXIT                  0x20026UL

/*============================ LOCAL VARIABLES ===============================*/

extern char __sbrk_start;
extern char __HeapLimit;
static char *__heap_brk = &__sbrk_start;

/*============================ IMPLEMENTATION ================================*/

static void __uart0_init(void)
{
    CMSDK_UART0->CTRL = 0;
    CMSDK_UART0->BAUDDIV = 651;     // 25MHz / 38400 = 651
    CMSDK_UART0->CTRL = CMSDK_UART_CTRL_TXEN_Msk | CMSDK_UART_CTRL_RXEN_Msk;
}

int vsf_stdout_putchar(char ch)
{
    if (0 == (CMSDK_UART0->CTRL & CMSDK_UART_CTRL_TXEN_Msk)) {
        __uart0_init();
    }
    while (CMSDK_UART0->STATE & CMSDK_UART_STATE_TXBF_Msk);
    CMSDK_UART0->DATA = (uint32_t)(uint8_t)ch;
    return (uint8_t)ch;
}

void * _sbrk(intptr_t increment)
{
    char *prev = __heap_brk;
    if ((prev + increment) > &__HeapLimit) {
        return (void *)-1;
    }
    __heap_brk += increment;
    return prev;
}

VSF_CAL_ROOT VSF_CAL_NO_RETURN void _exit(int status)
{
    volatile uint32_t block[2] = {
        __ADP_STOPPED_APPLICATION_EXIT,
        (uint32_t)status,
    };
    register uint32_t r0 __asm__("r0") = __SEMIHOSTING_SYS_EXIT_EXTENDED;
    register const volatile uint32_t *r1 __asm__("r1") = block;
    __asm__ volatile("bkpt 0xab" : "+r"(r0) : "r"(r1) : "memory");
    while (1);
}

VSF_CAL_ROOT void HardFault_Handler(void)
{
    _exit(2);
}

VSF_CAL_ROOT void MemManage_Handler(void)
{
    _exit(3);
}

VSF_CAL_ROOT void BusFault_Handler(void)
{
    _exit(4);
}

VSF_CAL_ROOT void UsageFault_Handler(void)
{
    _exit(5);
}

void vsf_board_assert_failed(const char *expr, const char *file, int line)
{
    printf("ASSERT FAILED: %s (%s:%d)\n", expr, file, line);
    fflush(stdout);
    _exit(1);
}

void vsf_board_init(void)
{
    __uart0_init();
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
}

void vsf_board_ref_timer_start(void)
{
    CMSDK_TIMER0->CTRL = 0;
    CMSDK_TIMER0->RELOAD = 0xFFFFFFFFUL;
    CMSDK_TIMER0->VALUE = 0xFFFFFFFFUL;
    CMSDK_TIMER0->CTRL = CMSDK_TIMER_CTRL_EN_Msk;
}

uint32_t vsf_board_ref_timer_get_cycles(void)
{
    return 0xFFFFFFFFUL - CMSDK_TIMER0->VALUE;
}
