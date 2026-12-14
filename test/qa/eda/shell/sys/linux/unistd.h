/* Minimal stub simulating a VSF shell/sys/linux/ header for QA self-tests. */
#ifndef VSF_QA_STUB_SHELL_SYS_LINUX_UNISTD_H
#define VSF_QA_STUB_SHELL_SYS_LINUX_UNISTD_H

#include <stdint.h>

extern int read(int fd, void *buf, uint32_t len);

#endif
