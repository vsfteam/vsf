# CMakeLists head

if(VSF_USE_STHAL)
    target_include_directories(${VSF_TARGET_NAME} PUBLIC
        ${CMAKE_CURRENT_LIST_DIR}
    )
    vsf_add_sources(
        sthal.c
        sthal_adc.c
        sthal_dma.c
        sthal_exti.c
        sthal_flash.c
        sthal_gpio.c
        sthal_i2c.c
        sthal_irda.c
        sthal_qspi.c
        sthal_rtc.c
        sthal_smartcard.c
        sthal_spi.c
        sthal_system.c
        sthal_tim.c
        sthal_uart.c
        sthal_uart_internal.c
        sthal_usart.c
        sthal_wwdg.c
    )
endif()
