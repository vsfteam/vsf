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

/*============================ INCLUDES ======================================*/

#define __VSF_RNG_MULTIPLEX_CLASS_IMPLEMENT
#include "hal/vsf_hal_cfg.h"

#if (VSF_HAL_USE_RNG == ENABLED) && (VSF_HAL_USE_MULTIPLEX_RNG == ENABLED)

#include "hal/driver/driver.h"

/*============================ MACROS ========================================*/

#ifdef VSF_MULTIPLEXER_RNG_CFG_CALL_PREFIX
#   undef VSF_RNG_CFG_PREFIX
#   define VSF_RNG_CFG_PREFIX                   VSF_MULTIPLEXER_RNG_CFG_CALL_PREFIX
#endif

#ifndef VSF_MULTIPLEX_RNG_PROTECT_LEVEL
#   define VSF_MULTIPLEX_RNG_PROTECT_LEVEL      interrupt
#endif

#define VSF_RNG_CFG_IMP_EXTERN_OP               ENABLED

#define vsf_multiplex_rng_protect               vsf_protect(VSF_MULTIPLEX_RNG_PROTECT_LEVEL)
#define vsf_multiplex_rng_unprotect             vsf_unprotect(VSF_MULTIPLEX_RNG_PROTECT_LEVEL)

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/

static void __rng_on_ready_handler(void *param, uint32_t *buffer, uint32_t num);

/*============================ IMPLEMENTATION ================================*/

static void __m_rng_queue_remove(vsf_slist_queue_t *queue_ptr, vsf_multiplex_rng_t *target)
{
    vsf_multiplex_rng_t *prev = NULL;
    vsf_multiplex_rng_t *cur = (vsf_multiplex_rng_t *)queue_ptr->head.next;
    while (cur != NULL) {
        if (cur == target) {
            if (prev != NULL) {
                prev->slist_node.next = cur->slist_node.next;
            } else {
                queue_ptr->head.next = cur->slist_node.next;
            }
            if ((vsf_multiplex_rng_t *)queue_ptr->tail.next == cur) {
                queue_ptr->tail.next = (vsf_slist_node_t *)prev;
            }
            cur->slist_node.next = NULL;
            return;
        }
        prev = cur;
        cur = (vsf_multiplex_rng_t *)cur->slist_node.next;
    }
}

static vsf_err_t __m_rng_start_request(vsf_multiplexer_rng_t *multiplexer, uint32_t *buffer, uint32_t num)
{
    VSF_HAL_ASSERT(NULL != multiplexer);

    return vsf_rng_generate_request(multiplexer->rng_ptr,
                                    buffer,
                                    num,
                                    multiplexer,
                                    __rng_on_ready_handler);
}

static vsf_err_t __m_rng_start_or_drain(vsf_multiplexer_rng_t *multiplexer,
                                        vsf_multiplex_rng_t *cur_m_rng,
                                        uint32_t *cur_buf, uint32_t cur_num)
{
    vsf_err_t first_err = __m_rng_start_request(multiplexer, cur_buf, cur_num);
    vsf_err_t err = first_err;

    while (err != VSF_ERR_NONE) {
        vsf_multiplex_rng_t *next_m_rng = NULL;
        vsf_protect_t state = vsf_multiplex_rng_protect();
            if ((multiplexer->req_m_rng == cur_m_rng) || (multiplexer->req_m_rng == NULL)) {
                vsf_slist_queue_dequeue(vsf_multiplex_rng_t, slist_node,
                                        &multiplexer->waiting_queue, next_m_rng);
                multiplexer->req_m_rng = next_m_rng;
                multiplexer->is_busy = (next_m_rng != NULL);
                if (next_m_rng != NULL) {
                    cur_buf = next_m_rng->request.buffer;
                    cur_num = next_m_rng->request.num;
                }
            }
        vsf_multiplex_rng_unprotect(state);

        if (next_m_rng == NULL) {
            break;
        }
        cur_m_rng = next_m_rng;
        err = __m_rng_start_request(multiplexer, cur_buf, cur_num);
    }

    return first_err;
}

