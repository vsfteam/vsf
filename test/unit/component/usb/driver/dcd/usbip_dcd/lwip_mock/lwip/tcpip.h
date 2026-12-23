#ifndef __MOCK_LWIP_TCPIP_H__
#define __MOCK_LWIP_TCPIP_H__

#include <stdint.h>

typedef void *sys_thread_t;
#define TCPIP_THREAD_PRIO 1

extern void LOCK_TCPIP_CORE(void);
extern void UNLOCK_TCPIP_CORE(void);
extern sys_thread_t sys_thread_new(const char *name, void (*thread)(void *arg), void *arg, int stacksize, int prio);

#endif
