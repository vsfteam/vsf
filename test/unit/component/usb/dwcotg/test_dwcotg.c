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

#define __VSF_DWCOTG_DCD_CLASS_IMPLEMENT
#include "component/usb/driver/otg/dwcotg/vsf_dwcotg_dcd.h"
#include "component/test/vsf_test/vsf_test.h"

#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#   include <windows.h>
#else
#   include <pthread.h>
#   include <sched.h>
#endif

/*============================ MACROS ========================================*/

#define DWCOTG_REG_BANK_BYTES       (0x1000u * (VSF_DWCOTG_DCD_CFG_EP_NUM + 1u))
#define DWCOTG_DEFAULT_FIFO_WORDS   128u

/*============================ TYPES =========================================*/

typedef struct mock_dc_ip_env_t {
    uint8_t *reg_base;
    uint16_t buffer_word_size;
    uint8_t ep_num;
    bool ulpi_en;
    bool utmi_en;
    bool vbus_en;
    bool dma_en;
    uint32_t on_in_cnt;
    uint32_t on_out_cnt;
    uint8_t last_in_ep;
    uint8_t last_out_ep;
    bool rearm_in_on_cb;
    bool rearm_out_on_cb;
    vk_dwcotg_dcd_t *rearm_dcd;
    uint8_t *rearm_buf;
    uint32_t rearm_size;
} mock_dc_ip_env_t;

typedef struct grstctl_sim_t {
    volatile uint32_t *grstctl;
    atomic_bool stop;
#ifdef _WIN32
    HANDLE thread;
#else
    pthread_t thread;
#endif
} grstctl_sim_t;

/*============================ LOCAL VARIABLES ===============================*/

static mock_dc_ip_env_t __g_ip_env;

/*============================ IMPLEMENTATION ================================*/

static vsf_protect_t __mock_protect_enter(void)
{
    return 0;
}

static void __mock_protect_leave(vsf_protect_t orig)
{
    (void)orig;
}

const vsf_protect_region_t vsf_protect_region_int = {
    .enter = __mock_protect_enter,
    .leave = __mock_protect_leave,
};

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t state)
{
    return state;
}

uint_fast32_t get_unaligned_cpu32(const void *p)
{
    uint32_t v = 0;
    memcpy(&v, p, sizeof(v));
    return v;
}

void put_unaligned_cpu32(uint_fast32_t val, void *p)
{
    uint32_t v = (uint32_t)val;
    memcpy(p, &v, sizeof(v));
}

void vsf_dwcotg_unit_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "UNEXPECTED VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    fflush(stderr);
    _Exit(1);
}

static vsf_err_t __mock_ip_init(usb_dc_ip_cfg_t *cfg)
{
    (void)cfg;
    return VSF_ERR_NONE;
}

static void __mock_ip_fini(void)
{
}

static void __mock_ip_get_info(usb_dc_ip_info_t *info)
{
    vk_dwcotg_dc_ip_info_t *dw_info = (vk_dwcotg_dc_ip_info_t *)info;
    memset(dw_info, 0, sizeof(*dw_info));
    dw_info->regbase = __g_ip_env.reg_base;
    dw_info->ep_num = __g_ip_env.ep_num;
    dw_info->buffer_word_size = __g_ip_env.buffer_word_size;
    dw_info->speed = USB_DC_SPEED_HIGH;
    dw_info->ulpi_en = __g_ip_env.ulpi_en;
    dw_info->utmi_en = __g_ip_env.utmi_en;
    dw_info->vbus_en = __g_ip_env.vbus_en;
    dw_info->dma_en = __g_ip_env.dma_en;
}

static void __mock_ip_connect(void) {}
static void __mock_ip_disconnect(void) {}
static void __mock_ip_irq(void) {}

