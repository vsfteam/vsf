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

#include "kernel/vsf_kernel_cfg.h"

#if VSF_USE_KERNEL == ENABLED && defined(__EDA_GADGET__)

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/

VSF_CAL_SECTION(".text.vsf.kernel.__vsf_teda_cancel_timer")
extern vsf_err_t __vsf_teda_cancel_timer(vsf_teda_t *this_ptr);

/*============================ IMPLEMENTATION ================================*/

#if VSF_KERNEL_CFG_SUPPORT_SYNC == ENABLED

#if VSF_KERNEL_CFG_SUPPORT_BITMAP_EVENT == ENABLED
/*-----------------------------------------------------------------------------*
 * vsf_bmpevt_t                                                                *
 *-----------------------------------------------------------------------------*/

VSF_CAL_SECTION(".text.vsf.kernel.__vsf_eda_bmpevt_adapter_set")
static void __vsf_eda_bmpevt_adapter_set(vsf_bmpevt_adapter_t *this_ptr)
{
    VSF_KERNEL_ASSERT(this_ptr != NULL);
    vsf_eda_bmpevt_set(this_ptr->bmpevt_host, this_ptr->mask);
}

VSF_CAL_SECTION(".text.vsf.kernel.__vsf_eda_bmpevt_adapter_eda_init")
static vsf_err_t __vsf_eda_bmpevt_adapter_eda_init(vsf_bmpevt_adapter_eda_t *this_ptr)
{
    VSF_KERNEL_ASSERT(this_ptr != NULL);
    return vsf_eda_init(&this_ptr->eda);
}

VSF_CAL_SECTION(".text.vsf.kernel.__vsf_eda_bmpevt_adapter_sync_evthander")
static void __vsf_eda_bmpevt_adapter_sync_evthander(vsf_eda_t *eda, vsf_evt_t evt)
{
    VSF_KERNEL_ASSERT(eda != NULL);
    vsf_bmpevt_adapter_sync_t *adapter_sync = (vsf_bmpevt_adapter_sync_t *)
            vsf_container_of(eda, vsf_bmpevt_adapter_eda_t, eda);

    switch (evt) {
        case VSF_EVT_INIT:
            if (vsf_eda_sync_decrease(adapter_sync->sync, -1)) {
                break;
            }
        case VSF_EVT_SYNC:
            __vsf_eda_bmpevt_adapter_set((vsf_bmpevt_adapter_t *)adapter_sync);
            break;
    }
}

#if __IS_COMPILER_GCC__
#   pragma GCC diagnostic push
#   pragma GCC diagnostic ignored "-Wcast-align"
#elif   __IS_COMPILER_LLVM__ || __IS_COMPILER_ARM_COMPILER_6__
#   pragma clang diagnostic push
#   pragma clang diagnostic ignored "-Wcast-align"
#endif

VSF_CAL_SECTION(".text.vsf.kernel.__vsf_eda_bmpevt_adapter_sync_init")
static vsf_err_t __vsf_eda_bmpevt_adapter_sync_init(vsf_bmpevt_adapter_t *this_ptr)
{
    VSF_KERNEL_ASSERT(this_ptr != NULL);
    // GCC: -Wcast-align
    vsf_bmpevt_adapter_eda_t *adapter_eda = (vsf_bmpevt_adapter_eda_t *)this_ptr;

    adapter_eda->eda.fn.evthandler = __vsf_eda_bmpevt_adapter_sync_evthander;
    return __vsf_eda_bmpevt_adapter_eda_init(adapter_eda);
}

VSF_CAL_SECTION(".text.vsf.kernel.__vsf_eda_bmpevt_adapter_sync_reset")
static vsf_err_t __vsf_eda_bmpevt_adapter_sync_reset(vsf_bmpevt_adapter_t *this_ptr)
{
    // GCC: -Wcast-align
    vsf_bmpevt_adapter_sync_t *adapter_sync = (vsf_bmpevt_adapter_sync_t *)this_ptr;
    VSF_KERNEL_ASSERT(this_ptr != NULL);
    vsf_sync_t *sync = adapter_sync->sync;

    if (sync->max_union.bits.manual_rst) {
        vsf_eda_sync_force_reset(sync);
    }
    return __vsf_eda_bmpevt_adapter_eda_init((vsf_bmpevt_adapter_eda_t *)adapter_sync);
}

VSF_CAL_SECTION(".data.vsf.kernel.vsf_eda_bmpevt_adapter_sync_op")
const vsf_bmpevt_adapter_op_t vsf_eda_bmpevt_adapter_sync_op = {
    .init = __vsf_eda_bmpevt_adapter_sync_init,
    .reset = __vsf_eda_bmpevt_adapter_sync_reset,
};

