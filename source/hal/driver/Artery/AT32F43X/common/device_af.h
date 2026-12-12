// macro name format:   VSF_HW_AF_{PERIPHERAL_NAME}_{PERIPHERAL_PIN_NAME}_P{PORT_INDEX}_{PIN_INDEX}
// Lower 8-bits is af value (GPIO_MUX_0..15), higher 8-bits is af mode.

#define VSF_HW_GPIO_AF_VALUE_BITS           8
#define VSF_HW_GPIO_AF_MODE_BITS            8

#ifdef VSF_HW_USART_MASK

#define VSF_HW_AF_MODE_USART_CK             (__VSF_HW_AF_MODE_OUTPUT_PP << 8)
#define VSF_HW_AF_MODE_USART_TX             (__VSF_HW_AF_MODE_OUTPUT_PP << 8)
#define VSF_HW_AF_MODE_USART_RX             (__VSF_HW_AF_MODE_INPUT_PU << 8)
#define VSF_HW_AF_MODE_USART_CTS            (__VSF_HW_AF_MODE_INPUT << 8)
#define VSF_HW_AF_MODE_USART_RTS            (__VSF_HW_AF_MODE_OUTPUT_PP << 8)
#define VSF_HW_AF_MODE_USART_DE             (__VSF_HW_AF_MODE_OUTPUT_PP << 8)

#if VSF_HW_USART_MASK & (1 << 1)
#   define VSF_HW_AF_USART1_CK_P0_8         7 | VSF_HW_AF_MODE_USART_CK
#   define VSF_HW_AF_USART1_TX_P0_9         7 | VSF_HW_AF_MODE_USART_TX
#   define VSF_HW_AF_USART1_RX_P0_10        7 | VSF_HW_AF_MODE_USART_RX
#   define VSF_HW_AF_USART1_CTS_P0_11       7 | VSF_HW_AF_MODE_USART_CTS
#   define VSF_HW_AF_USART1_RTS_P0_12       7 | VSF_HW_AF_MODE_USART_RTS
#   define VSF_HW_AF_USART1_TX_P0_15        7 | VSF_HW_AF_MODE_USART_TX
#   define VSF_HW_AF_USART1_RX_P1_3         7 | VSF_HW_AF_MODE_USART_RX
#   define VSF_HW_AF_USART1_TX_P1_6         7 | VSF_HW_AF_MODE_USART_TX
#   define VSF_HW_AF_USART1_RX_P1_7         7 | VSF_HW_AF_MODE_USART_RX
#endif

#if VSF_HW_USART_MASK & (1 << 2)
#   define VSF_HW_AF_USART2_CTS_P0_0        7 | VSF_HW_AF_MODE_USART_CTS
#   define VSF_HW_AF_USART2_RTS_P0_1        7 | VSF_HW_AF_MODE_USART_RTS
#   define VSF_HW_AF_USART2_TX_P0_2         7 | VSF_HW_AF_MODE_USART_TX
#   define VSF_HW_AF_USART2_RX_P0_3         7 | VSF_HW_AF_MODE_USART_RX
#   define VSF_HW_AF_USART2_CK_P0_4         7 | VSF_HW_AF_MODE_USART_CK
#   define VSF_HW_AF_USART2_TX_P3_5         7 | VSF_HW_AF_MODE_USART_TX
#   define VSF_HW_AF_USART2_RX_P3_6         7 | VSF_HW_AF_MODE_USART_RX
#endif

#if VSF_HW_USART_MASK & (1 << 3)
#   define VSF_HW_AF_USART3_TX_P1_10        7 | VSF_HW_AF_MODE_USART_TX
#   define VSF_HW_AF_USART3_RX_P1_11        7 | VSF_HW_AF_MODE_USART_RX
#   define VSF_HW_AF_USART3_CK_P1_12        7 | VSF_HW_AF_MODE_USART_CK
#   define VSF_HW_AF_USART3_CTS_P1_13       7 | VSF_HW_AF_MODE_USART_CTS
#   define VSF_HW_AF_USART3_RTS_P1_14       7 | VSF_HW_AF_MODE_USART_RTS
#   define VSF_HW_AF_USART3_TX_P2_10        7 | VSF_HW_AF_MODE_USART_TX
#   define VSF_HW_AF_USART3_RX_P2_11        7 | VSF_HW_AF_MODE_USART_RX
#   define VSF_HW_AF_USART3_TX_P3_8         7 | VSF_HW_AF_MODE_USART_TX
#   define VSF_HW_AF_USART3_RX_P3_9         7 | VSF_HW_AF_MODE_USART_RX
#endif