static void __rng_on_ready_handler(void *param, uint32_t *buffer, uint32_t num)
{
    vsf_multiplexer_rng_t * const multiplexer = (vsf_multiplexer_rng_t *)param;
    VSF_HAL_ASSERT(NULL != multiplexer);

    vsf_rng_on_ready_callback_t *user_cb = NULL;
    void *user_param = NULL;
    vsf_multiplex_rng_t *next_m_rng = NULL;
    uint32_t *next_buf = NULL;
    uint32_t next_num = 0;

    vsf_protect_t state = vsf_multiplex_rng_protect();
        vsf_multiplex_rng_t *m_rng_ptr = multiplexer->req_m_rng;
        if (m_rng_ptr != NULL) {
            user_cb = m_rng_ptr->request.on_ready_cb;
            user_param = m_rng_ptr->request.param;
        }
        vsf_slist_queue_dequeue(vsf_multiplex_rng_t, slist_node,
                                &multiplexer->waiting_queue, next_m_rng);
        multiplexer->req_m_rng = next_m_rng;
        multiplexer->is_busy = (next_m_rng != NULL);
        if (next_m_rng != NULL) {
            next_buf = next_m_rng->request.buffer;
            next_num = next_m_rng->request.num;
        }
    vsf_multiplex_rng_unprotect(state);

    if (next_m_rng != NULL) {
        (void)__m_rng_start_or_drain(multiplexer, next_m_rng, next_buf, next_num);
    }

    if (user_cb != NULL) {
        user_cb(user_param, buffer, num);
    }
}

vsf_err_t vsf_multiplex_rng_init(vsf_multiplex_rng_t *m_rng_ptr)
{
    VSF_HAL_ASSERT(NULL != m_rng_ptr);
    vsf_multiplexer_rng_t * const multiplexer = m_rng_ptr->multiplexer;
    VSF_HAL_ASSERT(NULL != multiplexer);

    vsf_err_t result = VSF_ERR_NONE;
    bool need = false;
    vsf_protect_t state = vsf_multiplex_rng_protect();
        if (multiplexer->init_mask == 0) {                      // first init
            vsf_slist_queue_init(&multiplexer->waiting_queue);
            multiplexer->req_m_rng = NULL;
            multiplexer->is_busy = false;
            need = true;
        }

        // Allocate a free id for the new instance.
        int_fast8_t id = vsf_ffz32(multiplexer->init_mask);
        if (id < 0) {
            vsf_multiplex_rng_unprotect(state);
            return VSF_ERR_NOT_ENOUGH_RESOURCES;
        }

        multiplexer->init_mask |= (vsf_rng_multiplex_mask_t)(1u << id);
        m_rng_ptr->id = (uint8_t)id;
    vsf_multiplex_rng_unprotect(state);

    if (need) {
        result = vsf_rng_init(multiplexer->rng_ptr);
        if (result != VSF_ERR_NONE) {
            state = vsf_multiplex_rng_protect();
                multiplexer->init_mask &= ~(1u << id);
            vsf_multiplex_rng_unprotect(state);
        }
    }

    return result;
}

void vsf_multiplex_rng_fini(vsf_multiplex_rng_t *m_rng_ptr)
{
    VSF_HAL_ASSERT(NULL != m_rng_ptr);
    vsf_multiplexer_rng_t * const multiplexer = m_rng_ptr->multiplexer;
    VSF_HAL_ASSERT(NULL != multiplexer);
    VSF_HAL_ASSERT(multiplexer->init_mask & (1u << m_rng_ptr->id));

    bool need = false;
    vsf_protect_t state = vsf_multiplex_rng_protect();
        __m_rng_queue_remove(&multiplexer->waiting_queue, m_rng_ptr);
        if (multiplexer->req_m_rng == m_rng_ptr) {
            multiplexer->req_m_rng = NULL;
        }
        multiplexer->init_mask &= (vsf_rng_multiplex_mask_t)~(1u << m_rng_ptr->id);
        need = (multiplexer->init_mask == 0);
        if (need) {
            multiplexer->is_busy = false;
        }
    vsf_multiplex_rng_unprotect(state);

    if (need) {
        vsf_rng_fini(multiplexer->rng_ptr);
    }
}