static const i_usb_dc_ip_t __mock_dc_ip_op = {
    .Init = __mock_ip_init,
    .Fini = __mock_ip_fini,
    .GetInfo = __mock_ip_get_info,
    .Connect = __mock_ip_connect,
    .Disconnect = __mock_ip_disconnect,
    .IrqEnable = __mock_ip_irq,
    .IrqDisable = __mock_ip_irq,
};

#ifdef _WIN32
static DWORD WINAPI __grstctl_sim_worker(LPVOID arg)
#else
static void * __grstctl_sim_worker(void *arg)
#endif
{
    grstctl_sim_t *sim = (grstctl_sim_t *)arg;
    const uint32_t clear_mask = USB_OTG_GRSTCTL_CSRST | USB_OTG_GRSTCTL_TXFFLSH | USB_OTG_GRSTCTL_RXFFLSH;

    while (!atomic_load(&sim->stop)) {
        uint32_t val = *sim->grstctl;
        if ((val & clear_mask) || ((val & USB_OTG_GRSTCTL_AHBIDL) == 0u)) {
            *sim->grstctl = (val & ~clear_mask) | USB_OTG_GRSTCTL_AHBIDL;
        }
#ifdef _WIN32
        Sleep(0);
#else
        sched_yield();
#endif
    }
#ifdef _WIN32
    return 0;
#else
    return NULL;
#endif
}

static void __grstctl_sim_start(grstctl_sim_t *sim, volatile uint32_t *grstctl)
{
    memset(sim, 0, sizeof(*sim));
    sim->grstctl = grstctl;
    atomic_init(&sim->stop, false);
#ifdef _WIN32
    sim->thread = CreateThread(NULL, 0, __grstctl_sim_worker, sim, 0, NULL);
#else
    pthread_create(&sim->thread, NULL, __grstctl_sim_worker, sim);
#endif
}

static void __grstctl_sim_stop(grstctl_sim_t *sim)
{
    atomic_store(&sim->stop, true);
#ifdef _WIN32
    WaitForSingleObject(sim->thread, INFINITE);
    CloseHandle(sim->thread);
#else
    pthread_join(sim->thread, NULL);
#endif
}

static void __dcd_test_evthandler(void *param, usb_evt_t evt, uint_fast8_t value)
{
    mock_dc_ip_env_t *env = (mock_dc_ip_env_t *)param;
    if (evt == USB_ON_IN) {
        env->on_in_cnt++;
        env->last_in_ep = (uint8_t)value;
        if (env->rearm_in_on_cb) {
            env->rearm_in_on_cb = false;
            vk_dwcotg_dcd_ep_transfer_send(env->rearm_dcd, (uint_fast8_t)(value | 0x80u),
                env->rearm_buf, env->rearm_size, false);
        }
    } else if (evt == USB_ON_OUT) {
        env->on_out_cnt++;
        env->last_out_ep = (uint8_t)value;
        if (env->rearm_out_on_cb) {
            env->rearm_out_on_cb = false;
            vk_dwcotg_dcd_ep_transfer_recv(env->rearm_dcd, value,
                env->rearm_buf, env->rearm_size);
        }
    }
}

typedef struct dwcotg_fixture_t {
    uint8_t *reg_bank;
    vk_dwcotg_dcd_param_t param;
    vk_dwcotg_dcd_t dcd;
    grstctl_sim_t sim;
} dwcotg_fixture_t;

