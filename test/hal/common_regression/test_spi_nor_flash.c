#include "hal/driver/driver.h"
#include "hal/driver/common/flash/spi_nor_flash.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "%d: %s\n", __LINE__, #expr); exit(1); } } while (0)

static vsf_spi_isr_t spi_isr;
static vsf_spi_irq_mask_t spi_irqs;
static vsf_callback_timer_t *pending_timer;
static vsf_flash_t *const flash = &vsf_spi_nor_flash0.vsf_flash;
static vsf_flash_irq_mask_t last_event, chained_event;
static unsigned int events, requests;
static bool pending, selected, reject, chain, disable_in_callback;
static uint8_t *rx;
static uint_fast32_t length;
static uint8_t byte;
static uint8_t command[4];
static fsm_rt_t enable_result = fsm_rt_cpl;
static fsm_rt_t disable_result = fsm_rt_cpl;

void vsf_callback_timer_init(vsf_callback_timer_t *timer)
{
    CHECK(!pending_timer);
}

vsf_err_t vsf_callback_timer_add(vsf_callback_timer_t *timer, vsf_systimer_tick_t ticks)
{
    CHECK(!pending_timer && ticks);
    pending_timer = timer;
    return VSF_ERR_NONE;
}

#if VSF_CALLBACK_TIMER_CFG_SUPPORT_ISR == ENABLED
vsf_err_t vsf_callback_timer_add_isr(vsf_callback_timer_t *timer, vsf_systimer_tick_t ticks)
{
    return vsf_callback_timer_add(timer, ticks);
}
#endif

vsf_err_t vsf_callback_timer_remove(vsf_callback_timer_t *timer)
{
    if (pending_timer == timer) {
        pending_timer = NULL;
    }
    return VSF_ERR_NONE;
}

vsf_systimer_tick_t vsf_systimer_get_tick(void)
{
    return 1;
}

vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t ms)
{
    return ms;
}

vsf_systimer_tick_t vsf_systimer_tick_to_ms(vsf_systimer_tick_t tick)
{
    return tick;
}

static vsf_err_t spi_init(vsf_spi_t *spi, vsf_spi_cfg_t *cfg)
{
    spi_isr = cfg->isr;
    return VSF_ERR_NONE;
}

static void spi_fini(vsf_spi_t *spi)
{
    CHECK(!pending);
}

static fsm_rt_t spi_enable(vsf_spi_t *spi)
{
    return enable_result;
}

static fsm_rt_t spi_disable(vsf_spi_t *spi)
{
    CHECK(!pending);
    return disable_result;
}

static void irq_enable(vsf_spi_t *spi, vsf_spi_irq_mask_t mask)
{
    spi_irqs |= mask;
}

static void irq_disable(vsf_spi_t *spi, vsf_spi_irq_mask_t mask)
{
    spi_irqs &= ~mask;
}

static vsf_err_t transfer(vsf_spi_t *spi, void *tx, void *in, uint_fast32_t count)
{
    CHECK(selected && !pending);
    requests++;
    if (reject) {
        reject = false;
        return VSF_ERR_NOT_READY;
    }
    if (tx && count == sizeof(command)) {
        memcpy(command, tx, sizeof(command));
    }
    pending = true;
    rx = in;
    length = count;
    return VSF_ERR_NONE;
}

static const vsf_spi_op_t spi_op = {
    .init = spi_init, .fini = spi_fini, .enable = spi_enable, .disable = spi_disable,
    .irq_enable = irq_enable, .irq_disable = irq_disable, .request_transfer = transfer,
};
static vsf_spi_t spi = { .op = &spi_op };

static void direction(vsf_gpio_t *gpio, vsf_gpio_pin_mask_t mask, vsf_gpio_pin_mask_t out)
{
    CHECK(mask == out);
}

static void cs_high(vsf_gpio_t *gpio, vsf_gpio_pin_mask_t mask)
{
    selected = false;
}

static void cs_low(vsf_gpio_t *gpio, vsf_gpio_pin_mask_t mask)
{
    CHECK(!selected);
    selected = true;
}

static const vsf_gpio_op_t gpio_op = { .set_direction = direction, .set = cs_high, .clear = cs_low };
static vsf_gpio_t gpio = { .op = &gpio_op };

