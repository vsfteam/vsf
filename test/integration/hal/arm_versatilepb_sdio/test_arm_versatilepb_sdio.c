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

/*============================ INCLUDES ======================================*/

#include "hal/vsf_hal.h"
#include "hal/driver/common/sdio/sdio_probe.h"
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

/*============================ MACROS ========================================*/

#define TEST_CHECK(__COND, __MSG)                                               \
    do {                                                                        \
        if (!(__COND)) {                                                        \
            console_puts("FAIL: " __MSG "\n");                                  \
            return 1;                                                           \
        }                                                                       \
    } while (0)

#define EVT_RING_CAP                    16U
#define IRQ_WAIT_SPINS                  200000U

/*============================ TYPES =========================================*/

typedef struct sdio_irq_evt_t {
    vsf_sdio_irq_mask_t irq_mask;
    vsf_sdio_reqsts_t   status;
    uint32_t            resp[4];
} sdio_irq_evt_t;

typedef struct sdio_evt_ring_t {
    volatile uint32_t head;
    volatile uint32_t tail;
    sdio_irq_evt_t    items[EVT_RING_CAP];
} sdio_evt_ring_t;

/*============================ LOCAL VARIABLES ===============================*/

static sdio_evt_ring_t s_evt_ring;
static volatile uint32_t s_timer_ovf_count;

/*============================ IMPLEMENTATION ================================*/

void versatilepb_exit(int status)
{
    uint32_t reason = (status == 0) ? 0x20026UL : 0x20023UL;
    __asm__ __volatile__(
        "mov r0, #0x18\n"
        "mov r1, %0\n"
        "svc 0x123456\n"
        :
        : "r"(reason)
        : "r0", "r1", "memory"
    );
    while (1) {
    }
}

static void console_putc(char c)
{
    vsf_usart_t *uart = (vsf_usart_t *)&vsf_hw_usart0;
    while (vsf_usart_txfifo_get_free_count(uart) == 0U) {
    }
    uint8_t ch = (uint8_t)c;
    vsf_usart_txfifo_write(uart, &ch, 1U);
}

static void console_puts(const char *s)
{
    while (*s != '\0') {
        if (*s == '\n') {
            console_putc('\r');
        }
        console_putc(*s++);
    }
}

static void console_puthex(uint32_t val)
{
    console_puts("0x");
    for (int shift = 28; shift >= 0; shift -= 4) {
        uint32_t nibble = (val >> shift) & 0x0FUL;
        console_putc((char)(nibble < 10U ? '0' + nibble : 'a' + nibble - 10U));
    }
}

static void console_putdec(uint32_t val)
{
    char buf[12];
    int idx = 0;
    if (val == 0U) {
        console_putc('0');
        return;
    }
    while (val > 0U) {
        buf[idx++] = (char)('0' + (val % 10U));
        val /= 10U;
    }
    while (idx > 0) {
        console_putc(buf[--idx]);
    }
}

void vsf_test_assert_failed(const char *expr, const char *file, int line)
{
    console_puts("ASSERT FAIL: ");
    console_puts(expr);
    console_puts(" at ");
    console_puts(file);
    console_puts(":");
    console_putdec((uint32_t)line);
    console_puts("\n");
    versatilepb_exit(1);
}

static void timer0_isr_cb(void *target_ptr, vsf_timer_t *timer_ptr,
                          vsf_timer_irq_mask_t irq_mask)
{
    (void)target_ptr;
    (void)timer_ptr;
    if (irq_mask & VSF_TIMER_IRQ_MASK_OVERFLOW) {
        s_timer_ovf_count++;
    }
}

static void delay_sp804_ms(uint8_t ms)
{
    vsf_timer_t *timer = (vsf_timer_t *)&vsf_hw_timer0;
    s_timer_ovf_count = 0U;

    vsf_timer_cfg_t cfg = {
        .period = 1000UL * (uint32_t)ms,
        .isr    = { .handler_fn = timer0_isr_cb, .target_ptr = NULL, .prio = vsf_arch_prio_0 },
    };
    vsf_timer_init(timer, &cfg);
    vsf_timer_irq_enable(timer, VSF_TIMER_IRQ_MASK_OVERFLOW);
    vsf_timer_channel_config(timer, 0U, &(vsf_timer_channel_cfg_t){
        .mode  = VSF_TIMER_CHANNEL_MODE_BASE | VSF_TIMER_BASE_ONESHOT,
        .pulse = cfg.period,
    });
    vsf_timer_channel_start(timer, 0U);
    for (uint32_t spins = 0; (s_timer_ovf_count == 0U) && (spins < IRQ_WAIT_SPINS); spins++) {
        vsf_arch_sleep(0);
    }
    vsf_timer_fini(timer);
}

