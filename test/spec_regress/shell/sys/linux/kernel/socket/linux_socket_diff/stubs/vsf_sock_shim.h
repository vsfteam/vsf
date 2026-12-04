#ifndef __VSF_SOCK_SHIM_H__
#define __VSF_SOCK_SHIM_H__

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include "utilities/vsf_utilities.h"

#define socket                  vsf_test_socket
#define socketpair              vsf_test_socketpair
#define bind                    vsf_test_bind
#define listen                  vsf_test_listen
#define accept                  vsf_test_accept
#define accept4                 vsf_test_accept4
#define connect                 vsf_test_connect
#define shutdown                vsf_test_shutdown
#define send                    vsf_test_send
#define recv                    vsf_test_recv
#define sendto                  vsf_test_sendto
#define recvfrom                vsf_test_recvfrom
#define sendmsg                 vsf_test_sendmsg
#define recvmsg                 vsf_test_recvmsg
#define getsockopt              vsf_test_getsockopt
#define setsockopt              vsf_test_setsockopt
#define getpeername             vsf_test_getpeername
#define getsockname             vsf_test_getsockname
#define close                   vsf_test_close
#define read                    vsf_test_read
#define write                   vsf_test_write
#define readv                   vsf_test_readv
#define writev                  vsf_test_writev
#define open                    vsf_test_open
#define fcntl                   vsf_test_fcntl
#define inet_aton               vsf_test_inet_aton
#define inet_addr               vsf_test_inet_addr
#define inet_lnaof              vsf_test_inet_lnaof
#define inet_makeaddr           vsf_test_inet_makeaddr
#define inet_netof              vsf_test_inet_netof
#define inet_ntoa               vsf_test_inet_ntoa
#define inet_network            vsf_test_inet_network
#define inet_pton               vsf_test_inet_pton
#define inet_ntop               vsf_test_inet_ntop
#define gethostbyname           vsf_test_gethostbyname
#define gethostbyaddr           vsf_test_gethostbyaddr
#define getnameinfo             vsf_test_getnameinfo
#define getaddrinfo             vsf_test_getaddrinfo
#define freeaddrinfo            vsf_test_freeaddrinfo
#define getservbyname           vsf_test_getservbyname
#define getservbyport           vsf_test_getservbyport
#define setservent              vsf_test_setservent
#define endservent              vsf_test_endservent
#define getservent              vsf_test_getservent
#define herror                  vsf_test_herror
#define hstrerror               vsf_test_hstrerror
#define gai_strerror            vsf_test_gai_strerror
#define getifaddrs              vsf_test_getifaddrs
#define freeifaddrs             vsf_test_freeifaddrs
#define if_nametoindex          vsf_test_if_nametoindex
#define if_indextoname          vsf_test_if_indextoname

typedef uint32_t mode_t;
typedef uint32_t vsf_protect_t;

#define VSF_FILE_ATTR_SOCK      (1 << 4)

struct iovec {
    void *iov_base;
    size_t iov_len;
};

struct stat {
    uint32_t st_mode;
};
#define S_IFSOCK                0140000

typedef struct vsf_linux_fd_t vsf_linux_fd_t;
typedef struct vsf_linux_fd_priv_t vsf_linux_fd_priv_t;
typedef struct vsf_linux_stream_priv_t vsf_linux_stream_priv_t;
typedef struct vsf_linux_pipe_priv_t vsf_linux_pipe_priv_t;
typedef struct vsf_queue_stream_t vsf_queue_stream_t;
typedef struct vsf_linux_process_t vsf_linux_process_t;
typedef struct vsf_linux_thread_t vsf_linux_thread_t;

typedef struct vsf_linux_trigger_t {
    int signaled;
    int status;
} vsf_linux_trigger_t;

struct vsf_linux_thread_t {
    int __h_errno;
};

struct vsf_linux_process_t {
    int pid;
};

typedef struct vsf_linux_fd_op_t {
    int priv_size;
    int (*fn_fcntl)(vsf_linux_fd_t *sfd, int cmd, uintptr_t arg);
    ssize_t (*fn_read)(vsf_linux_fd_t *sfd, void *buf, size_t count);
    ssize_t (*fn_write)(vsf_linux_fd_t *sfd, const void *buf, size_t count);
    int (*fn_close)(vsf_linux_fd_t *sfd);
    int (*fn_stat)(vsf_linux_fd_t *sfd, struct stat *buf);
} vsf_linux_fd_op_t;