static void __fixture_init(dwcotg_fixture_t *f, bool dma_en, uint16_t fifo_words)
{
    memset(f, 0, sizeof(*f));
    memset(&__g_ip_env, 0, sizeof(__g_ip_env));

    f->reg_bank = (uint8_t *)calloc(1, DWCOTG_REG_BANK_BYTES);
    __g_ip_env.reg_base = f->reg_bank;
    __g_ip_env.ep_num = 2u * VSF_DWCOTG_DCD_CFG_EP_NUM;
    __g_ip_env.buffer_word_size = fifo_words;
    __g_ip_env.ulpi_en = true;
    __g_ip_env.utmi_en = true;
    __g_ip_env.dma_en = dma_en;

    f->param.op = &__mock_dc_ip_op;
    f->param.speed = USB_DC_SPEED_HIGH;
    f->param.ulpi_en = 1;
    f->param.dma_en = dma_en ? 1u : 0u;

    vk_dwcotg_dcd_t tmp = { .param = &f->param };
    memcpy(&f->dcd, &tmp, sizeof(tmp));

    struct dwcotg_core_global_regs_t *gregs = (struct dwcotg_core_global_regs_t *)f->reg_bank;
    gregs->grstctl = USB_OTG_GRSTCTL_AHBIDL;
    __grstctl_sim_start(&f->sim, &gregs->grstctl);

    usb_dc_cfg_t cfg = {
        .speed = USB_DC_SPEED_HIGH,
        .evthandler = __dcd_test_evthandler,
        .param = &__g_ip_env,
    };
    VSF_TEST_ASSERT_ERR_NONE(vk_dwcotg_dcd_init(&f->dcd, &cfg));
    vk_dwcotg_dcd_reset(&f->dcd, &cfg);
}

static void __fixture_fini(dwcotg_fixture_t *f)
{
    __grstctl_sim_stop(&f->sim);
    vk_dwcotg_dcd_fini(&f->dcd);
    free(f->reg_bank);
}

static void __test_phy_init_pwrdwn_mask(void)
{
    struct dwcotg_core_global_regs_t gregs;
    memset(&gregs, 0, sizeof(gregs));
    gregs.grstctl = USB_OTG_GRSTCTL_AHBIDL;

    grstctl_sim_t sim;
    __grstctl_sim_start(&sim, &gregs.grstctl);

    vk_dwcotg_t dwcotg = {
        .reg.global_regs = &gregs,
    };
    vk_dwcotg_hw_info_t hw_info = {
        .speed = USB_DC_SPEED_HIGH,
        .ulpi_en = 1,
        .utmi_en = 1,
    };

    /* ULPI path: must clear PWRDWN while preserving unrelated bits */
    const uint32_t keep_bits = 0x12340000u;
    gregs.gccfg = USB_OTG_GCCFG_PWRDWN | keep_bits;
    vk_dwcotg_param_t ulpi_param = {
        .speed = USB_DC_SPEED_HIGH,
        .ulpi_en = 1,
        .vbus_en = 1,
    };
    vk_dwcotg_phy_init(&dwcotg, &ulpi_param, &hw_info);
    VSF_TEST_ASSERT_HEX_EQ(gregs.gccfg & USB_OTG_GCCFG_PWRDWN, 0u);
    VSF_TEST_ASSERT_HEX_EQ(gregs.gccfg & keep_bits, keep_bits);

    /* UTMI path: must clear PWRDWN while preserving unrelated bits */
    gregs.gccfg = USB_OTG_GCCFG_PWRDWN | keep_bits;
    vk_dwcotg_param_t utmi_param = {
        .speed = USB_DC_SPEED_HIGH,
        .utmi_en = 1,
    };
    vk_dwcotg_phy_init(&dwcotg, &utmi_param, &hw_info);
    VSF_TEST_ASSERT_HEX_EQ(gregs.gccfg & USB_OTG_GCCFG_PWRDWN, 0u);
    VSF_TEST_ASSERT_HEX_EQ(gregs.gccfg & keep_bits, keep_bits);

    /* Embedded FS PHY path: still enables PWRDWN */
    gregs.gccfg = 0u;
    vk_dwcotg_param_t fs_param = {
        .speed = USB_DC_SPEED_FULL,
    };
    vk_dwcotg_phy_init(&dwcotg, &fs_param, &hw_info);
    VSF_TEST_ASSERT_NE(gregs.gccfg & USB_OTG_GCCFG_PWRDWN, 0u);

    __grstctl_sim_stop(&sim);
}