static void reply(uint8_t value)
{
    CHECK(pending && (spi_irqs & VSF_SPI_IRQ_MASK_CPL));
    if (rx) {
        memset(rx, value, length);
    }
    pending = false;
    spi_isr.handler_fn(spi_isr.target_ptr, &spi, VSF_SPI_IRQ_MASK_CPL);
}

static void drain(void)
{
    for (unsigned int i = 0; pending && i < 16; i++) {
        reply(0);
    }
    CHECK(!pending && !selected);
}

static void flash_irq(void *target, vsf_flash_t *dev, vsf_flash_irq_mask_t event)
{
    CHECK(dev == flash);
    last_event = event;
    events++;
    if (disable_in_callback) {
        CHECK(vsf_flash_disable(dev) == fsm_rt_on_going);
    }
    if (chain) {
        chained_event = event;
        chain = false;
        CHECK(!vsf_flash_status(dev).is_busy);
        CHECK(vsf_flash_read_multi_sector(dev, 0, &byte, 1) == VSF_ERR_NONE);
    }
}

static vsf_err_t init(vsf_flash_size_t capacity)
{
    vsf_flash_cfg_t cfg = { .isr = { .handler_fn = flash_irq } };
    vsf_spi_nor_flash0.spi = &spi;
    vsf_spi_nor_flash0.cs_port = &gpio;
    vsf_spi_nor_flash0.cs_pin_mask = 1;
    vsf_spi_nor_flash0.capacity = capacity;
    vsf_spi_nor_flash0.page_size = 256;
    vsf_spi_nor_flash0.sector_size = 4096;
    return vsf_flash_init(flash, &cfg);
}

static void setup(void)
{
    CHECK(init(8192) == VSF_ERR_NONE);
    CHECK(vsf_flash_enable(flash) == fsm_rt_cpl);
    vsf_flash_irq_enable(flash, VSF_FLASH_IRQ_ALL_BITS_MASK);
}

static void test_disable(void)
{
    uint8_t pages[512] = { 0 };
    CHECK(vsf_flash_read_multi_sector(flash, 0, &byte, 1) == VSF_ERR_NONE);
    reply(0);
    CHECK(vsf_flash_disable(flash) == fsm_rt_on_going);
    reply(3);
    CHECK(!events && !selected);
    disable_result = fsm_rt_on_going;
    CHECK(vsf_flash_disable(flash) == fsm_rt_on_going);
    disable_result = fsm_rt_cpl;
    CHECK(vsf_flash_disable(flash) == fsm_rt_cpl);
    CHECK(vsf_flash_read_multi_sector(flash, 0, &byte, 1) == VSF_ERR_NOT_READY);
    CHECK(vsf_flash_enable(flash) == fsm_rt_cpl);
    CHECK(vsf_flash_write_multi_sector(flash, 0, pages, sizeof(pages)) == VSF_ERR_NONE);
    reply(0);
    reply(0);
    reply(0);
    reply(0);
    reply(1);
    CHECK(pending_timer && !pending);
    CHECK(vsf_flash_disable(flash) == fsm_rt_on_going);
    vsf_callback_timer_t *timer = pending_timer;
    pending_timer = NULL;
    timer->on_timer(timer);
    reply(0);
    reply(0);
    CHECK(!events && !pending && !pending_timer && !selected);
    CHECK(vsf_flash_disable(flash) == fsm_rt_cpl);

    CHECK(vsf_flash_enable(flash) == fsm_rt_cpl);
    disable_in_callback = true;
    CHECK(vsf_flash_read_multi_sector(flash, 0, &byte, 1) == VSF_ERR_NONE);
    drain();
    CHECK(events == 1 && vsf_flash_disable(flash) == fsm_rt_cpl);
}

static void test_range(void)
{
    vsf_flash_size_t offset = (vsf_flash_size_t)-4096;
    unsigned int before = requests;
    CHECK(vsf_flash_read_multi_sector(flash, offset, &byte, 4096) == VSF_ERR_INVALID_RANGE);
    CHECK(vsf_flash_write_multi_sector(flash, offset, &byte, 4096) == VSF_ERR_INVALID_RANGE);
    CHECK(vsf_flash_erase_multi_sector(flash, offset, 4096) == VSF_ERR_INVALID_RANGE);
    CHECK(vsf_flash_read_multi_sector(flash, 8191, &byte, 2) == VSF_ERR_INVALID_RANGE);
    CHECK(before == requests);
    CHECK(vsf_flash_read_multi_sector(flash, 8191, &byte, 1) == VSF_ERR_NONE);
    drain();
}

