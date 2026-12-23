#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>

#define VSF_ASSERT(__EXPR)                      assert(__EXPR)

#define VSF_USE_KERNEL                          DISABLED
#define VSF_USE_HEAP                            DISABLED
#define VSF_USE_DYNARR                          DISABLED
#define VSF_USE_POOL                            DISABLED
#define VSF_USE_TRACE                           DISABLED
#define VSF_USE_SIMPLE_STREAM                   DISABLED
#define VSF_USE_SIMPLE_SPRINTF                  DISABLED
#define VSF_USE_JSON                            ENABLED

#endif