static void __test_reset_daintmsk_and_fifo_bounds(void)
{
    dwcotg_fixture_t f;
    __fixture_init(&f, false, 64u);

    /* Adding EP0 IN (64B = 16 words) leaves 48 words and enables bit 0 of daintmsk */
    VSF_TEST_ASSERT_ERR_NONE(vk_dwcotg_dcd_ep_add(&f.dcd, 0x80u, USB_EP_TYPE_CONTROL, 64u));
    VSF_TEST_ASSERT_NE(f.dcd.reg.dev.global_regs->daintmsk, 0u);

    /* Reset must clear daintmsk and restore buffer_word_pos = 64 */
    usb_dc_cfg_t cfg = {
        .speed = USB_DC_SPEED_HIGH,
        .evthandler = __dcd_test_evthandler,
        .param = &__g_ip_env,
    };
    vk_dwcotg_dcd_reset(&f.dcd, &cfg);
    VSF_TEST_ASSERT_HEX_EQ(f.dcd.reg.dev.global_regs->daintmsk, 0u);
    VSF_TEST_ASSERT_EQ(f.dcd.buffer_word_pos, 64u);

    /* Use 16 words for EP0 IN -> 48 words left */
    VSF_TEST_ASSERT_ERR_NONE(vk_dwcotg_dcd_ep_add(&f.dcd, 0x80u, USB_EP_TYPE_CONTROL, 64u));
    VSF_TEST_ASSERT_EQ(f.dcd.buffer_word_pos, 48u);

    /* Requesting 512 bytes (128 words > 48 remaining) must fail without underflowing */
    VSF_TEST_ASSERT_ERR(vk_dwcotg_dcd_ep_add(&f.dcd, 0x81u, USB_EP_TYPE_BULK, 512u),
                        VSF_ERR_NOT_ENOUGH_RESOURCES);
    VSF_TEST_ASSERT_EQ(f.dcd.buffer_word_pos, 48u);

    /* Requesting 64 bytes (16 words <= 48) must still succeed */
    VSF_TEST_ASSERT_ERR_NONE(vk_dwcotg_dcd_ep_add(&f.dcd, 0x81u, USB_EP_TYPE_BULK, 64u));
    VSF_TEST_ASSERT_EQ(f.dcd.buffer_word_pos, 32u);

    __fixture_fini(&f);
}

static void __test_pio_write_odd_tail_no_oob(void)
{
    dwcotg_fixture_t f;
    __fixture_init(&f, false, DWCOTG_DEFAULT_FIFO_WORDS);

    VSF_TEST_ASSERT_ERR_NONE(vk_dwcotg_dcd_ep_add(&f.dcd, 0x81u, USB_EP_TYPE_BULK, 64u));

    /* 3-byte odd buffer (0 full words + 3 tail bytes) */
    uint8_t *buf3 = (uint8_t *)malloc(3u);
    VSF_TEST_ASSERT(buf3 != NULL);
    buf3[0] = 0x11u;
    buf3[1] = 0x22u;
    buf3[2] = 0x33u;
    f.dcd.reg.dev.ep.in_regs[1].dtxfsts = 64u;
    *f.dcd.reg.dfifo[1] = 0u;
    VSF_TEST_ASSERT_ERR_NONE(vk_dwcotg_dcd_ep_transfer_send(&f.dcd, 0x81u, buf3, 3u, false));
    VSF_TEST_ASSERT_HEX_EQ(*f.dcd.reg.dfifo[1], 0x00332211u);
    VSF_TEST_ASSERT_EQ(f.dcd.trans[VSF_DWCOTG_DCD_CFG_EP_NUM + 1].buffer, buf3 + 3u);
    free(buf3);

    /* 5-byte odd buffer (1 full word + 1 tail byte) */
    uint8_t *buf5 = (uint8_t *)malloc(5u);
    VSF_TEST_ASSERT(buf5 != NULL);
    buf5[0] = 0xA0u;
    buf5[1] = 0xB1u;
    buf5[2] = 0xC2u;
    buf5[3] = 0xD3u;
    buf5[4] = 0xE4u;
    f.dcd.reg.dev.ep.in_regs[1].dtxfsts = 64u;
    *f.dcd.reg.dfifo[1] = 0u;
    VSF_TEST_ASSERT_ERR_NONE(vk_dwcotg_dcd_ep_transfer_send(&f.dcd, 0x81u, buf5, 5u, false));
    VSF_TEST_ASSERT_HEX_EQ(*f.dcd.reg.dfifo[1], 0x000000E4u);
    VSF_TEST_ASSERT_EQ(f.dcd.trans[VSF_DWCOTG_DCD_CFG_EP_NUM + 1].buffer, buf5 + 5u);
    free(buf5);

    __fixture_fini(&f);
}

