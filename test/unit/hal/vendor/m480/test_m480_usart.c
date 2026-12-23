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

#include "hal/vsf_hal.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int test_disable_is_enabled(void)
{
    uint8_t tx_buf[4] = { 0x11, 0x22, 0x33, 0x44 };
    uint8_t rx_buf[4] = { 0 };

    /* Before enable: is_enabled is false, request/fifo operations reject */
    if (vsf_hw_usart_request_tx(&vsf_hw_usart0, tx_buf, sizeof(tx_buf)) != VSF_ERR_NOT_READY ||
        vsf_hw_usart_request_rx(&vsf_hw_usart0, rx_buf, sizeof(rx_buf)) != VSF_ERR_NOT_READY ||
        vsf_hw_usart_txfifo_write(&vsf_hw_usart0, tx_buf, sizeof(tx_buf)) != 0u ||
        vsf_hw_usart_rxfifo_read(&vsf_hw_usart0, rx_buf, sizeof(rx_buf)) != 0u) {
        fprintf(stderr, "FAIL m480_usart_disable_is_enabled: expected disabled initially\n");
        return 1;
    }

    /* Enable: is_enabled becomes true */
    if (vsf_hw_usart_enable(&vsf_hw_usart0) != fsm_rt_cpl ||
        vsf_hw_usart_request_tx(&vsf_hw_usart0, tx_buf, sizeof(tx_buf)) != VSF_ERR_NONE ||
        vsf_hw_usart_request_rx(&vsf_hw_usart0, rx_buf, sizeof(rx_buf)) != VSF_ERR_NONE) {
        fprintf(stderr, "FAIL m480_usart_disable_is_enabled: enable did not transition to enabled\n");
        return 1;
    }

    /* Disable: is_enabled MUST become false (previously erroneously set true) */
    if (vsf_hw_usart_disable(&vsf_hw_usart0) != fsm_rt_cpl ||
        vsf_hw_usart_request_tx(&vsf_hw_usart0, tx_buf, sizeof(tx_buf)) != VSF_ERR_NOT_READY ||
        vsf_hw_usart_request_rx(&vsf_hw_usart0, rx_buf, sizeof(rx_buf)) != VSF_ERR_NOT_READY ||
        vsf_hw_usart_txfifo_write(&vsf_hw_usart0, tx_buf, sizeof(tx_buf)) != 0u ||
        vsf_hw_usart_rxfifo_read(&vsf_hw_usart0, rx_buf, sizeof(rx_buf)) != 0u) {
        fprintf(stderr, "FAIL m480_usart_disable_is_enabled: usart remained enabled after disable\n");
        return 1;
    }

    /* Re-enable and disable again to confirm repeatable state transitions */
    if (vsf_hw_usart_enable(&vsf_hw_usart0) != fsm_rt_cpl ||
        vsf_hw_usart_request_tx(&vsf_hw_usart0, tx_buf, sizeof(tx_buf)) != VSF_ERR_NONE ||
        vsf_hw_usart_disable(&vsf_hw_usart0) != fsm_rt_cpl ||
        vsf_hw_usart_request_tx(&vsf_hw_usart0, tx_buf, sizeof(tx_buf)) != VSF_ERR_NOT_READY) {
        fprintf(stderr, "FAIL m480_usart_disable_is_enabled: re-enable/disable toggle failed\n");
        return 1;
    }

    printf("PASS m480_usart_disable_is_enabled\n");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2 || strcmp(argv[1], "disable_is_enabled") == 0) {
        return test_disable_is_enabled();
    }
    fprintf(stderr, "Unknown test: %s\n", argv[1]);
    return 2;
}
