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
#include "vsf_board.h"

#include <stdio.h>
#include <stdlib.h>

/*============================ LOCAL VARIABLES ===============================*/

static volatile uint32_t __usr_systick_irqs;
static volatile uint32_t __swi_irqs;

/*============================ IMPLEMENTATION ================================*/

VSF_CAL_ROOT VSF_CAL_ISR(SysTick_Handler)
{
    VSF_ASSERT(15 == vsf_get_interrupt_id());
    __usr_systick_irqs++;
}

static void __swi_handler(void *param)
{
    volatile uint32_t *counter = param;
    VSF_ASSERT(vsf_get_interrupt());
    (*counter)++;
}

int main(void)
{
    vsf_board_init();
    VSF_ASSERT(vsf_arch_init());
    VSF_ASSERT(0 == SysTick->CTRL);
    VSF_ASSERT(0 == SysTick->LOAD);

    VSF_ASSERT(VSF_ERR_NONE == vsf_swi_init(0, vsf_arch_prio_1, __swi_handler, (void *)&__swi_irqs));
    VSF_ASSERT(VSF_ERR_NONE == vsf_swi_init(1, vsf_arch_prio_1, __swi_handler, (void *)&__swi_irqs));
    vsf_enable_interrupt();
    vsf_swi_trigger(0);
    vsf_swi_trigger(1);
    VSF_ASSERT(2 == __swi_irqs);

    NVIC_SetPriority(SysTick_IRQn, (uint32_t)vsf_arch_prio_0);
    SysTick_Config(VSF_SYSTIMER_FREQ / 1000UL);

    while (__usr_systick_irqs < 3) {
        vsf_arch_sleep(0);
    }
    SysTick->CTRL = 0;

    printf("arch_none: pass\n");
    exit(0);
    return 0;
}
