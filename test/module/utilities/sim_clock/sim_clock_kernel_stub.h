#ifndef __SIM_CLOCK_KERNEL_STUB_H__
#define __SIM_CLOCK_KERNEL_STUB_H__

#include "sim_clock.h"

void sim_clock_kernel_boot(sim_clock_t *clk);
void sim_clock_kernel_tick(void);
void sim_clock_kernel_pump(void);

#endif
