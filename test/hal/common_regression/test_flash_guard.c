#include "hal/driver/driver.h"
#include "hal/driver/common/flash/flash_interface.h"
#include <stdio.h>

int main(void)
{
    i_flash_t iface = { 0 };
    (void)iface;
    printf("PASS flash_interface_guard (sizeof(i_flash_t)=%zu)\n", sizeof(iface));
    return 0;
}