#if VSF_HW_USART_MASK & (1 << 4)
#   define VSF_HW_AF_USART4_TX_P0_0         8 | VSF_HW_AF_MODE_USART_TX
#   define VSF_HW_AF_USART4_RX_P0_1         8 | VSF_HW_AF_MODE_USART_RX
#   define VSF_HW_AF_USART4_TX_P2_10        8 | VSF_HW_AF_MODE_USART_TX
#   define VSF_HW_AF_USART4_RX_P2_11        8 | VSF_HW_AF_MODE_USART_RX
#   define VSF_HW_AF_USART4_TX_P4_8         8 | VSF_HW_AF_MODE_USART_TX
#   define VSF_HW_AF_USART4_RX_P4_7         8 | VSF_HW_AF_MODE_USART_RX
#endif

#if VSF_HW_USART_MASK & (1 << 5)
#   define VSF_HW_AF_USART5_TX_P2_12        8 | VSF_HW_AF_MODE_USART_TX
#   define VSF_HW_AF_USART5_RX_P3_2         8 | VSF_HW_AF_MODE_USART_RX
#   define VSF_HW_AF_USART5_TX_P4_10        8 | VSF_HW_AF_MODE_USART_TX
#   define VSF_HW_AF_USART5_RX_P4_11        8 | VSF_HW_AF_MODE_USART_RX
#endif

#if VSF_HW_USART_MASK & (1 << 6)
#   define VSF_HW_AF_USART6_TX_P0_11        8 | VSF_HW_AF_MODE_USART_TX
#   define VSF_HW_AF_USART6_RX_P0_12        8 | VSF_HW_AF_MODE_USART_RX
#   define VSF_HW_AF_USART6_TX_P2_6         8 | VSF_HW_AF_MODE_USART_TX
#   define VSF_HW_AF_USART6_RX_P2_7         8 | VSF_HW_AF_MODE_USART_RX
#   define VSF_HW_AF_USART6_TX_P6_14        8 | VSF_HW_AF_MODE_USART_TX
#   define VSF_HW_AF_USART6_RX_P6_9         8 | VSF_HW_AF_MODE_USART_RX
#endif

#if VSF_HW_USART_MASK & (1 << 7)
#   define VSF_HW_AF_USART7_TX_P4_8         8 | VSF_HW_AF_MODE_USART_TX
#   define VSF_HW_AF_USART7_RX_P4_7         8 | VSF_HW_AF_MODE_USART_RX
#   define VSF_HW_AF_USART7_TX_P5_7         8 | VSF_HW_AF_MODE_USART_TX
#   define VSF_HW_AF_USART7_RX_P5_6         8 | VSF_HW_AF_MODE_USART_RX
#endif

#if VSF_HW_USART_MASK & (1 << 8)
#   define VSF_HW_AF_USART8_TX_P4_1         8 | VSF_HW_AF_MODE_USART_TX
#   define VSF_HW_AF_USART8_RX_P4_0         8 | VSF_HW_AF_MODE_USART_RX
#endif

#endif      // VSF_HW_USART_MASK

#ifdef VSF_HW_SPI_MASK

#define VSF_HW_AF_MODE_SPI_MOSI             (__VSF_HW_AF_MODE_OUTPUT_PP << 8)
#define VSF_HW_AF_MODE_SPI_MISO             (__VSF_HW_AF_MODE_OUTPUT_PP << 8)
#define VSF_HW_AF_MODE_SPI_SCK              (__VSF_HW_AF_MODE_OUTPUT_PP << 8)
#define VSF_HW_AF_MODE_SPI_CS               (__VSF_HW_AF_MODE_OUTPUT_PP << 8)