static void sdio_isr_cb(void *target_ptr, vsf_sdio_t *sdio_ptr,
                        vsf_sdio_irq_mask_t irq_mask,
                        vsf_sdio_reqsts_t status, uint32_t resp[4])
{
    (void)target_ptr;
    (void)sdio_ptr;

    uint32_t next = (s_evt_ring.head + 1U) % EVT_RING_CAP;
    if (next != s_evt_ring.tail) {
        sdio_irq_evt_t *slot = &s_evt_ring.items[s_evt_ring.head];
        slot->irq_mask = irq_mask;
        slot->status = status;
        for (int i = 0; i < 4; i++) {
            slot->resp[i] = resp[i];
        }
        s_evt_ring.head = next;
    }
}

static void reset_evt_ring(void)
{
    vsf_gint_state_t orig = vsf_disable_interrupt();
    s_evt_ring.head = 0U;
    s_evt_ring.tail = 0U;
    vsf_set_interrupt(orig);
}

static bool pop_irq_evt(sdio_irq_evt_t *out)
{
    for (uint32_t i = 0; i < IRQ_WAIT_SPINS; i++) {
        vsf_gint_state_t orig = vsf_disable_interrupt();
        if (s_evt_ring.tail != s_evt_ring.head) {
            *out = s_evt_ring.items[s_evt_ring.tail];
            s_evt_ring.tail = (s_evt_ring.tail + 1U) % EVT_RING_CAP;
            vsf_set_interrupt(orig);
            return true;
        }
        vsf_set_interrupt(orig);
        vsf_arch_sleep(0);
    }
    return false;
}

static vsf_err_t drive_probe_until_done(vsf_sdio_t *sdio, vsf_sdio_probe_t *probe,
                                        uint32_t *step_cnt)
{
    uint32_t steps = 0U;
    vsf_err_t err = vsf_sdio_probe_start(sdio, probe);
    if (err != VSF_ERR_NONE) {
        return err;
    }

    while (steps < 64U) {
        sdio_irq_evt_t evt;
        if (!pop_irq_evt(&evt)) {
            return VSF_ERR_TIMEOUT;
        }
        steps++;

        err = vsf_sdio_probe_irqhandler(sdio, probe, evt.irq_mask, evt.status, evt.resp);
        while ((err == VSF_ERR_NOT_READY) && (probe->delay_ms > 0U)) {
            delay_sp804_ms(probe->delay_ms);
            err = vsf_sdio_probe_irqhandler(sdio, probe, 0, SDIO_REQSTS_DONE, NULL);
        }
        if (err != VSF_ERR_NOT_READY) {
            break;
        }
    }

    if (step_cnt != NULL) {
        *step_cnt = steps;
    }
    return err;
}

static int verify_read_sector(vsf_sdio_t *sdio, uint32_t addr,
                              uint8_t expect_tag, uint32_t expect_magic)
{
    static uint8_t rx_buf[512];
    memset(rx_buf, 0, sizeof(rx_buf));

    reset_evt_ring();
    vsf_sdio_irq_enable(sdio, SDIO_IRQ_MASK_HOST_RESP_DONE | SDIO_IRQ_MASK_HOST_DATA_DONE);

    vsf_sdio_req_t req = {
        .cmd             = MMC_READ_SINGLE_BLOCK,
        .arg             = addr,
        .op              = MMC_READ_SINGLE_BLOCK_OP,
        .block_size_bits = 9U,
        .buffer          = rx_buf,
        .count           = sizeof(rx_buf),
    };
    TEST_CHECK(vsf_sdio_host_request(sdio, &req) == VSF_ERR_NONE, "CMD17 host_request failed");

    bool saw_data_done = false;
    for (int i = 0; i < 4 && !saw_data_done; i++) {
        sdio_irq_evt_t evt;
        TEST_CHECK(pop_irq_evt(&evt), "CMD17 IRQ timeout");
        TEST_CHECK((evt.status & SDIO_REQSTS_ERR_MASK) == 0, "CMD17 error status");
        if (evt.irq_mask & SDIO_IRQ_MASK_HOST_DATA_DONE) {
            saw_data_done = true;
        }
    }
    TEST_CHECK(saw_data_done, "CMD17 missing HOST_DATA_DONE");

    uint32_t magic = ((uint32_t)rx_buf[0]) | ((uint32_t)rx_buf[1] << 8) |
                     ((uint32_t)rx_buf[2] << 16) | ((uint32_t)rx_buf[3] << 24);
    TEST_CHECK(magic == expect_magic, "CMD17 sector magic mismatch");
    for (uint32_t i = 4U; i < 512U; i++) {
        uint8_t want = (uint8_t)((expect_tag + i) & 0xFFU);
        TEST_CHECK(rx_buf[i] == want, "CMD17 sector payload byte mismatch");
    }
    return 0;
}