struct vsf_linux_fd_priv_t {
    vsf_linux_fd_t *sfd;
    int flags;
    void *target;
    short events;
};

struct vsf_linux_stream_priv_t {
    implement(vsf_linux_fd_priv_t)
    void *stream_rx;
    void *stream_tx;
};

struct vsf_linux_pipe_priv_t {
    implement(vsf_linux_stream_priv_t)
    vsf_linux_pipe_priv_t *pipe_remote;
};

struct vsf_linux_fd_t {
    int fd;
    const vsf_linux_fd_op_t *op;
    vsf_linux_fd_priv_t *priv;
    int cur_rdflags;
    int cur_wrflags;
};

extern vsf_protect_t vsf_protect_sched(void);
extern void vsf_unprotect_sched(vsf_protect_t orig);
extern void *vsf_heap_malloc(size_t size);
extern void vsf_heap_free(void *ptr);
extern void vsf_linux_free_res(void *ptr);

extern int vsf_linux_fd_create(vsf_linux_fd_t **sfd, const vsf_linux_fd_op_t *op);
extern void vsf_linux_fd_delete(int fd);
extern vsf_linux_fd_t *vsf_linux_fd_get(int fd);
extern int vsf_linux_fd_bind_target(int fd, void *target, void *p1, void *p2);
extern void vsf_linux_fd_add_feature(int fd, int feat);
extern int vsf_linux_fs_get_target(const char *path, void **target);

extern void vsf_linux_trigger_init(vsf_linux_trigger_t *trig);
extern int vsf_linux_trigger_pend(vsf_linux_trigger_t *trig, int timeout);
extern int vsf_linux_trigger_signal(vsf_linux_trigger_t *trig, int status);

extern void vsf_linux_fd_set_events(vsf_linux_fd_priv_t *priv, short events, vsf_protect_t orig);
extern void vsf_linux_fd_set_status(vsf_linux_fd_priv_t *priv, short events, vsf_protect_t orig);
extern void vsf_linux_fd_clear_status(vsf_linux_fd_priv_t *priv, short events, vsf_protect_t orig);
extern bool vsf_linux_fd_pend_events(vsf_linux_fd_priv_t *priv, short events, vsf_linux_trigger_t *trig, vsf_protect_t orig);

extern vsf_linux_thread_t *vsf_linux_get_cur_thread(void);
extern vsf_linux_process_t *vsf_linux_get_cur_process(void);
extern vsf_linux_process_t *vsf_linux_resources_process(void);
extern void *__malloc_ex(vsf_linux_process_t *process, size_t size);
extern void __free_ex(vsf_linux_process_t *process, void *ptr);

extern int vsf_test_close(int fd);
extern ssize_t vsf_test_read(int fd, void *buf, size_t count);
extern ssize_t vsf_test_write(int fd, const void *buf, size_t count);
extern ssize_t vsf_test_readv(int fd, const struct iovec *iov, int iovcnt);
extern ssize_t vsf_test_writev(int fd, const struct iovec *iov, int iovcnt);
extern int vsf_test_open(const char *path, int flags, ...);
extern int vsf_test_fcntl(int fd, int cmd, ...);

static inline uint16_t vsf_test_htons(uint16_t v)
{
    return (uint16_t)((v << 8) | (v >> 8));
}
static inline uint16_t vsf_test_ntohs(uint16_t v)
{
    return vsf_test_htons(v);
}
static inline uint32_t vsf_test_htonl(uint32_t v)
{
    return ((v & 0x000000FFu) << 24)
         | ((v & 0x0000FF00u) << 8)
         | ((v & 0x00FF0000u) >> 8)
         | ((v & 0xFF000000u) >> 24);
}
static inline uint32_t vsf_test_ntohl(uint32_t v)
{
    return vsf_test_htonl(v);
}

#define htons   vsf_test_htons
#define ntohs   vsf_test_ntohs
#define htonl   vsf_test_htonl
#define ntohl   vsf_test_ntohl

#endif
