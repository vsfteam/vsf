/*****************************************************************************
 *   Copyright(C)2009-2026 by VSF Team                                       *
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

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal_cfg.h"

#if VSF_HAL_USE_RNG == ENABLED

#include "hal/vsf_hal.h"
#include "esp_random.h"

/*
 * Hardware Capabilities:
 * - ESP32 hardware TRNG accessed through ESP-IDF esp_fill_random() (entropy
 *   sourced from SAR ADC / RF thermal noise).
 * Implemented Scope:
 * - init, fini, capability, generate_request.
 * TODO Gaps:
 * - None (hardware TRNG fills requested buffer synchronously and invokes the
 *   completion callback).
 */

/*============================ MACROS ========================================*/

#ifndef VSF_HW_RNG_CFG_MULTI_CLASS
#define VSF_HW_RNG_CFG_MULTI_CLASS VSF_RNG_CFG_MULTI_CLASS
#endif

#define VSF_RNG_CFG_IMP_PREFIX        vsf_hw
#define VSF_RNG_CFG_IMP_UPCASE_PREFIX VSF_HW

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct VSF_MCONNECT(VSF_RNG_CFG_IMP_PREFIX, _rng_t) {
#if VSF_HW_RNG_CFG_MULTI_CLASS == ENABLED
    vsf_rng_t vsf_rng;
#endif
    bool is_initialized;
} VSF_MCONNECT(VSF_RNG_CFG_IMP_PREFIX, _rng_t);

/*============================ PROTOTYPES ====================================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

vsf_err_t VSF_MCONNECT(VSF_RNG_CFG_IMP_PREFIX, _rng_init)(VSF_MCONNECT(VSF_RNG_CFG_IMP_PREFIX, _rng_t) * rng_ptr)
{
    VSF_HAL_ASSERT(NULL != rng_ptr);
    rng_ptr->is_initialized = true;
    return VSF_ERR_NONE;
}

void VSF_MCONNECT(VSF_RNG_CFG_IMP_PREFIX, _rng_fini)(VSF_MCONNECT(VSF_RNG_CFG_IMP_PREFIX, _rng_t) * rng_ptr)
{
    VSF_HAL_ASSERT(NULL != rng_ptr);
    rng_ptr->is_initialized = false;
}

vsf_err_t VSF_MCONNECT(VSF_RNG_CFG_IMP_PREFIX,
                       _rng_generate_request)(VSF_MCONNECT(VSF_RNG_CFG_IMP_PREFIX, _rng_t) * rng_ptr, uint32_t *buffer,
                                              uint32_t num, void *param, vsf_rng_on_ready_callback_t *on_ready_cb)
{
    VSF_HAL_ASSERT(NULL != rng_ptr);
    VSF_HAL_ASSERT(NULL != buffer);
    if (num == 0u) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    if (!rng_ptr->is_initialized) {
        return VSF_ERR_NOT_READY;
    }

    esp_fill_random(buffer, (size_t)num * sizeof(uint32_t));
    if (on_ready_cb != NULL) {
        on_ready_cb(param, buffer, num);
    }
    return VSF_ERR_NONE;
}

/*============================ INCLUDES ======================================*/

// clang-format off
#define VSF_RNG_CFG_IMP_LV0(__IDX, __HAL_OP)                                    \
    VSF_MCONNECT(VSF_RNG_CFG_IMP_PREFIX, _rng_t)                                \
    VSF_MCONNECT(VSF_RNG_CFG_IMP_PREFIX, _rng, __IDX) = {                       \
        __HAL_OP};
// clang-format on

#include "hal/driver/common/rng/rng_template.inc"

#endif  // VSF_HAL_USE_RNG
/* EOF */
