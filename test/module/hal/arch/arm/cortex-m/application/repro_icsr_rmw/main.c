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

/*
 * 复现样例：repro_icsr_rmw（Cortex-M SysTick SCB->ICSR 读-改-写清挂起缺陷）
 *
 * 复现的 Bug
 *   source/hal/arch/arm/cortex-m/cortex_m_generic.c 中的
 *   vsf_systimer_clear_int_pending_bit() 使用了读-改-写：
 *     SCB->ICSR |= SCB_ICSR_PENDSTCLR_Msk;
 *   当关中断（或高优先级中断屏蔽 SysTick）期间 SysTick 计数回绕置起
 *   SCB->ICSR.PENDSTSET（bit 26）后，调用重设目标周期的定时器接口进入
 *   __vsf_systimer_set_target(new_reload)：
 *   1. __vsf_systimer_disabled() 已检测到 PENDSTSET == 1，将旧 reload 补偿进
 *      __systimer.base，并把 __systimer.reload 更新为 new_reload（如 100 ms）；
 *   2. 随后调用 vsf_systimer_clear_int_pending_bit()，读回 SCB->ICSR 得到
 *      PENDSTSET == 1，再写回 PENDSTSET=1 | PENDSTCLR=1（违反 ARMv7-M B3.2.4）；
 *   3. 在 W1S 优先保留挂起的硬件/仿真器（如 QEMU armv7m_nvic）上 PENDSTSET 未被清除，
 *      一恢复中断即刻误触发 SysTick_Handler，把尚未经过的 new_reload（100 ms）再次
 *      累加进 __systimer.base，导致系统时钟瞬间凭空前跳 100 ms 且长周期定时器立即误触发。
 *
 * 形式化规约反例对应
 *   test/spec/quint/hal/arch/cortex_m_systimer.qnt（cm_systimer_normal，无任何人为辅助标记）
 *   由 TLC 自动搜索到的反例轨迹：
 *     actInit -> actStart -> actSetTarget(short) -> actMaskIrq -> actHwCycle(wrap, PENDSTSET=1)
 *     -> actSetTarget(long) -> actUnmaskIrq -> actSysTickIsr
 *
 * QEMU 实测输出
 *   修复前（退出码 1）：
 *     reprogram while PENDSTSET=1: pendst_after=1 before_reprogram=1 ms -> after_unmask=101+ ms, long_fired=1
 *   修复后（退出码 0）：
 *     reprogram while PENDSTSET=1: pendst_after=0 before_reprogram=1 ms -> after_unmask=1 ms, long_fired=0
 */

/*============================ INCLUDES ======================================*/

#include "vsf.h"
#include "vsf_board.h"

#include <stdlib.h>

/*============================ MACROS ========================================*/

#if VSF_USE_TRACE != ENABLED
#   error this demo depends on VSF_USE_TRACE, please enable it!
#endif

/*============================ LOCAL VARIABLES ===============================*/

static vsf_callback_timer_t __short_timer;
static vsf_callback_timer_t __long_timer;
static volatile int __short_fired;
static volatile int __long_fired;

/*============================ IMPLEMENTATION ================================*/

static void __on_short_timer(vsf_callback_timer_t *timer)
{
    VSF_UNUSED_PARAM(timer);
    __short_fired++;
}

static void __on_long_timer(vsf_callback_timer_t *timer)
{
    VSF_UNUSED_PARAM(timer);
    __long_fired++;
}

int VSF_USER_ENTRY(void)
{
    vsf_board_init();
    vsf_start_trace();

    // Run SysTick one priority level above kernel PendSV so SysTick preempts
    // immediately upon unmasking interrupts if PENDSTSET was left latched.
    vsf_systimer_prio_set(vsf_arch_prio_highest);

    vsf_callback_timer_init(&__short_timer);
    __short_timer.on_timer = __on_short_timer;
    vsf_callback_timer_init(&__long_timer);
    __long_timer.on_timer = __on_long_timer;

    vsf_systimer_tick_t vsf_t0;
    vsf_systimer_tick_t tick_before_reprogram;
    int pendst_after;

    // 1. Mask interrupts, arm a 1 ms timer, wait until SysTick wraps (PENDSTSET == 1),
    //    then replace the 1 ms timer with a 100 ms timer.
    vsf_protect_t orig = vsf_protect_int();
        vsf_t0 = vsf_systimer_get_tick();
        VSF_ASSERT(VSF_ERR_NONE == vsf_callback_timer_add_ms(&__short_timer, 1));
        while (0 == (SCB->ICSR & SCB_ICSR_PENDSTSET_Msk)) {
        }
        tick_before_reprogram = vsf_systimer_get_tick() - vsf_t0;
        VSF_ASSERT(VSF_ERR_NONE == vsf_callback_timer_remove(&__short_timer));
        VSF_ASSERT(VSF_ERR_NONE == vsf_callback_timer_add_ms(&__long_timer, 100));
        pendst_after = (0 != (SCB->ICSR & SCB_ICSR_PENDSTSET_Msk)) ? 1 : 0;
    vsf_unprotect_int(orig);

    vsf_thread_yield();

    uint32_t before_ms = (uint32_t)vsf_systimer_tick_to_ms(tick_before_reprogram);
    uint32_t after_ms = (uint32_t)vsf_systimer_tick_to_ms(vsf_systimer_get_tick() - vsf_t0);
    int early_long_fired = __long_fired;

    vsf_trace_info(
        "reprogram while PENDSTSET=1: pendst_after=%d before_reprogram=%lu ms -> after_unmask=%lu ms, long_fired=%d"
        VSF_TRACE_CFG_LINEEND,
        pendst_after, (unsigned long)before_ms, (unsigned long)after_ms, early_long_fired
    );

    if ((0 != pendst_after) || (0 != early_long_fired) || ((after_ms - before_ms) >= 50UL)) {
        exit(1);
    }

    vsf_thread_delay_ms(105);
    uint32_t final_ms = (uint32_t)vsf_systimer_tick_to_ms(vsf_systimer_get_tick() - vsf_t0);
    vsf_trace_info(
        "after 105 ms wait: long_fired=%d final_ms=%lu" VSF_TRACE_CFG_LINEEND,
        __long_fired, (unsigned long)final_ms
    );

    exit((1 == __long_fired) && (final_ms >= 100UL) ? 0 : 1);
    return 0;
}
