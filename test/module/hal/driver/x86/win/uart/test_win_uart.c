#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hal/driver/x86/win/uart/uart.c"

void vsf_test_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "VSF_ASSERT failed: %s at %s:%d\n", expr, file, line);
    abort();
}

#define CHECK(cond)                                                             \
    do {                                                                        \
        if (!(cond)) {                                                          \
            fprintf(stderr, "CHECK failed at line %d: %s\n", __LINE__, #cond);  \
            return 1;                                                           \
        }                                                                       \
    } while (0)

static int test_str_contains_ci(void)
{
    CHECK(__vsf_hostos_usart_str_contains_ci("USB\\VID_0403&PID_6014\\FT1234AB", NULL));
    CHECK(__vsf_hostos_usart_str_contains_ci("USB\\VID_0403&PID_6014\\FT1234AB", ""));
    CHECK(!__vsf_hostos_usart_str_contains_ci(NULL, "VID_0403"));
    CHECK(__vsf_hostos_usart_str_contains_ci("USB\\VID_0403&PID_6014\\ft1234ab", "vid_0403"));
    CHECK(__vsf_hostos_usart_str_contains_ci("USB\\VID_0403&PID_6014\\ft1234ab", "FT1234AB"));
    CHECK(!__vsf_hostos_usart_str_contains_ci("USB\\VID_0403&PID_6014\\ft1234ab", "PID_6001"));

    char long_haystack[320];
    char long_needle[270];
    memset(long_haystack, 'a', sizeof(long_haystack) - 1);
    long_haystack[300] = 'Z';
    long_haystack[sizeof(long_haystack) - 1] = '\0';

    memset(long_needle, 'A', sizeof(long_needle) - 1);
    long_needle[260] = 'z';
    long_needle[sizeof(long_needle) - 1] = '\0';

    CHECK(__vsf_hostos_usart_str_contains_ci(long_haystack + 40, long_needle));
    return 0;
}

static int test_high_port_slot_binding(void)
{
    vsf_hostos_usart_t * const (*ports)[VSF_HOSTOS_USART_COUNT] = __vsf_hostos_usart_port.ports;
    for (uint_fast8_t i = 1; i < VSF_HOSTOS_USART_COUNT; i++) {
        (*ports)[i]->port_idx = 0;
    }

    vsf_usart_t *u200 = __vsf_hostos_usart_bind_port(200);
    CHECK(u200 != NULL);
    CHECK(__vsf_hostos_usart_bind_port(200) == u200);

    vsf_usart_t *u255 = __vsf_hostos_usart_bind_port(255);
    CHECK(u255 != NULL && u255 != u200);

    vsf_usart_t *u45 = __vsf_hostos_usart_bind_port(45);
    CHECK(u45 != NULL && u45 != u200 && u45 != u255);

    CHECK(__vsf_hostos_usart_bind_port(99) == NULL);

    for (uint_fast8_t i = 1; i < VSF_HOSTOS_USART_COUNT; i++) {
        (*ports)[i]->port_idx = 0;
    }
    return 0;
}

static int test_live_locate_nonexistent(void)
{
    vsf_hostos_usart_device_t dev;
    memset(&dev, 0xA5, sizeof(dev));

    vsf_hostos_usart_usb_id_t nonexist = {
        .vid = 0xFFFF,
        .pid = 0xFFFF,
        .serial = "__VSF_NONEXISTENT_USB_SERIAL__",
        .desc = "__VSF_NONEXISTENT_DESC__",
    };
    vsf_usart_t *found = vsf_hostos_usart_locate_device(&nonexist, &dev);
    CHECK(found == NULL);

    vsf_hostos_usart_device_t scanned[4] = { 0 };
    (void)vsf_hostos_usart_scan_devices(scanned, 4);
    return 0;
}

int main(void)
{
    if (test_str_contains_ci() != 0) {
        return EXIT_FAILURE;
    }
    if (test_high_port_slot_binding() != 0) {
        return EXIT_FAILURE;
    }
    if (test_live_locate_nonexistent() != 0) {
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
