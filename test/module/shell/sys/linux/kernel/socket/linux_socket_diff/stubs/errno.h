#ifndef __VSF_TEST_ERRNO_H__
#define __VSF_TEST_ERRNO_H__

extern int vsf_test_errno;
#undef errno
#define errno vsf_test_errno

#define EIO             5
#define EAGAIN          11
#define ENOMEM          12
#define ENODEV          19
#define EINVAL          22
#define ENOPROTOOPT     92
#define EAFNOSUPPORT    97
#define EADDRINUSE      98
#define EADDRNOTAVAIL   99
#define ENETRESET       102
#define ECONNABORTED    103
#define ENOBUFS         105
#define ETIMEDOUT       110
#define EINPROGRESS     115

#endif
