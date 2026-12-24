/*****************************************************************************
 *   Copyright(C)2009-2022 by VSF Team                                       *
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
 ****************************************************************************/



#ifndef __VSF_INPUT_TOUCHSCREEN_H__
#define __VSF_INPUT_TOUCHSCREEN_H__

/*============================ INCLUDES ======================================*/
#include "../vsf_input_cfg.h"

#include "../vsf_input_get_type.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/

// cur.valu64: x[0:15], y[16:31], pressure[32:47], xy_valid[48].
// prototype: vsf_input_touchscreen_set(vk_touchscreen_evt_t *evt, uint8_t id,
//                      bool is_down, uint16_t pressure, uint16_t x, uint16_t y,
//                      bool xy_valid = true);
// pressure must be 0 for UP events(is_down == false).
#define __vsf_input_touchscreen_set6(__evt, __id, __is_down, __pressure, __x, __y) \
            __vsf_input_touchscreen_set7(                                         \
                __evt, __id, __is_down, __pressure, __x, __y, true)
#define __vsf_input_touchscreen_set7(__evt, __id, __is_down, __pressure, __x, __y, __xy_valid) \
            do {                                                                \
                (__evt)->id = ((uint32_t)(uint8_t)(__id)                        \
                    | ((uint32_t)(!!(__is_down)) << 8));                        \
                (__evt)->cur.valu64 = (uint64_t)(uint16_t)(__x)                 \
                    | ((uint64_t)(uint16_t)(__y) << 16)                         \
                    | ((uint64_t)(uint16_t)(__pressure) << 32)                  \
                    | ((uint64_t)(!!(__xy_valid)) << 48);                       \
            } while (0)
#define vsf_input_touchscreen_set(__evt, __id, __is_down, __pressure, __x, __y, ...) \
            __PLOOC_EVAL(__vsf_input_touchscreen_set,                             \
                (__evt), (__id), (__is_down), (__pressure), (__x), (__y), ##__VA_ARGS__) \
                ((__evt), (__id), (__is_down), (__pressure), (__x), (__y), ##__VA_ARGS__)

#define vsf_input_touchscreen_get_id(__evt)                                     \
            ((uint8_t)(((__evt)->id >> 0) & 0xFF))
#define vsf_input_touchscreen_is_down(__evt)                                    \
            (!!(((__evt)->id >> 8) & 0xFF))
#define vsf_input_touchscreen_get_x(__evt)                                      \
            ((uint16_t)(((__evt)->cur.valu64 >> 0) & 0xFFFF))
#define vsf_input_touchscreen_get_y(__evt)                                      \
            ((uint16_t)(((__evt)->cur.valu64 >> 16) & 0xFFFF))
#define vsf_input_touchscreen_get_pressure(__evt)                               \
            ((uint16_t)(((__evt)->cur.valu64 >> 32) & 0xFFFF))
#define vsf_input_touchscreen_is_xy_valid(__evt)                                \
            (!!(((__evt)->cur.valu64 >> 48) & 1))

/*============================ TYPES =========================================*/

enum {
    VSF_INPUT_TYPE_TOUCHSCREEN = VSF_INPUT_USER_TYPE,
};

typedef struct vk_touchscreen_info_t {
    uint16_t width;
    uint16_t height;
} vk_touchscreen_info_t;

typedef struct vk_touchscreen_evt_t {
    implement(vk_input_evt_t)
    vk_touchscreen_info_t info;
} vk_touchscreen_evt_t;

/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/

#ifdef __cplusplus
}
#endif

#endif
/* EOF */