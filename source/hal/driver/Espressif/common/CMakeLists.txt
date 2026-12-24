# CMakeLists head

vsf_add_sources(
    driver.c
)

add_subdirectory_existed(gpio)
add_subdirectory_existed(exti)
add_subdirectory_existed(usart)
add_subdirectory_existed(spi)
add_subdirectory_existed(i2c)
add_subdirectory_existed(flash)
add_subdirectory_existed(timer)
add_subdirectory_existed(pwm)
add_subdirectory_existed(wdt)
add_subdirectory_existed(rtc)
add_subdirectory_existed(adc)
add_subdirectory_existed(dac)
add_subdirectory_existed(rng)
add_subdirectory_existed(usb)
add_subdirectory_existed(wifi)
