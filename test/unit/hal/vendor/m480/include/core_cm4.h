#ifndef __CORE_CM4_MOCK_H__
#define __CORE_CM4_MOCK_H__

#include <stdint.h>

#ifndef __I
#   define __I      volatile const
#endif
#ifndef __O
#   define __O      volatile
#endif
#ifndef __IO
#   define __IO     volatile
#endif
#ifndef __IM
#   define __IM     volatile const
#endif
#ifndef __OM
#   define __OM     volatile
#endif
#ifndef __IOM
#   define __IOM    volatile
#endif

#endif /* __CORE_CM4_MOCK_H__ */