static void __test_pio_read_odd_tail_no_oob(void)
{
    dwcotg_fixture_t f;
    __fixture_init(&f, false, DWCOTG_DEFAULT_FIFO_WORDS);

    VSF_TEST_ASSERT_ERR_NONE(vk_dwcotg_dcd_ep_add(&f.dcd, 0x01u, USB_EP_TYPE_BULK, 64u));

    /* 5-byte exact buffer: 1 full word + 1 tail byte via RXFLVL IRQ */
    uint8_t *buf5 = (uint8_t *)malloc(5u);
    VSF_TEST_ASSERT(buf5 != NULL);
    memset(buf5, 0, 5u);

    VSF_TEST_ASSERT_ERR_NONE(vk_dwcotg_dcd_ep_transfer_recv(&f.dcd, 0x01u, buf5, 5u));
    *f.dcd.reg.dfifo[0] = 0x44332211u;
    f.dcd.reg.global_regs->gintsts = USB_OTG_GINTSTS_RXFLVL;
    /* PKTSTS=2 (RXSTAT_DATA_UPDT), BCNT=5, EPNUM=1 */
    f.dcd.reg.global_regs->grxstsp = (2u << 17) | (5u << 4) | 1u;

    vk_dwcotg_dcd_irq(&f.dcd);

    VSF_TEST_ASSERT_HEX_EQ(buf5[0], 0x11u);
    VSF_TEST_ASSERT_HEX_EQ(buf5[1], 0x22u);
    VSF_TEST_ASSERT_HEX_EQ(buf5[2], 0x33u);
    VSF_TEST_ASSERT_HEX_EQ(buf5[3], 0x44u);
    VSF_TEST_ASSERT_HEX_EQ(buf5[4], 0x11u);
    VSF_TEST_ASSERT_EQ(vk_dwcotg_dcd_ep_get_data_size(&f.dcd, 0x01u), 5u);
    VSF_TEST_ASSERT_EQ(f.dcd.trans[1].buffer, buf5 + 5u);
    free(buf5);

    __fixture_fini(&f);
}