static int test_versatilepb_sp804_timer(void)
{
    vsf_timer_t *timer = (vsf_timer_t *)&vsf_hw_timer0;
    vsf_timer_capability_t cap = vsf_timer_capability(timer);
    TEST_CHECK(cap.timer_bitlen == 32U, "SP804 timer_bitlen expected 32");
    TEST_CHECK(cap.channel_cnt == 2U, "SP804 channel_cnt expected 2");

    s_timer_ovf_count = 0U;
    vsf_timer_cfg_t cfg = {
        .period = 2000UL,
        .isr    = { .handler_fn = timer0_isr_cb, .target_ptr = NULL, .prio = vsf_arch_prio_0 },
    };
    TEST_CHECK(vsf_timer_init(timer, &cfg) == VSF_ERR_NONE, "SP804 init failed");
    vsf_timer_irq_enable(timer, VSF_TIMER_IRQ_MASK_OVERFLOW);
    TEST_CHECK(vsf_timer_channel_config(timer, 0U, &(vsf_timer_channel_cfg_t){
        .mode  = VSF_TIMER_CHANNEL_MODE_BASE | VSF_TIMER_BASE_ONESHOT,
        .pulse = 2000UL,
    }) == VSF_ERR_NONE, "SP804 channel_config failed");
    TEST_CHECK(vsf_timer_channel_start(timer, 0U) == VSF_ERR_NONE, "SP804 channel_start failed");

    for (uint32_t spins = 0; (s_timer_ovf_count == 0U) && (spins < IRQ_WAIT_SPINS); spins++) {
        vsf_arch_sleep(0);
    }
    TEST_CHECK(s_timer_ovf_count > 0U, "SP804 oneshot IRQ did not fire");
    vsf_timer_fini(timer);
    console_puts("[PASS] test_versatilepb_sp804_timer\n");
    return 0;
}

static int test_versatilepb_sd_v2_probe_and_cmd17(void)
{
    vsf_sdio_t *sdio = (vsf_sdio_t *)&vsf_hw_sdio0;
    vsf_sdio_cfg_t cfg = {
        .mode = SDIO_MODE_HOST,
        .isr  = { .handler_fn = sdio_isr_cb, .target_ptr = NULL, .prio = vsf_arch_prio_0 },
    };
    reset_evt_ring();
    TEST_CHECK(vsf_sdio_init(sdio, &cfg) == VSF_ERR_NONE, "vsf_sdio_init failed");

    vsf_sdio_probe_t probe;
    memset(&probe, 0, sizeof(probe));
    probe.voltage = SD_OCR_VDD_32_33;
    probe.working_clock_hz = 12000000UL;
    probe.bus_width = 4U;
    probe.uhs_en = false;

    uint32_t steps = 0U;
    vsf_err_t err = drive_probe_until_done(sdio, &probe, &steps);
    console_puts("[SDIO] probe_v2 err=");
    console_putdec((uint32_t)err);
    console_puts(" steps=");
    console_putdec(steps);
    console_puts(" ver=");
    console_puthex(probe.version);
    console_puts(" ocr=");
    console_puthex(probe.ocr);
    console_puts(" mid=");
    console_puthex((uint32_t)probe.cid.MID);
    console_puts(" psn=");
    console_puthex((uint32_t)probe.cid.PSN);
    console_puts(" cap_blk=");
    console_putdec((uint32_t)probe.capacity);
    console_puts(" bl_len=");
    console_putdec(1UL << probe.csd.sd_v1.READ_BL_LEN);
    console_puts("\n");

    TEST_CHECK(err == VSF_ERR_NONE, "SD v2 probe failed");
    TEST_CHECK(probe.version == SD_VERSION_2, "expected SD_VERSION_2");
    TEST_CHECK(!probe.high_capacity, "16MiB image expected SDSC");
    TEST_CHECK((probe.ocr & 0x80000000UL) != 0UL, "OCR busy bit not set");
    TEST_CHECK(probe.capacity == 32768ULL, "unexpected 16MiB block count");
    TEST_CHECK(probe.csd.sd_v1.READ_BL_LEN == 9U, "expected 512B READ_BL_LEN");
    TEST_CHECK(probe.cid.PSN != 0UL, "expected non-zero CID PSN");

    TEST_CHECK(verify_read_sector(sdio, 0UL, 0xA0U, 0x56534630UL) == 0, "sector 0 read");
    TEST_CHECK(verify_read_sector(sdio, 512UL, 0xB1U, 0x56534631UL) == 0, "sector 1 read");
    console_puts("[PASS] test_versatilepb_sd_v2_probe_and_cmd17\n");
    return 0;
}

