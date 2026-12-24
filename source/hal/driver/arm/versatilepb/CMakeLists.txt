# CMakeLists head

vsf_add_sources(
    driver.c
    startup_versatilepb.S
)

add_subdirectory(sdio)
add_subdirectory(uart)
add_subdirectory(timer)