VSF_CAL_SECTION(".text.vsf.kernel.__vsf_eda_bmpevt_adapter_bmpevt_evthander")
static void __vsf_eda_bmpevt_adapter_bmpevt_evthander(vsf_eda_t *eda, vsf_evt_t evt)
{
    vsf_bmpevt_adapter_bmpevt_t *adapter_bmpevt;
    VSF_KERNEL_ASSERT(eda != NULL);
    adapter_bmpevt = (vsf_bmpevt_adapter_bmpevt_t *)
            vsf_container_of(eda, vsf_bmpevt_adapter_eda_t, eda);

    switch (evt) {
        case VSF_EVT_INIT:
            if (VSF_ERR_NONE == vsf_eda_bmpevt_pend(adapter_bmpevt->bmpevt, &adapter_bmpevt->pender, -1)) {
                __vsf_eda_bmpevt_adapter_set((vsf_bmpevt_adapter_t *)adapter_bmpevt);
            }
            break;
        case VSF_EVT_SYNC_POLL:
        case VSF_EVT_SYNC_CANCEL:
            if (VSF_SYNC_GET == vsf_eda_bmpevt_poll(adapter_bmpevt->bmpevt, &adapter_bmpevt->pender, evt)) {
                __vsf_eda_bmpevt_adapter_set((vsf_bmpevt_adapter_t *)adapter_bmpevt);
            }
            break;
    }
}

VSF_CAL_SECTION(".text.vsf.kernel.__vsf_eda_bmpevt_adapter_bmpevt_init")
static vsf_err_t __vsf_eda_bmpevt_adapter_bmpevt_init(vsf_bmpevt_adapter_t *this_ptr)
{
    // GCC: -Wcast-align
    vsf_bmpevt_adapter_eda_t *adapter_eda = (vsf_bmpevt_adapter_eda_t *)this_ptr;

    VSF_KERNEL_ASSERT(this_ptr != NULL);
    adapter_eda->eda.fn.evthandler = __vsf_eda_bmpevt_adapter_bmpevt_evthander;
    return __vsf_eda_bmpevt_adapter_eda_init(adapter_eda);
}

VSF_CAL_SECTION(".text.vsf.kernel.__vsf_eda_bmpevt_adapter_bmpevt_reset")
static vsf_err_t __vsf_eda_bmpevt_adapter_bmpevt_reset(vsf_bmpevt_adapter_t *this_ptr)
{
    // GCC: -Wcast-align
    vsf_bmpevt_adapter_bmpevt_t *adapter_bmpevt = (vsf_bmpevt_adapter_bmpevt_t *)this_ptr;
    VSF_KERNEL_ASSERT(this_ptr != NULL);

    vsf_eda_bmpevt_reset(adapter_bmpevt->bmpevt, adapter_bmpevt->pender.mask);
    return __vsf_eda_bmpevt_adapter_eda_init((vsf_bmpevt_adapter_eda_t *)adapter_bmpevt);
}
#if __IS_COMPILER_GCC__
#   pragma GCC diagnostic pop
#elif   __IS_COMPILER_LLVM__ || __IS_COMPILER_ARM_COMPILER_6__
#   pragma clang diagnostic pop
#endif

VSF_CAL_SECTION(".data.vsf.kernel.vsf_eda_bmpevt_adapter_bmpevt_op")
const vsf_bmpevt_adapter_op_t vsf_eda_bmpevt_adapter_bmpevt_op = {
    .init = __vsf_eda_bmpevt_adapter_bmpevt_init,
    .reset = __vsf_eda_bmpevt_adapter_bmpevt_reset,
};

VSF_CAL_SECTION(".text.vsf.kernel.__vsf_eda_bmpevt_reset_adapters")
static void __vsf_eda_bmpevt_reset_adapters(vsf_bmpevt_t *this_ptr, uint_fast32_t mask)
{
    vsf_bmpevt_adapter_t *adapter;
    uint_fast8_t i;

    if (!mask) {
        return;
    }
    for (i = 0; i < this_ptr->state.bits.adapter_count; i++) {
        adapter = this_ptr->adapters[i];
        if ((adapter != NULL) && (mask & adapter->mask)) {
            if (adapter->op->reset != NULL) {
                adapter->op->reset(adapter);
            }
        }
    }
}

