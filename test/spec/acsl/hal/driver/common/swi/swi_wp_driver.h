#ifndef __VSF_ACSL_SWI_WP_DRIVER_H__
#define __VSF_ACSL_SWI_WP_DRIVER_H__

#include <stdint.h>

typedef int IRQn_Type;

#define VSF_DEV_SWI_NUM     1
#define VSF_DEV_SWI_LIST    0

extern void NVIC_DisableIRQ(IRQn_Type irq);
extern void NVIC_EnableIRQ(IRQn_Type irq);
extern void NVIC_SetPriority(IRQn_Type irq, uint32_t priority);
extern void NVIC_SetPendingIRQ(IRQn_Type irq);

#endif
