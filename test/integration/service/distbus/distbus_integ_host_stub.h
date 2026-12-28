#ifndef __DISTBUS_INTEG_HOST_STUB_H__
#define __DISTBUS_INTEG_HOST_STUB_H__

#include <stdbool.h>
#include <stdint.h>

void distbus_integ_host_boot(void);
void distbus_integ_host_pump(void);
bool distbus_integ_host_run_until(bool (*done_fn)(void *ctx), void *ctx, uint32_t max_iters);

#endif /* __DISTBUS_INTEG_HOST_STUB_H__ */
