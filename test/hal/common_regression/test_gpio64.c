#include "hal/driver/driver.h"
#include <stdio.h>
#include <string.h>

typedef struct vsf_mock64_gpio_t {
    vsf_gpio_t use_as__vsf_gpio_t;
    vsf_gpio_pin_mask_t dir;
    vsf_gpio_pin_mask_t out;
} vsf_mock64_gpio_t;

static vsf_err_t vsf_mock64_gpio_port_config_pins(vsf_mock64_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask, vsf_gpio_cfg_t *cfg_ptr)
{
    (void)gpio_ptr; (void)pin_mask; (void)cfg_ptr;
    return VSF_ERR_NONE;
}

static void vsf_mock64_gpio_set_direction(vsf_mock64_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask, vsf_gpio_pin_mask_t direction_mask)
{
    gpio_ptr->dir = (gpio_ptr->dir & ~pin_mask) | (direction_mask & pin_mask);
}

static vsf_gpio_pin_mask_t vsf_mock64_gpio_get_direction(vsf_mock64_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    return gpio_ptr->dir & pin_mask;
}

static vsf_gpio_pin_mask_t vsf_mock64_gpio_read(vsf_mock64_gpio_t *gpio_ptr)
{
    return gpio_ptr->out;
}

static void vsf_mock64_gpio_write(vsf_mock64_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask, vsf_gpio_pin_mask_t value)
{
    gpio_ptr->out = (gpio_ptr->out & ~pin_mask) | (value & pin_mask);
}

static void vsf_mock64_gpio_toggle(vsf_mock64_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    gpio_ptr->out ^= pin_mask;
}

static vsf_err_t vsf_mock64_gpio_exti_irq_config(vsf_mock64_gpio_t *gpio_ptr, vsf_gpio_exti_irq_cfg_t *cfg_ptr)
{
    (void)gpio_ptr; (void)cfg_ptr;
    return VSF_ERR_NOT_SUPPORT;
}

static vsf_err_t vsf_mock64_gpio_exti_irq_enable(vsf_mock64_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    (void)gpio_ptr; (void)pin_mask;
    return VSF_ERR_NOT_SUPPORT;
}

static vsf_err_t vsf_mock64_gpio_exti_irq_disable(vsf_mock64_gpio_t *gpio_ptr, vsf_gpio_pin_mask_t pin_mask)
{
    (void)gpio_ptr; (void)pin_mask;
    return VSF_ERR_NOT_SUPPORT;
}

#define VSF_GPIO_CFG_IMP_PREFIX                         vsf_mock64
#define VSF_GPIO_CFG_IMP_UPCASE_PREFIX                  VSF_MOCK64
#define VSF_GPIO_CFG_REIMPLEMENT_API_SWITCH_DIRECTION   DISABLED
#define VSF_GPIO_CFG_REIMPLEMENT_API_PORTS_CONFIG_PIN   ENABLED
#define VSF_GPIO_CFG_REIMPLEMENT_API_PORTS_CONFIG_PINS  ENABLED
#define VSF_GPIO_CFG_IMP_EXTERN_OP                      DISABLED
#include "hal/driver/common/gpio/gpio_template.inc"

int main(void)
{
    if (sizeof(vsf_gpio_pin_mask_t) != sizeof(uint64_t)) {
        fprintf(stderr, "FAIL gpio_switch_dir_64bit: sizeof(pin_mask)=%zu\n", sizeof(vsf_gpio_pin_mask_t));
        return 1;
    }

    vsf_mock64_gpio_t dev;
    memset(&dev, 0, sizeof(dev));

    vsf_gpio_pin_mask_t pin40 = ((vsf_gpio_pin_mask_t)1u << 40);
    vsf_mock64_gpio_switch_direction(&dev, pin40);
    if ((dev.dir & pin40) == 0) {
        fprintf(stderr, "FAIL gpio_switch_dir_64bit: pin40 not switched to output (dir=0x%llx)\n",
                (unsigned long long)dev.dir);
        return 1;
    }

    vsf_mock64_gpio_switch_direction(&dev, pin40);
    if ((dev.dir & pin40) != 0) {
        fprintf(stderr, "FAIL gpio_switch_dir_64bit: pin40 not switched back to input (dir=0x%llx)\n",
                (unsigned long long)dev.dir);
        return 1;
    }

    printf("PASS gpio_switch_dir_64bit\n");
    return 0;
}
