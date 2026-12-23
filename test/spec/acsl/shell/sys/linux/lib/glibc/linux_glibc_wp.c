/* @acsl-json {"unit": "shell_linux_glibc_sem", "description": "Linux shell glibc sem_wait/sem_trywait/sem_timedwait POSIX errno & -1 return WP/RTE + revert mutants", "mode": "wp", "cpp_args": ["-Itest/spec/acsl/shell/sys/linux/lib/glibc/inc", "-Isource/shell/sys/linux", "-DVSF_USE_LINUX=ENABLED", "-DVSF_LINUX_CFG_RELATIVE_PATH=DISABLED", "-DVSF_LINUX_USE_SIMPLE_STDIO=DISABLED", "-DVSF_KERNEL_CFG_EDA_SUPPORT_TIMER=ENABLED", "-DVSF_LINUX_APPLET_USE_SEMAPHORE=DISABLED"], "wp_args": ["-no-frama-c-stdlib", "-acsl-import", "test/spec/acsl/shell/sys/linux/lib/glibc/linux_glibc_contracts.acsl", "-wp-rte", "-wp-model", "Typed"], "functions": ["sem_trywait", "sem_wait", "sem_timedwait"], "provers": "qed,alt-ergo,z3", "timeout": 15, "mutants": [{"name": "revert_sem_timedwait_neg_errno", "file": "source/shell/sys/linux/lib/glibc/vsf_linux_glibc_sem.c", "old": "            errno = ETIMEDOUT;\n            return -1;", "new": "            return -ETIMEDOUT;"}, {"name": "revert_sem_trywait_zero", "file": "source/shell/sys/linux/lib/glibc/vsf_linux_glibc_sem.c", "old": "        errno = EAGAIN;\n        return -1;", "new": "        return -EAGAIN;"}]} */

#define ENABLED     1
#define DISABLED    0
#define __VSF_LINUX_CFG_H__
#define VSF_LINUX_ASSERT(x) do { (void)(x); } while (0)

#include "shell/sys/linux/lib/glibc/vsf_linux_glibc_sem.c"