#if VSF_HW_SPI_MASK & (1 << 1)
#   define VSF_HW_AF_SPI1_CS_P0_4           5 | VSF_HW_AF_MODE_SPI_CS
#   define VSF_HW_AF_SPI1_SCK_P0_5          5 | VSF_HW_AF_MODE_SPI_SCK
#   define VSF_HW_AF_SPI1_MISO_P0_6         5 | VSF_HW_AF_MODE_SPI_MISO
#   define VSF_HW_AF_SPI1_MOSI_P0_7         5 | VSF_HW_AF_MODE_SPI_MOSI
#   define VSF_HW_AF_SPI1_CS_P0_15          5 | VSF_HW_AF_MODE_SPI_CS
#   define VSF_HW_AF_SPI1_SCK_P1_3          5 | VSF_HW_AF_MODE_SPI_SCK
#   define VSF_HW_AF_SPI1_MISO_P1_4         5 | VSF_HW_AF_MODE_SPI_MISO
#   define VSF_HW_AF_SPI1_MOSI_P1_5         5 | VSF_HW_AF_MODE_SPI_MOSI
#endif

#if VSF_HW_SPI_MASK & (1 << 2)
#   define VSF_HW_AF_SPI2_CS_P1_9           5 | VSF_HW_AF_MODE_SPI_CS
#   define VSF_HW_AF_SPI2_SCK_P1_10         5 | VSF_HW_AF_MODE_SPI_SCK
#   define VSF_HW_AF_SPI2_CS_P1_12          5 | VSF_HW_AF_MODE_SPI_CS
#   define VSF_HW_AF_SPI2_SCK_P1_13         5 | VSF_HW_AF_MODE_SPI_SCK
#   define VSF_HW_AF_SPI2_MISO_P1_14        5 | VSF_HW_AF_MODE_SPI_MISO
#   define VSF_HW_AF_SPI2_MOSI_P1_15        5 | VSF_HW_AF_MODE_SPI_MOSI
#   define VSF_HW_AF_SPI2_MISO_P2_2         5 | VSF_HW_AF_MODE_SPI_MISO
#   define VSF_HW_AF_SPI2_MOSI_P2_3         5 | VSF_HW_AF_MODE_SPI_MOSI
#   define VSF_HW_AF_SPI2_SCK_P3_1          6 | VSF_HW_AF_MODE_SPI_SCK
#   define VSF_HW_AF_SPI2_MOSI_P3_4         6 | VSF_HW_AF_MODE_SPI_MOSI
#endif

#if VSF_HW_SPI_MASK & (1 << 3)
#   define VSF_HW_AF_SPI3_CS_P0_4           6 | VSF_HW_AF_MODE_SPI_CS
#   define VSF_HW_AF_SPI3_CS_P0_15          6 | VSF_HW_AF_MODE_SPI_CS
#   define VSF_HW_AF_SPI3_SCK_P1_3          6 | VSF_HW_AF_MODE_SPI_SCK
#   define VSF_HW_AF_SPI3_MISO_P1_4         6 | VSF_HW_AF_MODE_SPI_MISO
#   define VSF_HW_AF_SPI3_MOSI_P1_5         6 | VSF_HW_AF_MODE_SPI_MOSI
#   define VSF_HW_AF_SPI3_SCK_P2_10         6 | VSF_HW_AF_MODE_SPI_SCK
#   define VSF_HW_AF_SPI3_MISO_P2_11        6 | VSF_HW_AF_MODE_SPI_MISO
#   define VSF_HW_AF_SPI3_MOSI_P2_12        6 | VSF_HW_AF_MODE_SPI_MOSI
#endif

