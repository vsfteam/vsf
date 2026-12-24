#ifndef __VSF_TEST_SIMPLE_SHELL_INTEG_H__
#define __VSF_TEST_SIMPLE_SHELL_INTEG_H__

#include "component/test/vsf_test/vsf_test.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

extern const vsf_test_suite_t vsf_test_kernel_simple_shell_integ;

extern void simple_shell_host_boot(void);
extern void simple_shell_host_pump(void);
extern void simple_shell_host_tick_set(uint64_t tick);
extern void simple_shell_host_advance_ticks(uint64_t delta);

#ifdef __cplusplus
}
#endif

#endif
