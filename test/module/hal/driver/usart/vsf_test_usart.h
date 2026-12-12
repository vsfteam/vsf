/*****************************************************************************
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

#ifndef __VSF_TEST_USART_H__
#define __VSF_TEST_USART_H__

/*============================ INCLUDES ======================================*/

#   include "vsf.h"
#   include "component/test/vsf_test/vsf_test.h"

#if     defined(__VSF_TEST_USART_CLASS_IMPLEMENT)
#   undef __VSF_TEST_USART_CLASS_IMPLEMENT
#   define __VSF_CLASS_IMPLEMENT__
#endif

#   include "utilities/ooc_class.h"

#ifdef __cplusplus
extern "C" {
#endif

#include "test_params_generated.h"

/*============================ MACROS ========================================*/

//! \brief 最大支持的用例数量
#define VSF_TEST_USART_CASE_MAX_COUNT   16

//! \brief 编译开关：TX FIFO threshold IRQ + ISR refill (gap-fill PRD)
#ifndef VSF_TEST_USART_TX_FIFO_IRQ_ENABLE
#   define VSF_TEST_USART_TX_FIFO_IRQ_ENABLE      DISABLED
#endif

//! \brief 编译开关：fifo2req_usart adapter request_tx + TX_CPL IRQ (gap-fill PRD)
#ifndef VSF_TEST_USART_REQUEST_TX_IRQ_ENABLE
#   define VSF_TEST_USART_REQUEST_TX_IRQ_ENABLE   DISABLED
#endif

#ifndef VSF_TEST_USART_ENABLE
#   define VSF_TEST_USART_ENABLE    ENABLED
#endif

#include "vsf_test_usart_request_tx_irq.h"
#include "vsf_test_usart_tx_fifo_irq.h"

typedef union {
#if VSF_TEST_USART_REQUEST_TX_IRQ_ENABLE == ENABLED
    vsf_test_usart_request_tx_irq_data_t usart_request_tx_irq;
#endif
#if VSF_TEST_USART_TX_FIFO_IRQ_ENABLE == ENABLED
    vsf_test_usart_tx_fifo_irq_data_t usart_tx_fifo_irq;
#endif
} vsf_test_usart_data_t;
#ifdef __cplusplus
}
#endif
#endif /* __VSF_TEST_USART_H__ */
/* EOF */