static int test_versatilepb_sd_1bit_probe_and_cmd17(void)
{
    vsf_sdio_t *sdio = (vsf_sdio_t *)&vsf_hw_sdio0;
    vsf_sdio_probe_t probe;
    memset(&probe, 0, sizeof(probe));
    probe.voltage = SD_OCR_VDD_32_33;
    probe.working_clock_hz = 6000000UL;
    probe.bus_width = 1U;
    probe.uhs_en = false;

    reset_evt_ring();
    TEST_CHECK(drive_probe_until_done(sdio, &probe, NULL) == VSF_ERR_NONE,
               "1-bit probe failed");
    TEST_CHECK(probe.version == SD_VERSION_2, "1-bit probe version mismatch");
    TEST_CHECK(verify_read_sector(sdio, 512UL, 0xB1U, 0x56534631UL) == 0,
               "1-bit CMD17 sector 1 read failed");
    console_puts("[PASS] test_versatilepb_sd_1bit_probe_and_cmd17\n");
    return 0;
}

static int test_versatilepb_pl181_hal_contracts(void)
{
    vsf_sdio_t *sdio = (vsf_sdio_t *)&vsf_hw_sdio0;
    vsf_sdio_capability_t cap = vsf_sdio_capability(sdio);
    TEST_CHECK((cap.bus_width & SDIO_CAP_BUS_WIDTH_4) != 0, "expected 4-bit cap");
    TEST_CHECK((cap.bus_width & SDIO_CAP_BUS_WIDTH_8) == 0, "unexpected 8-bit cap");

    vsf_sdio_cfg_t cfg_out = { 0 };
    TEST_CHECK(vsf_sdio_get_configuration(sdio, &cfg_out) == VSF_ERR_NONE,
               "get_configuration failed");
    TEST_CHECK(cfg_out.mode == SDIO_MODE_HOST, "unexpected cfg mode");
    TEST_CHECK(vsf_sdio_set_bus_width(sdio, 8U) == VSF_ERR_INVALID_PARAMETER,
               "8-bit bus width expected VSF_ERR_INVALID_PARAMETER");
    TEST_CHECK(vsf_sdio_irq_clear(sdio, SDIO_IRQ_MASK_HOST_ALL) == 0,
               "idle irq_clear should return 0");
    TEST_CHECK(vsf_sdio_ctrl(sdio, __VSF_SDIO_CTRL_DUMMY, NULL) == VSF_ERR_NOT_SUPPORT,
               "ctrl expected VSF_ERR_NOT_SUPPORT");

    vsf_sdio_fini(sdio);
    console_puts("[PASS] test_versatilepb_pl181_hal_contracts\n");
    return 0;
}

int main(void)
{
    VSF_ASSERT(vsf_hal_init());

    vsf_usart_t *uart = (vsf_usart_t *)&vsf_hw_usart0;
    vsf_usart_cfg_t uart_cfg = {
        .mode     = VSF_USART_8_BIT_LENGTH | VSF_USART_1_STOPBIT |
                    VSF_USART_NO_PARITY | VSF_USART_TX_ENABLE | VSF_USART_RX_ENABLE,
        .baudrate = 115200UL,
    };
    VSF_ASSERT(vsf_usart_init(uart, &uart_cfg) == VSF_ERR_NONE);
    VSF_ASSERT(vsf_usart_enable(uart) == fsm_rt_cpl);

    console_puts("=== VSF ARM9 VersatilePB HAL (PL011 + SP804 + PL181 SDIO) ===\n");
    vsf_enable_interrupt();

    if (test_versatilepb_sp804_timer() != 0) {
        return 1;
    }
    if (test_versatilepb_sd_v2_probe_and_cmd17() != 0) {
        return 1;
    }
    if (test_versatilepb_sd_1bit_probe_and_cmd17() != 0) {
        return 1;
    }
    if (test_versatilepb_pl181_hal_contracts() != 0) {
        return 1;
    }

    console_puts("[PASS] ALL VERSATILEPB QEMU HAL TESTS PASSED (4/4)\n");
    return 0;
}
