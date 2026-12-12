#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <assert.h>

#define VSF_ASSERT(__EXPR)              assert(__EXPR)
#define VSF_USE_KERNEL                  DISABLED
#define VSF_USE_HAL                     DISABLED
#define VSF_USE_OSA_SERVICE             DISABLED
#define VSF_USE_SIMPLE_STREAM           DISABLED
#define VSF_USE_TRACE                   DISABLED
#define VSF_USE_TEST                    ENABLED
#define VSF_TEST_CFG_SPEC_RUNNER        ENABLED
#define VSF_TEST_CFG_SPEC_SEQ           ENABLED
#define VSF_TEST_CFG_EMIT_MARKERS       DISABLED

#endif