static void __test_irq_armed_guard_in_and_out(void)
{
    dwcotg_fixture_t f;
    __fixture_init(&f, false, DWCOTG_DEFAULT_FIFO_WORDS);

    VSF_TEST_ASSERT_ERR_NONE(vk_dwcotg_dcd_ep_add(&f.dcd, 0x81u, USB_EP_TYPE_BULK, 64u));
    VSF_TEST_ASSERT_ERR_NONE(vk_dwcotg_dcd_ep_add(&f.dcd, 0x01u, USB_EP_TYPE_BULK, 64u));

    /* 1. Spurious IN XFRC before arming must be ignored */
    f.dcd.reg.global_regs->gintsts = USB_OTG_GINTSTS_IEPINT;
    f.dcd.reg.dev.global_regs->daint = (1u << 1);
    f.dcd.reg.dev.ep.in_regs[1].diepint = USB_OTG_DIEPINT_XFRC;
    vk_dwcotg_dcd_irq(&f.dcd);
    VSF_TEST_ASSERT_EQ(__g_ip_env.on_in_cnt, 0u);

    /* 2. Spurious OUT XFRC before arming must be ignored */
    f.dcd.reg.global_regs->gintsts = USB_OTG_GINTSTS_OEPINT;
    f.dcd.reg.dev.global_regs->daint = (1u << 17);
    f.dcd.reg.dev.ep.out_regs[1].doepint = USB_OTG_DOEPINT_XFRC;
    vk_dwcotg_dcd_irq(&f.dcd);
    VSF_TEST_ASSERT_EQ(__g_ip_env.on_out_cnt, 0u);

    /* 3. Armed IN transfer completes once; duplicate XFRC is ignored */
    uint8_t in_buf[4] = { 1, 2, 3, 4 };
    uint8_t in_buf2[4] = { 5, 6, 7, 8 };
    f.dcd.reg.dev.ep.in_regs[1].dtxfsts = 64u;
    VSF_TEST_ASSERT_ERR_NONE(vk_dwcotg_dcd_ep_transfer_send(&f.dcd, 0x81u, in_buf, 4u, false));
    f.dcd.reg.global_regs->gintsts = USB_OTG_GINTSTS_IEPINT;
    f.dcd.reg.dev.global_regs->daint = (1u << 1);
    f.dcd.reg.dev.ep.in_regs[1].diepint = USB_OTG_DIEPINT_XFRC;
    vk_dwcotg_dcd_irq(&f.dcd);
    VSF_TEST_ASSERT_EQ(__g_ip_env.on_in_cnt, 1u);
    VSF_TEST_ASSERT_EQ(__g_ip_env.last_in_ep, 1u);

    f.dcd.reg.dev.ep.in_regs[1].diepint = USB_OTG_DIEPINT_XFRC;
    vk_dwcotg_dcd_irq(&f.dcd);
    VSF_TEST_ASSERT_EQ(__g_ip_env.on_in_cnt, 1u);

    /* 4. Re-arming inside USB_ON_IN callback keeps armed=1 for next XFRC */
    __g_ip_env.rearm_in_on_cb = true;
    __g_ip_env.rearm_dcd = &f.dcd;
    __g_ip_env.rearm_buf = in_buf2;
    __g_ip_env.rearm_size = sizeof(in_buf2);
    f.dcd.reg.dev.ep.in_regs[1].dtxfsts = 64u;
    VSF_TEST_ASSERT_ERR_NONE(vk_dwcotg_dcd_ep_transfer_send(&f.dcd, 0x81u, in_buf, 4u, false));
    f.dcd.reg.dev.ep.in_regs[1].diepint = USB_OTG_DIEPINT_XFRC;
    vk_dwcotg_dcd_irq(&f.dcd);
    VSF_TEST_ASSERT_EQ(__g_ip_env.on_in_cnt, 2u);
    VSF_TEST_ASSERT_EQ(f.dcd.trans[VSF_DWCOTG_DCD_CFG_EP_NUM + 1].armed, 1u);
    f.dcd.reg.dev.ep.in_regs[1].diepint = USB_OTG_DIEPINT_XFRC;
    vk_dwcotg_dcd_irq(&f.dcd);
    VSF_TEST_ASSERT_EQ(__g_ip_env.on_in_cnt, 3u);
    VSF_TEST_ASSERT_EQ(f.dcd.trans[VSF_DWCOTG_DCD_CFG_EP_NUM + 1].armed, 0u);

    /* 5. Armed PIO OUT transfer (with zlp=1 after RXFLVL) completes once; duplicate ignored */
    uint8_t out_buf[4] = { 0 };
    VSF_TEST_ASSERT_ERR_NONE(vk_dwcotg_dcd_ep_transfer_recv(&f.dcd, 0x01u, out_buf, 4u));
    *f.dcd.reg.dfifo[0] = 0x11223344u;
    f.dcd.reg.global_regs->gintsts = USB_OTG_GINTSTS_RXFLVL;
    f.dcd.reg.global_regs->grxstsp = (2u << 17) | (4u << 4) | 1u;
    vk_dwcotg_dcd_irq(&f.dcd);

    f.dcd.reg.global_regs->gintsts = USB_OTG_GINTSTS_OEPINT;
    f.dcd.reg.dev.global_regs->daint = (1u << 17);
    f.dcd.reg.dev.ep.out_regs[1].doepint = USB_OTG_DOEPINT_XFRC;
    vk_dwcotg_dcd_irq(&f.dcd);
    VSF_TEST_ASSERT_EQ(__g_ip_env.on_out_cnt, 1u);

    f.dcd.reg.dev.ep.out_regs[1].doepint = USB_OTG_DOEPINT_XFRC;
    vk_dwcotg_dcd_irq(&f.dcd);
    VSF_TEST_ASSERT_EQ(__g_ip_env.on_out_cnt, 1u);

    __fixture_fini(&f);

    /* 6. DMA OUT XFRC armed guard */
    __fixture_init(&f, true, DWCOTG_DEFAULT_FIFO_WORDS);
    VSF_TEST_ASSERT_ERR_NONE(vk_dwcotg_dcd_ep_add(&f.dcd, 0x01u, USB_EP_TYPE_BULK, 64u));

    /* Spurious DMA OUT XFRC before arming is ignored */
    f.dcd.reg.global_regs->gintsts = USB_OTG_GINTSTS_OEPINT;
    f.dcd.reg.dev.global_regs->daint = (1u << 17);
    f.dcd.reg.dev.ep.out_regs[1].doepint = USB_OTG_DOEPINT_XFRC;
    vk_dwcotg_dcd_irq(&f.dcd);
    VSF_TEST_ASSERT_EQ(__g_ip_env.on_out_cnt, 0u);

    uint32_t dma_out_buf[4] = { 0 };
    VSF_TEST_ASSERT_ERR_NONE(vk_dwcotg_dcd_ep_transfer_recv(&f.dcd, 0x01u, (uint8_t *)dma_out_buf, 16u));
    f.dcd.reg.dev.ep.out_regs[1].doeptsiz = 4u;
    f.dcd.reg.dev.ep.out_regs[1].doepint = USB_OTG_DOEPINT_XFRC;
    vk_dwcotg_dcd_irq(&f.dcd);
    VSF_TEST_ASSERT_EQ(__g_ip_env.on_out_cnt, 1u);
    VSF_TEST_ASSERT_EQ(vk_dwcotg_dcd_ep_get_data_size(&f.dcd, 0x01u), 12u);

    /* Duplicate DMA OUT XFRC is ignored */
    f.dcd.reg.dev.ep.out_regs[1].doepint = USB_OTG_DOEPINT_XFRC;
    vk_dwcotg_dcd_irq(&f.dcd);
    VSF_TEST_ASSERT_EQ(__g_ip_env.on_out_cnt, 1u);

    __fixture_fini(&f);
}

static void __vsf_test_dwcotg_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    if (case_idx == 0u) {
        __test_phy_init_pwrdwn_mask();
    } else if (case_idx == 1u) {
        __test_reset_daintmsk_and_fifo_bounds();
    } else if (case_idx == 2u) {
        __test_pio_write_odd_tail_no_oob();
    } else if (case_idx == 3u) {
        __test_pio_read_odd_tail_no_oob();
    } else if (case_idx == 4u) {
        __test_irq_armed_guard_in_and_out();
    }
}

const vsf_test_suite_t vsf_test_dwcotg_unit = {
    .name       = "dwcotg_unit",
    .tags       = "unit,usb,dwcotg",
    .cap_req    = NULL,
    .exec_mode  = VSF_TEST_EXEC_SYNC,
    .case_count = 5u,
    .run_fn     = __vsf_test_dwcotg_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_dwcotg_unit);