VSF_CAL_SECTION(".text.vsf.kernel.__vsf_eda_bmpevt_poll_locked")
static bool __vsf_eda_bmpevt_poll_locked(vsf_bmpevt_t *this_ptr, vsf_bmpevt_pender_t *pender, uint_fast32_t *reset_mask_ptr)
{
    uint_fast32_t cur_mask;
    bool matched = false;

    VSF_KERNEL_ASSERT((this_ptr != NULL) && (pender != NULL));

    cur_mask = this_ptr->value & pender->mask;
    if (pender->op == VSF_BMPEVT_AND) {
        if (cur_mask == pender->mask) {
            matched = true;
        }
    } else {
        if (cur_mask) {
            matched = true;
        }
    }

    if (matched) {
        uint_fast32_t reset_mask = cur_mask & this_ptr->auto_reset;
        this_ptr->value &= ~reset_mask;
        *reset_mask_ptr = reset_mask;
    } else {
        *reset_mask_ptr = 0;
    }
    return matched;
}

VSF_CAL_SECTION(".text.vsf.kernel.__vsf_eda_bmpevt_poll")
static bool __vsf_eda_bmpevt_poll(vsf_bmpevt_t *this_ptr, vsf_bmpevt_pender_t *pender)
{
    uint_fast32_t reset_mask;
    vsf_protect_t lock_status = vsf_protect_sched();
        bool matched = __vsf_eda_bmpevt_poll_locked(this_ptr, pender, &reset_mask);
    vsf_unprotect_sched(lock_status);

    if (matched) {
        __vsf_eda_bmpevt_reset_adapters(this_ptr, reset_mask);
    }
    return matched;
}

VSF_CAL_SECTION(".text.vsf.kernel.__vsf_eda_bmpevt_post_evt")
static void __vsf_eda_bmpevt_post_evt(vsf_bmpevt_t *this_ptr, vsf_dlist_node_t *node, vsf_evt_t evt)
{
    bool is_poll_event = evt == VSF_EVT_SYNC_POLL;

    if (!node) {
        poll_end:
        if (is_poll_event) {
            bool is_to_repoll;
            vsf_protect_t lock_status = vsf_protect_sched();
                is_to_repoll = this_ptr->state.bits.is_to_repoll;
                if (!is_to_repoll) {
                    this_ptr->state.bits.is_polling = false;
                    this_ptr->eda_polling = NULL;
                }
            vsf_unprotect_sched(lock_status);

            if (is_to_repoll) {
                goto repoll;
            }
        }
    } else {
        while (node != NULL) {
            if (is_poll_event && this_ptr->state.bits.is_to_repoll) {
            repoll:
                this_ptr->state.bits.is_to_repoll = false;
                __vsf_eda_bmpevt_post_evt(this_ptr, this_ptr->pending_list.head, evt);
                return;
            }

            vsf_eda_t *eda = __vsf_dlist_get_host(vsf_eda_t, pending_node, node);
            if (is_poll_event) {
                this_ptr->eda_polling = eda;
            }
            if (!vsf_eda_post_evt(eda, evt)) {
                break;
            } else {
                if (is_poll_event) {
                    this_ptr->eda_polling = NULL;
                }
                node = node->next;
            }
        }
        if (NULL == node) {
            goto poll_end;
        }
    }
}

VSF_CAL_SECTION(".text.vsf.kernel.__vsf_eda_bmpevt_cancel_start")
static void __vsf_eda_bmpevt_cancel_start(vsf_bmpevt_t *this_ptr)
{
    VSF_KERNEL_ASSERT(this_ptr != NULL);

    vsf_protect_t lock_status = vsf_protect_sched();
        this_ptr->state.bits.is_cancelling = true;
    vsf_unprotect_sched(lock_status);

    __vsf_eda_bmpevt_post_evt(this_ptr, this_ptr->pending_list.head, VSF_EVT_SYNC_CANCEL);
}

VSF_CAL_SECTION(".text.vsf.kernel.__vsf_eda_bmpevt_poll_start")
static void __vsf_eda_bmpevt_poll_start(vsf_bmpevt_t *this_ptr)
{
    bool is_polling;

    VSF_KERNEL_ASSERT(this_ptr != NULL);

    vsf_protect_t lock_status = vsf_protect_sched();
        is_polling = this_ptr->state.bits.is_polling;
        if (is_polling) {
            this_ptr->state.bits.is_to_repoll = true;
        } else {
            this_ptr->state.bits.is_polling = true;
        }
    vsf_unprotect_sched(lock_status);

    if (!is_polling) {
        __vsf_eda_bmpevt_post_evt(this_ptr, this_ptr->pending_list.head, VSF_EVT_SYNC_POLL);
    }
}

