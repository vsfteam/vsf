#ifndef __ACSL_ERRNO_H__
#define __ACSL_ERRNO_H__

enum {
    EAGAIN    = 11,
    ETIMEDOUT = 110
};

extern int acsl_errno;
#define errno acsl_errno

#endif