static void test_ready(void)
{
    uint8_t id[3];
    CHECK(vsf_flash_read_multi_sector(flash, 0, &byte, 1) == VSF_ERR_NONE);
    CHECK(!vsf_spi_nor_flash_get_jedec_id(&vsf_spi_nor_flash0, id));
    drain();
    CHECK(!vsf_spi_nor_flash_get_jedec_id(&vsf_spi_nor_flash0, id));
    reply(0);
    reply(0x42);
    CHECK(vsf_spi_nor_flash_get_jedec_id(&vsf_spi_nor_flash0, id) && id[0] == 0x42);
    CHECK(vsf_flash_disable(flash) == fsm_rt_cpl);
    vsf_flash_fini(flash);
    CHECK(init(8192) == VSF_ERR_NONE);
    enable_result = fsm_rt_on_going;
    CHECK(vsf_flash_enable(flash) == fsm_rt_on_going);
    CHECK(vsf_flash_read_multi_sector(flash, 0, &byte, 1) == VSF_ERR_NOT_READY);
    enable_result = fsm_rt_cpl;
    CHECK(vsf_flash_enable(flash) == fsm_rt_cpl);
    CHECK(!vsf_spi_nor_flash_get_jedec_id(&vsf_spi_nor_flash0, id));
    drain();
}

static void test_submit(void)
{
    vsf_flash_irq_disable(flash, VSF_FLASH_IRQ_READ_ERROR_MASK);
    reject = true;
    CHECK(vsf_flash_read_multi_sector(flash, 0, &byte, 1) == VSF_ERR_NOT_READY);
    CHECK(!events && !selected && !vsf_flash_status(flash).is_busy);
    CHECK(vsf_flash_read_multi_sector(flash, 0, &byte, 1) == VSF_ERR_NONE);
    drain();
    CHECK(events == 1 && last_event == VSF_FLASH_IRQ_READ_MASK);
}

static void test_callback(void)
{
    const vsf_flash_irq_mask_t expected[] = {
        VSF_FLASH_IRQ_READ_MASK, VSF_FLASH_IRQ_WRITE_MASK,
        VSF_FLASH_IRQ_ERASE_MASK, VSF_FLASH_IRQ_READ_ERROR_MASK,
    };
    for (unsigned int i = 0; i < 4; i++) {
        events = 0;
        chain = true;
        if (i == 1) {
            CHECK(vsf_flash_write_multi_sector(flash, 0, &byte, 1) == VSF_ERR_NONE);
        } else if (i == 2) {
            CHECK(vsf_flash_erase_multi_sector(flash, 0, 4096) == VSF_ERR_NONE);
        } else {
            CHECK(vsf_flash_read_multi_sector(flash, 0, &byte, 1) == VSF_ERR_NONE);
        }
        reject = i == 3;
        drain();
        CHECK(events == 2 && !chain && last_event == VSF_FLASH_IRQ_READ_MASK);
        CHECK(chained_event == expected[i]);
    }
}

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    if (!strcmp(argv[1], "geometry")) {
        CHECK(init(32u << 20) == VSF_ERR_INVALID_RANGE && !requests);
        CHECK(init(16u << 20) == VSF_ERR_NONE);
        CHECK(vsf_flash_enable(flash) == fsm_rt_cpl);
        CHECK(vsf_flash_read_multi_sector(flash, (16u << 20) - 1, &byte, 1) == VSF_ERR_NONE);
        CHECK(command[0] == 0x03 && command[1] == 0xff && command[2] == 0xff && command[3] == 0xff);
        drain();
        return 0;
    }
    setup();
    if (!strcmp(argv[1], "ready")) {
        test_ready();
    } else {
        drain();
        if (!strcmp(argv[1], "disable")) {
            test_disable();
        } else if (!strcmp(argv[1], "range")) {
            test_range();
        } else if (!strcmp(argv[1], "submit")) {
            test_submit();
        } else {
            CHECK(!strcmp(argv[1], "callback"));
            test_callback();
        }
    }
    return 0;
}