VSF_CAL_SECTION(".text.vsf.kernel.vsf_eda_bmpevt_init")
vsf_err_t vsf_eda_bmpevt_init(vsf_bmpevt_t *this_ptr, uint_fast8_t adapter_count)
{
    vsf_bmpevt_adapter_t *adapter;
    uint_fast8_t i;
    VSF_KERNEL_ASSERT(this_ptr != NULL && adapter_count <= 32);

    vsf_dlist_init(&this_ptr->pending_list);
    this_ptr->eda_polling = NULL;
    this_ptr->state.flag = 0;
    this_ptr->value = 0;
    this_ptr->cancelled_value = 0;
    this_ptr->state.bits.adapter_count = adapter_count;

    for (i = 0; i < this_ptr->state.bits.adapter_count; i++) {
        adapter = this_ptr->adapters[i];
        if (adapter != NULL) {
            adapter->bmpevt_host = this_ptr;
            if (adapter->op->init != NULL) {
                adapter->op->init(adapter);
            }
        }
    }
    return VSF_ERR_NONE;
}

VSF_CAL_SECTION(".text.vsf.kernel.vsf_eda_bmpevt_reset")
vsf_err_t vsf_eda_bmpevt_reset(vsf_bmpevt_t *this_ptr, uint_fast32_t mask)
{
    VSF_KERNEL_ASSERT(this_ptr != NULL);

    vsf_protect_t lock_status = vsf_protect_sched();
        mask &= this_ptr->value;
        this_ptr->value &= ~mask;
    vsf_unprotect_sched(lock_status);

    __vsf_eda_bmpevt_reset_adapters(this_ptr, mask);
    return VSF_ERR_NONE;
}

VSF_CAL_SECTION(".text.vsf.kernel.vsf_eda_bmpevt_cancel")
vsf_err_t vsf_eda_bmpevt_cancel(vsf_bmpevt_t *this_ptr, uint_fast32_t mask)
{
    VSF_KERNEL_ASSERT(this_ptr != NULL);

    vsf_protect_t lock_status = vsf_protect_sched();
        this_ptr->cancelled_value |= mask;
    vsf_unprotect_sched(lock_status);

    __vsf_eda_bmpevt_cancel_start(this_ptr);
    return VSF_ERR_NONE;
}

VSF_CAL_SECTION(".text.vsf.kernel.vsf_eda_bmpevt_set")
vsf_err_t vsf_eda_bmpevt_set(vsf_bmpevt_t *this_ptr, uint_fast32_t mask)
{
    VSF_KERNEL_ASSERT(this_ptr != NULL);

    vsf_protect_t lock_status = vsf_protect_sched();
        this_ptr->value |= mask;
    vsf_unprotect_sched(lock_status);

    __vsf_eda_bmpevt_poll_start(this_ptr);
    return VSF_ERR_NONE;
}

VSF_CAL_SECTION(".text.vsf.kernel.vsf_eda_bmpevt_pend")
vsf_err_t vsf_eda_bmpevt_pend(vsf_bmpevt_t *this_ptr, vsf_bmpevt_pender_t *pender, vsf_timeout_tick_t timeout)
{
    vsf_protect_t orig;
    vsf_eda_t *eda;
    uint_fast32_t reset_mask;

    VSF_KERNEL_ASSERT((this_ptr != NULL) && (pender != NULL));

    orig = vsf_protect_sched();
    if (pender->mask & this_ptr->cancelled_value) {
        vsf_unprotect_sched(orig);
        return VSF_ERR_FAIL;
    }

    if (0 == timeout) {
        bool matched = __vsf_eda_bmpevt_poll_locked(this_ptr, pender, &reset_mask);
        vsf_unprotect_sched(orig);
        if (matched) {
            __vsf_eda_bmpevt_reset_adapters(this_ptr, reset_mask);
            return VSF_ERR_NONE;
        } else {
            return VSF_ERR_NOT_READY;
        }
    }

    if (!this_ptr->state.bits.is_polling && __vsf_eda_bmpevt_poll_locked(this_ptr, pender, &reset_mask)) {
        vsf_unprotect_sched(orig);
        __vsf_eda_bmpevt_reset_adapters(this_ptr, reset_mask);
        return VSF_ERR_NONE;
    }

    eda = pender->eda_pending = vsf_eda_get_cur();
    VSF_KERNEL_ASSERT(eda != NULL);

    vsf_dlist_init_node(vsf_eda_t, pending_node, eda);
    __vsf_dlist_add_to_tail_imp(&this_ptr->pending_list, &eda->pending_node);
    __vsf_eda_sync_set_timeout(eda, timeout);
    if (this_ptr->state.bits.is_polling) {
        this_ptr->state.bits.is_to_repoll = true;
    }
    vsf_unprotect_sched(orig);

    return VSF_ERR_NOT_READY;
}

