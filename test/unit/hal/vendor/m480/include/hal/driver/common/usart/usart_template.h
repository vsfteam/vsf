#ifndef VSF_USART_NO_PARITY
#   define VSF_USART_NO_PARITY                      USART_NONE_PARITY
#endif
#ifndef VSF_USART_FORCE_0_PARITY
#   define VSF_USART_FORCE_0_PARITY                 0
#endif
#ifndef VSF_USART_FORCE_1_PARITY
#   define VSF_USART_FORCE_1_PARITY                 0
#endif
#ifndef VSF_USART_0_5_STOPBIT
#   define VSF_USART_0_5_STOPBIT                    0
#endif
#ifndef VSF_USART_9_BIT_LENGTH
#   define VSF_USART_9_BIT_LENGTH                   4
#endif
#ifndef VSF_USART_10_BIT_LENGTH
#   define VSF_USART_10_BIT_LENGTH                  5
#endif
#ifndef VSF_USART_TX_FIFO_THRESHOLD_EMPTY
#   define VSF_USART_TX_FIFO_THRESHOLD_EMPTY        0
#endif
#ifndef VSF_USART_TX_FIFO_THRESHOLD_HALF_EMPTY
#   define VSF_USART_TX_FIFO_THRESHOLD_HALF_EMPTY   0
#endif
#ifndef VSF_USART_TX_FIFO_THRESHOLD_NOT_FULL
#   define VSF_USART_TX_FIFO_THRESHOLD_NOT_FULL     0
#endif
#ifndef VSF_USART_RX_FIFO_THRESHOLD_NOT_EMPTY
#   define VSF_USART_RX_FIFO_THRESHOLD_NOT_EMPTY    0
#endif
#ifndef VSF_USART_RX_FIFO_THRESHOLD_HALF_FULL
#   define VSF_USART_RX_FIFO_THRESHOLD_HALF_FULL    0
#endif
#ifndef VSF_USART_RX_FIFO_THRESHOLD_FULL
#   define VSF_USART_RX_FIFO_THRESHOLD_FULL         0
#endif
#ifndef VSF_USART_NO_HWCONTROL
#   define VSF_USART_NO_HWCONTROL                   0
#endif
#ifndef VSF_USART_RTS_HWCONTROL
#   define VSF_USART_RTS_HWCONTROL                  0
#endif
#ifndef VSF_USART_CTS_HWCONTROL
#   define VSF_USART_CTS_HWCONTROL                  0
#endif
#ifndef VSF_USART_RTS_CTS_HWCONTROL
#   define VSF_USART_RTS_CTS_HWCONTROL              0
#endif
#ifndef VSF_USART_TX_ENABLE
#   define VSF_USART_TX_ENABLE                      0
#endif
#ifndef VSF_USART_TX_DISABLE
#   define VSF_USART_TX_DISABLE                     0
#endif
#ifndef VSF_USART_RX_ENABLE
#   define VSF_USART_RX_ENABLE                      0
#endif
#ifndef VSF_USART_RX_DISABLE
#   define VSF_USART_RX_DISABLE                     0
#endif
#ifndef VSF_USART_SYNC_CLOCK_ENABLE
#   define VSF_USART_SYNC_CLOCK_ENABLE              0
#endif
#ifndef VSF_USART_SYNC_CLOCK_DISABLE
#   define VSF_USART_SYNC_CLOCK_DISABLE             0
#endif
#ifndef VSF_USART_HALF_DUPLEX_DISABLE
#   define VSF_USART_HALF_DUPLEX_DISABLE            0
#endif
#ifndef VSF_USART_HALF_DUPLEX_ENABLE
#   define VSF_USART_HALF_DUPLEX_ENABLE             0
#endif
#ifndef VSF_USART_IRQ_MASK_FRAME_ERR
#   define VSF_USART_IRQ_MASK_FRAME_ERR             0
#endif
#ifndef VSF_USART_IRQ_MASK_PARITY_ERR
#   define VSF_USART_IRQ_MASK_PARITY_ERR            0
#endif
#ifndef VSF_USART_IRQ_MASK_BREAK_ERR
#   define VSF_USART_IRQ_MASK_BREAK_ERR             0
#endif
#ifndef VSF_USART_IRQ_MASK_RX_OVERFLOW_ERR
#   define VSF_USART_IRQ_MASK_RX_OVERFLOW_ERR       0
#endif
#ifndef VSF_USART_IRQ_MASK_CTS
#   define VSF_USART_IRQ_MASK_CTS                   0
#endif
#ifndef VSF_USART_IRQ_MASK_RX_TIMEOUT
#   define VSF_USART_IRQ_MASK_RX_TIMEOUT            VSF_USART_IRQ_MASK_RX_TIMEOUT
#endif
#ifndef VSF_USART_IRQ_ALL_BITS_MASK
#   define VSF_USART_IRQ_ALL_BITS_MASK              VSF_USART_IRQ_ALL_BITS_MASK
#endif

#include "hal/driver/common/template/vsf_template_usart.h"
#include VSF_REAL_USART_TEMPLATE_H
