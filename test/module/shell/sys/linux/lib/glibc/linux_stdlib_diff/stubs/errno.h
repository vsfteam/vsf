#ifndef __VSF_GLIBC_ERRNO_H__
#define __VSF_GLIBC_ERRNO_H__

extern int vsf_u_errno;
#undef errno
#define errno vsf_u_errno

#define ENOMEM          12
#define ENOTDIR         20
#define EINVAL          22
#define ERANGE          34

#endif