#if __IS_COMPILER_LLVM__ || __IS_COMPILER_ARM_COMPILER_6__
#   pragma clang diagnostic push
#   pragma clang diagnostic ignored "-Wcast-align"
#endif

#if __IS_COMPILER_GCC__
#   pragma GCC diagnostic push
#   pragma GCC diagnostic ignored "-Wcast-align"
#endif

VSF_CAL_SECTION(".text.vsf.kernel.vsf_eda_bmpevt_poll")
vsf_sync_reason_t vsf_eda_bmpevt_poll(  vsf_bmpevt_t *this_ptr,
                                        vsf_bmpevt_pender_t *pender,
                                        vsf_evt_t evt)
{
    vsf_sync_reason_t reason = VSF_SYNC_FAIL;
    vsf_eda_t *eda;
    vsf_dlist_node_t *next = NULL;
    bool was_polling = false;

    VSF_KERNEL_ASSERT(  (this_ptr != NULL)
                    &&  (pender != NULL)
                    &&  (pender->eda_pending == vsf_eda_get_cur()));
    eda = pender->eda_pending;

#if VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED
    if (evt == VSF_EVT_TIMER) {
        vsf_protect_t lock_status = vsf_protect_sched();
            __vsf_dlist_remove_imp(&this_ptr->pending_list, &eda->pending_node);
            if (this_ptr->eda_polling == eda) {
                this_ptr->eda_polling = NULL;
                was_polling = true;
            }
        vsf_unprotect_sched(lock_status);
        reason = VSF_SYNC_TIMEOUT;
        if (was_polling) {
            __vsf_eda_bmpevt_post_evt(this_ptr, this_ptr->pending_list.head, VSF_EVT_SYNC_POLL);
        }
    } else
#endif
    if (evt == VSF_EVT_SYNC_CANCEL) {
        vsf_protect_t lock_status = vsf_protect_sched();
            next = eda->pending_node.next;
            if (this_ptr->cancelled_value & pender->mask) {
                __vsf_dlist_remove_imp(&this_ptr->pending_list, &eda->pending_node);
                if (this_ptr->eda_polling == eda) {
                    this_ptr->eda_polling = NULL;
                    was_polling = true;
                }
                reason = VSF_SYNC_CANCEL;
            } else {
                reason = VSF_SYNC_PENDING;
            }
        vsf_unprotect_sched(lock_status);
        __vsf_eda_bmpevt_post_evt(this_ptr, next, evt);
        if (was_polling) {
            __vsf_eda_bmpevt_post_evt(this_ptr, this_ptr->pending_list.head, VSF_EVT_SYNC_POLL);
        }
    } else if (evt == VSF_EVT_SYNC_POLL) {
        if (__vsf_eda_bmpevt_poll(this_ptr, pender)) {
            vsf_protect_t lock_status = vsf_protect_sched();
                next = eda->pending_node.next;
                __vsf_dlist_remove_imp(&this_ptr->pending_list, &eda->pending_node);
                if (this_ptr->eda_polling == eda) {
                    this_ptr->eda_polling = NULL;
                }
            vsf_unprotect_sched(lock_status);
            reason = VSF_SYNC_GET;
        } else {
            vsf_protect_t lock_status = vsf_protect_sched();
                next = eda->pending_node.next;
                if (this_ptr->eda_polling == eda) {
                    this_ptr->eda_polling = NULL;
                }
            vsf_unprotect_sched(lock_status);
            reason = VSF_SYNC_PENDING;
        }
        __vsf_eda_bmpevt_post_evt(this_ptr, next, evt);
    } else {
        VSF_KERNEL_ASSERT(false);
    }
    if (reason != VSF_SYNC_PENDING) {
#if VSF_KERNEL_CFG_EDA_SUPPORT_TIMER == ENABLED
        __vsf_teda_cancel_timer((vsf_teda_t *)eda);
#endif
        eda->flag.state.is_limitted = false;
    }
    return reason;
}

#if __IS_COMPILER_LLVM__ || __IS_COMPILER_ARM_COMPILER_6__
#   pragma clang diagnostic pop
#endif

#if __IS_COMPILER_GCC__
#   pragma GCC diagnostic pop
#endif


#endif      // VSF_KERNEL_CFG_SUPPORT_BITMAP_EVENT

#endif


#endif
