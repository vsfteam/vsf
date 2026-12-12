/******************************************************************************
 *   Copyright(C)2009-2024 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
 *  You may obtain a copy of the License at                                  *
 *                                                                           *
 *     http://www.apache.org/licenses/LICENSE-2.0                            *
 *                                                                           *
 *  Unless required by applicable law or agreed to in writing, software      *
 *  distributed under the License is distributed on an "AS IS" BASIS,        *
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. *
 *  See the License for the specific language governing permissions and      *
 *  limitations under the License.                                           *
 *                                                                           *
 *****************************************************************************/

#ifndef __VSF_TEST_GPIO_H__
#define __VSF_TEST_GPIO_H__

/*============================ INCLUDES ======================================*/

#include "vsf.h"
#include "component/test/vsf_test/vsf_test.h"

#ifdef __cplusplus
extern "C" {
#endif

#include "test_params_generated.h"

/*============================ MACROS ========================================*/

#define VSF_TEST_GPIO_CASE_MAX_COUNT    16

/* Phase-3 API check (usart-gpio-coverage-gaps PRD): capability() must
 * report a non-empty pin set. Catches drivers that link but never wired
 * up the capability struct. */
#define VSF_TEST_GPIO_ASSERT_CAPABILITY(__gpio)                          \
    do {                                                                 \
        vsf_gpio_capability_t __cap = vsf_gpio_capability(__gpio);       \
        VSF_TEST_ASSERT(__cap.pin_count > 0);                            \
        VSF_TEST_ASSERT(__cap.pin_mask  != 0);                           \
    } while (0)

#ifndef VSF_TEST_GPIO_ENABLE
#   define VSF_TEST_GPIO_ENABLE    ENABLED
#endif

typedef union {
    uint8_t dummy;
} vsf_test_gpio_data_t;
#ifdef __cplusplus
}
#endif
#endif  /* __VSF_TEST_GPIO_H__ */
/* EOF */