#if VSF_HW_SPI_MASK & (1 << 4)
#   define VSF_HW_AF_SPI4_SCK_P4_2          5 | VSF_HW_AF_MODE_SPI_SCK
#   define VSF_HW_AF_SPI4_CS_P4_4           5 | VSF_HW_AF_MODE_SPI_CS
#   define VSF_HW_AF_SPI4_MISO_P4_5         5 | VSF_HW_AF_MODE_SPI_MISO
#   define VSF_HW_AF_SPI4_MOSI_P4_6         5 | VSF_HW_AF_MODE_SPI_MOSI
#   define VSF_HW_AF_SPI4_CS_P4_11          5 | VSF_HW_AF_MODE_SPI_CS
#   define VSF_HW_AF_SPI4_SCK_P4_12         5 | VSF_HW_AF_MODE_SPI_SCK
#   define VSF_HW_AF_SPI4_MISO_P4_13        5 | VSF_HW_AF_MODE_SPI_MISO
#   define VSF_HW_AF_SPI4_MOSI_P4_14        5 | VSF_HW_AF_MODE_SPI_MOSI
#endif

#endif      // VSF_HW_SPI_MASK

#ifdef VSF_HW_I2C_MASK

#define VSF_HW_AF_MODE_I2C_SDA              (__VSF_HW_AF_MODE_OUTPUT_OD_PU << 8)
#define VSF_HW_AF_MODE_I2C_SCL              (__VSF_HW_AF_MODE_OUTPUT_OD_PU << 8)
#define VSF_HW_AF_MODE_I2C_SMBA             (__VSF_HW_AF_MODE_OUTPUT_OD_PU << 8)

#if VSF_HW_I2C_MASK & (1 << 1)
#   define VSF_HW_AF_I2C1_SCL_P1_6          4 | VSF_HW_AF_MODE_I2C_SCL
#   define VSF_HW_AF_I2C1_SDA_P1_7          4 | VSF_HW_AF_MODE_I2C_SDA
#   define VSF_HW_AF_I2C1_SCL_P1_8          4 | VSF_HW_AF_MODE_I2C_SCL
#   define VSF_HW_AF_I2C1_SDA_P1_9          4 | VSF_HW_AF_MODE_I2C_SDA
#endif

#if VSF_HW_I2C_MASK & (1 << 2)
#   define VSF_HW_AF_I2C2_SCL_P1_10         4 | VSF_HW_AF_MODE_I2C_SCL
#   define VSF_HW_AF_I2C2_SDA_P1_11         4 | VSF_HW_AF_MODE_I2C_SDA
#   define VSF_HW_AF_I2C2_SCL_P5_1          4 | VSF_HW_AF_MODE_I2C_SCL
#   define VSF_HW_AF_I2C2_SDA_P5_0          4 | VSF_HW_AF_MODE_I2C_SDA
#   define VSF_HW_AF_I2C2_SCL_P7_2          4 | VSF_HW_AF_MODE_I2C_SCL
#   define VSF_HW_AF_I2C2_SDA_P7_3          4 | VSF_HW_AF_MODE_I2C_SDA
#endif

#if VSF_HW_I2C_MASK & (1 << 3)
#   define VSF_HW_AF_I2C3_SCL_P0_8          4 | VSF_HW_AF_MODE_I2C_SCL
#   define VSF_HW_AF_I2C3_SDA_P2_9          4 | VSF_HW_AF_MODE_I2C_SDA
#   define VSF_HW_AF_I2C3_SCL_P7_0          4 | VSF_HW_AF_MODE_I2C_SCL
#   define VSF_HW_AF_I2C3_SDA_P7_1          4 | VSF_HW_AF_MODE_I2C_SDA
#endif

#endif      // VSF_HW_I2C_MASK

#ifdef VSF_HW_USB_OTG_MASK
#if VSF_HW_USB_OTG_MASK & (1 << 0)
#   define VSF_HW_AF_OTG0_SOF_P0_8          10
#   define VSF_HW_AF_OTG0_VBUS_P0_9         10
#   define VSF_HW_AF_OTG0_ID_P0_10          10
#   define VSF_HW_AF_OTG0_DM_P0_11          10
#   define VSF_HW_AF_OTG0_DP_P0_12          10
#endif
#if VSF_HW_USB_OTG_MASK & (1 << 1)
#   define VSF_HW_AF_OTG1_ID_P1_12          10
#   define VSF_HW_AF_OTG1_VBUS_P1_13        10
#   define VSF_HW_AF_OTG1_DM_P1_14          10
#   define VSF_HW_AF_OTG1_DP_P1_15          10
#endif
#endif