vsf_rng_capability_t vsf_multiplex_rng_capability(vsf_multiplex_rng_t *m_rng_ptr)
{
    VSF_HAL_ASSERT(NULL != m_rng_ptr);
    vsf_multiplexer_rng_t * const multiplexer = m_rng_ptr->multiplexer;
    VSF_HAL_ASSERT(NULL != multiplexer);

    return vsf_rng_capability(multiplexer->rng_ptr);
}

vsf_err_t vsf_multiplex_rng_generate_request(vsf_multiplex_rng_t *m_rng_ptr,
                                             uint32_t *buffer, uint32_t num,
                                             void *param,
                                             vsf_rng_on_ready_callback_t *on_ready_cb)
{
    VSF_HAL_ASSERT(NULL != m_rng_ptr);
    vsf_multiplexer_rng_t * const multiplexer = m_rng_ptr->multiplexer;
    VSF_HAL_ASSERT(NULL != multiplexer);
    VSF_HAL_ASSERT(multiplexer->init_mask & (1u << m_rng_ptr->id));

    bool need_start = false;
    vsf_protect_t state = vsf_multiplex_rng_protect();
        if ((multiplexer->req_m_rng == m_rng_ptr)
         || vsf_slist_queue_is_in(vsf_multiplex_rng_t, slist_node,
                                  &multiplexer->waiting_queue, m_rng_ptr)) {
            vsf_multiplex_rng_unprotect(state);
            VSF_HAL_ASSERT(0);
            return VSF_ERR_FAIL;
        }

        m_rng_ptr->request.buffer = buffer;
        m_rng_ptr->request.num = num;
        m_rng_ptr->request.param = param;
        m_rng_ptr->request.on_ready_cb = on_ready_cb;

        if (!multiplexer->is_busy) {
            multiplexer->req_m_rng = m_rng_ptr;
            multiplexer->is_busy = true;
            need_start = true;
        } else {
            vsf_slist_queue_enqueue(vsf_multiplex_rng_t, slist_node,
                                    &multiplexer->waiting_queue, m_rng_ptr);
        }
    vsf_multiplex_rng_unprotect(state);

    if (need_start) {
        return __m_rng_start_or_drain(multiplexer, m_rng_ptr, buffer, num);
    }

    return VSF_ERR_NONE;
}

vsf_err_t vsf_multiplex_rng_ctrl(vsf_multiplex_rng_t *m_rng_ptr, vsf_rng_ctrl_t ctrl, void *param)
{
    VSF_HAL_ASSERT(NULL != m_rng_ptr);
    vsf_multiplexer_rng_t * const multiplexer = m_rng_ptr->multiplexer;
    VSF_HAL_ASSERT(NULL != multiplexer);

    return vsf_rng_ctrl(multiplexer->rng_ptr, ctrl, param);
}

/*============================ GLOBAL VARIABLES ==============================*/

#define VSF_RNG_CFG_REIMPLEMENT_API_CAPABILITY          ENABLED
#define VSF_RNG_CFG_REIMPLEMENT_API_CTRL                ENABLED
#define VSF_RNG_CFG_IMP_PREFIX                          vsf_multiplex
#define VSF_RNG_CFG_IMP_UPCASE_PREFIX                   VSF_MULTIPLEX
#define VSF_RNG_CFG_IMP_EXTERN_OP                       ENABLED
#include "hal/driver/common/rng/rng_template.inc"

#endif // VSF_HAL_USE_RNG && VSF_HAL_USE_MULTIPLEX_RNG
