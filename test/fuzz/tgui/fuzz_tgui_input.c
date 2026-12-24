#define __VSF_EDA_CLASS_IMPLEMENT
#define __VSF_TGUI_CONTROLS_CONTROL_CLASS_INHERIT
#define __VSF_TGUI_CONTROLS_CONTAINER_CLASS_INHERIT
#define __VSF_TGUI_CONTROLS_BUTTON_CLASS_INHERIT
#define __VSF_TGUI_CLASS_IMPLEMENT

#include "kernel/vsf_kernel_cfg.h"
#include "kernel/vsf_kernel.h"
#include "kernel/vsf_os.h"
#include "component/input/vsf_input.h"
#include "component/ui/disp/vsf_disp.h"
#include "component/ui/tgui/vsf_tgui.h"
#include "component/test/vsf_test/vsf_test.h"

#if VSF_USE_TEST == ENABLED

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern vsf_err_t vsf_kernel_start(void);
extern void vsf_kernel_init(const vsf_kernel_cfg_t *cfg_ptr);
extern vsf_evtq_t *__vsf_set_cur_evtq(vsf_evtq_t *new_ptr);

#define FUZZ_DISP_W             VSF_TGUI_HOR_MAX
#define FUZZ_DISP_H             VSF_TGUI_VER_MAX
#define FUZZ_PFB_PIXELS         (2u * FUZZ_DISP_W * 32u)
#define FUZZ_CANARY_WORDS       32u
#define FUZZ_CANARY_VAL         0xDEADC0DEU
#define FUZZ_MAX_STEPS          64u
#define FUZZ_STEP_BYTES         6u
#define FUZZ_REPLAY_ITERS       256u

typedef struct fuzz_fb_guarded_t {
    uint32_t front_guard[FUZZ_CANARY_WORDS];
    uint32_t fb[2][FUZZ_DISP_W * FUZZ_DISP_H];
    uint32_t mid_guard[FUZZ_CANARY_WORDS];
    uint32_t pfb[FUZZ_PFB_PIXELS];
    uint32_t back_guard[FUZZ_CANARY_WORDS];
} fuzz_fb_guarded_t;

def_tgui_panel(fuzz_panel_t,
    tgui_contains(
        vsf_tgui_button_t btnA;
        vsf_tgui_button_t btnB;
        vsf_tgui_label_t lblStatus;
        use_tgui_container(nested_box,
            vsf_tgui_button_t nested_btn;
            vsf_tgui_label_t nested_lbl;
            use_tgui_container(deep_box,
                vsf_tgui_button_t deep_btn;
            )
        )
        use_tgui_list(listCtrl,
            vsf_tgui_button_t item0;
            vsf_tgui_button_t item1;
        )
    )
)
end_def_tgui_panel(fuzz_panel_t)

static vsf_evtq_t fuzz_evtqs[1];
static vsf_evt_node_t fuzz_node_pool[128];
static vsf_evt_node_t *fuzz_node_free;
static bool fuzz_swi_pending[1];
static uint8_t fuzz_frame_buf[8][256];
static bool fuzz_frame_used[8];

static fuzz_fb_guarded_t g_fb_guard;
static bool g_fb_zeroed = false;
static vsf_tgui_evt_t g_fuzz_evt_buf[16];
static vsf_tgui_t g_fuzz_gui;
static vk_input_notifier_t g_fuzz_notifier;
static bool g_notifier_registered = false;
static fuzz_panel_t g_panel0;
static fuzz_panel_t g_panel1;
static fuzz_panel_t *g_dyn_panel = NULL;
static uint32_t g_disp_presents = 0u;
static uint8_t g_glyph_alpha[64];
static uint64_t g_tick = 1u;

void tgui_fuzz_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "TGUI_FUZZ ASSERT FAIL %s:%d: %s\n", file, line, expr);
    fflush(stderr);
    abort();
}

vsf_gint_state_t vsf_disable_interrupt(void) { return 0; }
vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level) { return level; }
vsf_sched_lock_status_t vsf_forced_sched_lock(void) { return 0; }
void vsf_forced_sched_unlock(vsf_sched_lock_status_t orig) { (void)orig; }
vsf_systimer_tick_t vsf_systimer_get(void) { return (vsf_systimer_tick_t)g_tick; }
bool vsf_systimer_is_due(vsf_systimer_tick_t due) { return (int64_t)(g_tick - due) >= 0; }
vsf_err_t vsf_systimer_init(void) { return VSF_ERR_NONE; }
vsf_systimer_tick_t vsf_systimer_ms_to_tick(uint_fast32_t time_ms) { return (vsf_systimer_tick_t)time_ms; }
vsf_systimer_tick_t vsf_systimer_tick_to_ms(vsf_systimer_tick_t tick) { return tick; }

__vsf_eda_frame_t *vsf_eda_new_frame(size_t local_size)
{
    VSF_ASSERT(sizeof(__vsf_eda_frame_t) + local_size <= sizeof(fuzz_frame_buf[0]));
    for (size_t i = 0u; i < dimof(fuzz_frame_buf); i++) {
        if (!fuzz_frame_used[i]) {
            fuzz_frame_used[i] = true;
            memset(fuzz_frame_buf[i], 0, sizeof(fuzz_frame_buf[i]));
            return (__vsf_eda_frame_t *)fuzz_frame_buf[i];
        }
    }
    return NULL;
}

void vsf_eda_free_frame(__vsf_eda_frame_t *frame)
{
    for (size_t i = 0u; i < dimof(fuzz_frame_buf); i++) {
        if ((void *)frame == (void *)fuzz_frame_buf[i]) {
            fuzz_frame_used[i] = false;
            return;
        }
    }
}

vsf_evtq_t *__vsf_os_evtq_get(vsf_prio_t priority) { return (priority == 0) ? &fuzz_evtqs[0] : NULL; }
vsf_prio_t __vsf_os_evtq_get_priority(vsf_evtq_t *this_ptr) { (void)this_ptr; return 0; }
vsf_err_t __vsf_os_evtq_set_priority(vsf_evtq_t *this_ptr, vsf_prio_t priority)
{
    (void)this_ptr; (void)priority;
    return VSF_ERR_NONE;
}
vsf_err_t __vsf_os_evtq_init(vsf_evtq_t *this_ptr) { (void)this_ptr; return VSF_ERR_NONE; }
vsf_err_t __vsf_os_evtq_activate(vsf_evtq_t *this_ptr) { (void)this_ptr; fuzz_swi_pending[0] = true; return VSF_ERR_NONE; }

vsf_evt_node_t *__vsf_os_alloc_evt_node(void)
{
    vsf_evt_node_t *node = fuzz_node_free;
    if (node != NULL) {
        fuzz_node_free = node->use_as__vsf_slist_node_t.next;
    }
    return node;
}

void __vsf_os_free_evt_node(vsf_evt_node_t *node)
{
    node->use_as__vsf_slist_node_t.next = fuzz_node_free;
    fuzz_node_free = node;
}

uint8_t vsf_tgui_font_get_char_width(const uint8_t font_index, uint32_t char_u32)
{
    (void)font_index; (void)char_u32;
    return 8u;
}

uint8_t vsf_tgui_font_get_char_height(const uint8_t font_index)
{
    (void)font_index;
    return 8u;
}

void vsf_tgui_font_release_char(const uint8_t font_index, uint32_t char_u32, void *bitmap)
{
    (void)font_index; (void)char_u32; (void)bitmap;
}

void *vsf_tgui_font_get_char(const uint8_t font_index, uint32_t char_u32, vsf_tgui_region_t *char_region_ptr)
{
    (void)font_index; (void)char_u32;
    if (char_region_ptr != NULL) {
        char_region_ptr->tLocation.iX = 0;
        char_region_ptr->tLocation.iY = 0;
        char_region_ptr->tSize.iWidth = 8;
        char_region_ptr->tSize.iHeight = 8;
    }
    return g_glyph_alpha;
}

static vsf_err_t fuzz_vfb_ok(void *fb) { (void)fb; return VSF_ERR_NONE; }
static uint32_t fuzz_vfb_cap(void *fb) { (void)fb; return 0u; }
static vsf_err_t fuzz_vfb_layer_ok(void *fb, int layer) { (void)fb; (void)layer; return VSF_ERR_NONE; }
static vsf_err_t fuzz_vfb_layer_cfg(void *fb, int layer, uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                                    int cf, uint_fast8_t alpha, uint32_t dc, void *buf)
{
    (void)fb; (void)layer; (void)x; (void)y; (void)w; (void)h; (void)cf; (void)alpha; (void)dc; (void)buf;
    return VSF_ERR_NONE;
}
static vsf_err_t fuzz_vfb_present(void *fb, int layer, void *buf, vk_disp_fb_present_done_t on_done, void *param)
{
    (void)fb; (void)layer; (void)buf; (void)on_done; (void)param;
    g_disp_presents++;
    return VSF_ERR_NONE;
}

static const vk_disp_fb_drv_t g_fuzz_vfb_drv = {
    .init = fuzz_vfb_ok, .fini = fuzz_vfb_ok, .enable = fuzz_vfb_ok, .disable = fuzz_vfb_ok,
    .capability = fuzz_vfb_cap,
    .layer = {
        .config = fuzz_vfb_layer_cfg, .enable = fuzz_vfb_layer_ok,
        .disable = fuzz_vfb_layer_ok, .present = fuzz_vfb_present,
    },
};

static vk_disp_fb_t g_fuzz_disp_fb = {
    .use_as__vk_disp_t = {
        .param = {
            .drv = &vk_disp_drv_fb, .width = FUZZ_DISP_W, .height = FUZZ_DISP_H, .color = VSF_DISP_COLOR_ARGB8888,
        },
    },
    .buffer = g_fb_guard.fb,
    .drv = &g_fuzz_vfb_drv,
    .fb_num = 2u,
    .layer_color_type = VSF_DISP_COLOR_ARGB8888,
    .layer_area = { .pos = { 0, 0 }, .size = { FUZZ_DISP_W, FUZZ_DISP_H } },
    .layer_alpha = 0xFFu,
};

static void fuzz_guard_init(void)
{
    for (size_t i = 0u; i < FUZZ_CANARY_WORDS; i++) {
        g_fb_guard.front_guard[i] = FUZZ_CANARY_VAL;
        g_fb_guard.mid_guard[i] = FUZZ_CANARY_VAL;
        g_fb_guard.back_guard[i] = FUZZ_CANARY_VAL;
    }
    if (!g_fb_zeroed) {
        memset(g_fb_guard.fb, 0, sizeof(g_fb_guard.fb));
        g_fb_zeroed = true;
    }
    memset(g_fb_guard.pfb, 0, sizeof(g_fb_guard.pfb));
}

static void fuzz_guard_verify(void)
{
    for (size_t i = 0u; i < FUZZ_CANARY_WORDS; i++) {
        VSF_ASSERT(g_fb_guard.front_guard[i] == FUZZ_CANARY_VAL);
        VSF_ASSERT(g_fb_guard.mid_guard[i] == FUZZ_CANARY_VAL);
        VSF_ASSERT(g_fb_guard.back_guard[i] == FUZZ_CANARY_VAL);
    }
}

static void fuzz_pump(void)
{
    int guard = 256;
    while (fuzz_swi_pending[0] && (guard-- > 0)) {
        fuzz_swi_pending[0] = false;
        vsf_evtq_t *old = __vsf_set_cur_evtq(&fuzz_evtqs[0]);
        vsf_evtq_poll(&fuzz_evtqs[0]);
        __vsf_set_cur_evtq(old);
    }
}

static fsm_rt_t fuzz_btn_handler(vsf_tgui_control_t *ctrl, vsf_tgui_msg_t *msg)
{
    (void)ctrl;
    vsf_evt_t evt = msg->use_as__vsf_msgt_msg_t.msg;
    if ((evt == VSF_TGUI_EVT_POINTER_CLICK) || (evt == VSF_TGUI_EVT_KEY_PRESSED)) {
        return (fsm_rt_t)VSF_TGUI_MSG_RT_REFRESH;
    }
    return fsm_rt_cpl;
}

describe_tgui_msgmap(g_fuzz_btn_msgmap,
    tgui_msg_handler(VSF_TGUI_EVT_POINTER_DOWN, fuzz_btn_handler),
    tgui_msg_handler(VSF_TGUI_EVT_POINTER_UP, fuzz_btn_handler),
    tgui_msg_handler(VSF_TGUI_EVT_POINTER_CLICK, fuzz_btn_handler),
    tgui_msg_handler(VSF_TGUI_EVT_KEY_DOWN, fuzz_btn_handler),
    tgui_msg_handler(VSF_TGUI_EVT_KEY_PRESSED, fuzz_btn_handler),
    tgui_msg_handler(VSF_TGUI_EVT_GESTURE_SLIDE, fuzz_btn_handler),
)

static void fuzz_link_siblings(vsf_msgt_node_t *prev_n, vsf_msgt_node_t *next_n)
{
    prev_n->Offset.next = (int16_t)((const uint8_t *)next_n - (const uint8_t *)prev_n);
    next_n->Offset.previous = (int16_t)((const uint8_t *)prev_n - (const uint8_t *)next_n);
}

static void fuzz_init_btn(vsf_tgui_button_t *btn, vsf_msgt_container_t *parent,
                          vsf_tgui_region_t reg, vsf_tgui_v_color_t bg, const char *txt)
{
    vsf_tgui_label_t *lbl = &btn->use_as__vsf_tgui_label_t;
    vsf_tgui_control_t *c = &lbl->use_as__vsf_tgui_control_t;
    c->use_as__vsf_msgt_node_t.id = VSF_TGUI_COMPONENT_ID_BUTTON;
    c->use_as__vsf_msgt_node_t.parent_ptr = parent;
    c->tRegion = reg;
    c->Status.Values.bIsEnabled = true;
    c->Status.Values.bIsVisible = true;
    c->background_color = bg;
    c->tile_trans_rate = 0xFFu;
    c->show_corner_tile = false;
    c->tMSGMap.ptItems = g_fuzz_btn_msgmap;
    c->tMSGMap.chCount = dimof(g_fuzz_btn_msgmap);
    lbl->text_color = VSF_TGUI_COLOR_WHITE;
    lbl->tLabel.tString.pstrText = (VSF_TGUI_CFG_STRING_TYPE *)txt;
    lbl->tLabel.tString.s16_size = (int16_t)strlen(txt);
}

static void fuzz_init_lbl(vsf_tgui_label_t *lbl, vsf_msgt_container_t *parent,
                          vsf_tgui_region_t reg, const char *txt)
{
    vsf_tgui_control_t *c = &lbl->use_as__vsf_tgui_control_t;
    c->use_as__vsf_msgt_node_t.id = VSF_TGUI_COMPONENT_ID_LABEL;
    c->use_as__vsf_msgt_node_t.parent_ptr = parent;
    c->tRegion = reg;
    c->Status.Values.bIsEnabled = true;
    c->Status.Values.bIsVisible = true;
    c->background_color = VSF_TGUI_COLOR_SILVER;
    c->tile_trans_rate = 0xFFu;
    c->show_corner_tile = false;
    lbl->text_color = VSF_TGUI_COLOR_BLACK;
    lbl->tLabel.tString.pstrText = (VSF_TGUI_CFG_STRING_TYPE *)txt;
    lbl->tLabel.tString.s16_size = (int16_t)strlen(txt);
}

static void fuzz_init_panel_tree(fuzz_panel_t *p, vsf_tgui_v_color_t bg_panel)
{
    memset(p, 0, sizeof(*p));
    vsf_tgui_container_t *root_c = &p->use_as__vsf_tgui_panel_t.use_as__vsf_tgui_root_container_t.use_as__vsf_tgui_container_t;
    vsf_msgt_container_t *rmc = &root_c->use_as__vsf_msgt_container_t;
    rmc->use_as__vsf_msgt_node_t.id = VSF_TGUI_COMPONENT_ID_PANEL;
    rmc->use_as__vsf_msgt_node_t.Attribute._.is_container = true;
    rmc->use_as__vsf_msgt_node_t.Attribute._.is_top = true;
    rmc->node_ptr = &p->btnA.use_as__vsf_tgui_label_t.use_as__vsf_tgui_control_t.use_as__vsf_msgt_node_t;
    root_c->tRegion = (vsf_tgui_region_t){ .tLocation = { 0, 0 }, .tSize = { FUZZ_DISP_W, FUZZ_DISP_H } };
    root_c->Status.Values.bIsEnabled = true;
    root_c->Status.Values.bIsVisible = true;
    root_c->background_color = bg_panel;
    root_c->tile_trans_rate = 0xFFu;
    root_c->show_corner_tile = false;

    fuzz_init_btn(&p->btnA, rmc, (vsf_tgui_region_t){ .tLocation = { 0, 0 }, .tSize = { 80, 50 } }, VSF_TGUI_COLOR_RED, "BtnA");
    fuzz_init_btn(&p->btnB, rmc, (vsf_tgui_region_t){ .tLocation = { 150, 0 }, .tSize = { 80, 50 } }, VSF_TGUI_COLOR_GREEN, "BtnB");
    fuzz_init_lbl(&p->lblStatus, rmc, (vsf_tgui_region_t){ .tLocation = { 150, 60 }, .tSize = { 80, 35 } }, "Stat");

    vsf_tgui_container_t *nbox = &p->nested_box.use_as__vsf_tgui_container_t;
    vsf_msgt_container_t *nmc = &nbox->use_as__vsf_msgt_container_t;
    nmc->use_as__vsf_msgt_node_t.id = VSF_TGUI_COMPONENT_ID_CONTAINER;
    nmc->use_as__vsf_msgt_node_t.Attribute._.is_container = true;
    nmc->use_as__vsf_msgt_node_t.parent_ptr = rmc;
    nmc->node_ptr = &p->nested_box.nested_btn.use_as__vsf_tgui_label_t.use_as__vsf_tgui_control_t.use_as__vsf_msgt_node_t;
    nbox->tRegion = (vsf_tgui_region_t){ .tLocation = { 10, 60 }, .tSize = { 130, 90 } };
    nbox->Status.Values.bIsEnabled = true;
    nbox->Status.Values.bIsVisible = true;
    nbox->Status.Values.bIsHideContentInsideContainer = true;
    nbox->background_color = VSF_TGUI_COLOR_NAVY;
    nbox->tile_trans_rate = 0xFFu;
    nbox->show_corner_tile = false;
    fuzz_init_btn(&p->nested_box.nested_btn, nmc, (vsf_tgui_region_t){ .tLocation = { 5, 5 }, .tSize = { 60, 35 } }, VSF_TGUI_COLOR_BLUE, "Nest");
    fuzz_init_lbl(&p->nested_box.nested_lbl, nmc, (vsf_tgui_region_t){ .tLocation = { 70, 5 }, .tSize = { 55, 35 } }, "NLbl");

    vsf_tgui_container_t *dbox = &p->nested_box.deep_box.use_as__vsf_tgui_container_t;
    vsf_msgt_container_t *dmc = &dbox->use_as__vsf_msgt_container_t;
    dmc->use_as__vsf_msgt_node_t.id = VSF_TGUI_COMPONENT_ID_CONTAINER;
    dmc->use_as__vsf_msgt_node_t.Attribute._.is_container = true;
    dmc->use_as__vsf_msgt_node_t.parent_ptr = nmc;
    dmc->node_ptr = &p->nested_box.deep_box.deep_btn.use_as__vsf_tgui_label_t.use_as__vsf_tgui_control_t.use_as__vsf_msgt_node_t;
    dbox->tRegion = (vsf_tgui_region_t){ .tLocation = { 5, 45 }, .tSize = { 120, 40 } };
    dbox->Status.Values.bIsEnabled = true;
    dbox->Status.Values.bIsVisible = true;
    dbox->background_color = VSF_TGUI_COLOR_TEAL;
    dbox->tile_trans_rate = 0xFFu;
    dbox->show_corner_tile = false;
    fuzz_init_btn(&p->nested_box.deep_box.deep_btn, dmc, (vsf_tgui_region_t){ .tLocation = { 10, 5 }, .tSize = { 90, 30 } }, VSF_TGUI_COLOR_PURPLE, "Deep");

    vsf_tgui_container_t *lc = &p->listCtrl.use_as__vsf_tgui_list_t.use_as__vsf_tgui_container_t;
    vsf_msgt_container_t *lmc = &lc->use_as__vsf_msgt_container_t;
    lmc->use_as__vsf_msgt_node_t.id = VSF_TGUI_COMPONENT_ID_LIST;
    lmc->use_as__vsf_msgt_node_t.Attribute._.is_container = true;
    lmc->use_as__vsf_msgt_node_t.parent_ptr = rmc;
    lmc->node_ptr = &p->listCtrl.list.use_as__vsf_tgui_container_t.use_as__vsf_msgt_node_t;
    lc->tRegion = (vsf_tgui_region_t){ .tLocation = { 150, 100 }, .tSize = { 80, 50 } };
    lc->Status.Values.bIsEnabled = true;
    lc->Status.Values.bIsVisible = true;
    lc->background_color = VSF_TGUI_COLOR_GRAY;
    lc->tile_trans_rate = 0xFFu;
    lc->show_corner_tile = false;

    vsf_tgui_container_t *lic = &p->listCtrl.list.use_as__vsf_tgui_container_t;
    vsf_msgt_container_t *limc = &lic->use_as__vsf_msgt_container_t;
    limc->use_as__vsf_msgt_node_t.id = VSF_TGUI_COMPONENT_ID_CONTAINER;
    limc->use_as__vsf_msgt_node_t.Attribute._.is_container = true;
    limc->use_as__vsf_msgt_node_t.parent_ptr = lmc;
    limc->node_ptr = &p->listCtrl.list.item0.use_as__vsf_tgui_label_t.use_as__vsf_tgui_control_t.use_as__vsf_msgt_node_t;
    lic->tRegion = (vsf_tgui_region_t){ .tLocation = { 0, 0 }, .tSize = { 80, 50 } };
    lic->Status.Values.bIsEnabled = true;
    lic->Status.Values.bIsVisible = true;
    lic->Status.Values.bIsTransparent = true;
    lic->ContainerAttribute.bIsAutoSize = true;
    fuzz_init_btn(&p->listCtrl.list.item0, limc, (vsf_tgui_region_t){ .tLocation = { 0, 0 }, .tSize = { 80, 22 } }, VSF_TGUI_COLOR_OLIVE, "I0");
    fuzz_init_btn(&p->listCtrl.list.item1, limc, (vsf_tgui_region_t){ .tLocation = { 0, 25 }, .tSize = { 80, 22 } }, VSF_TGUI_COLOR_MAROON, "I1");
    fuzz_link_siblings(&p->listCtrl.list.item0.use_as__vsf_tgui_label_t.use_as__vsf_tgui_control_t.use_as__vsf_msgt_node_t,
                       &p->listCtrl.list.item1.use_as__vsf_tgui_label_t.use_as__vsf_tgui_control_t.use_as__vsf_msgt_node_t);

    fuzz_link_siblings(&p->btnA.use_as__vsf_tgui_label_t.use_as__vsf_tgui_control_t.use_as__vsf_msgt_node_t,
                       &p->btnB.use_as__vsf_tgui_label_t.use_as__vsf_tgui_control_t.use_as__vsf_msgt_node_t);
    fuzz_link_siblings(&p->btnB.use_as__vsf_tgui_label_t.use_as__vsf_tgui_control_t.use_as__vsf_msgt_node_t,
                       &p->lblStatus.use_as__vsf_tgui_control_t.use_as__vsf_msgt_node_t);
    fuzz_link_siblings(&p->lblStatus.use_as__vsf_tgui_control_t.use_as__vsf_msgt_node_t, &nmc->use_as__vsf_msgt_node_t);
    fuzz_link_siblings(&nmc->use_as__vsf_msgt_node_t, &lmc->use_as__vsf_msgt_node_t);
    fuzz_link_siblings(&p->nested_box.nested_btn.use_as__vsf_tgui_label_t.use_as__vsf_tgui_control_t.use_as__vsf_msgt_node_t,
                       &p->nested_box.nested_lbl.use_as__vsf_tgui_control_t.use_as__vsf_msgt_node_t);
    fuzz_link_siblings(&p->nested_box.nested_lbl.use_as__vsf_tgui_control_t.use_as__vsf_msgt_node_t,
                       &dmc->use_as__vsf_msgt_node_t);
}

static bool ptr_in_panel(const vsf_tgui_control_t *ptr, const fuzz_panel_t *p)
{
    if ((ptr == NULL) || (p == NULL)) {
        return false;
    }
    uintptr_t addr = (uintptr_t)ptr;
    uintptr_t lo = (uintptr_t)p;
    uintptr_t hi = lo + sizeof(*p);
    return (addr >= lo) && (addr < hi);
}

static void fuzz_verify_invariants(void)
{
    fuzz_guard_verify();
    const vsf_tgui_control_t *act = vsf_tgui_actived_control_get(&g_fuzz_gui);
    const vsf_tgui_control_t *pnt = vsf_tgui_pointed_control_get(&g_fuzz_gui);
    VSF_ASSERT((act == NULL) || ptr_in_panel(act, &g_panel0) || ptr_in_panel(act, &g_panel1) || ptr_in_panel(act, g_dyn_panel));
    VSF_ASSERT((pnt == NULL) || ptr_in_panel(pnt, &g_panel0) || ptr_in_panel(pnt, &g_panel1) || ptr_in_panel(pnt, g_dyn_panel));
    VSF_ASSERT((g_fuzz_gui.consumer.param.Activated.previous_ptr == NULL)
            || ptr_in_panel(g_fuzz_gui.consumer.param.Activated.previous_ptr, &g_panel0)
            || ptr_in_panel(g_fuzz_gui.consumer.param.Activated.previous_ptr, &g_panel1)
            || ptr_in_panel(g_fuzz_gui.consumer.param.Activated.previous_ptr, g_dyn_panel));
    VSF_ASSERT((g_fuzz_gui.consumer.param.pointer_above.previous_ptr == NULL)
            || ptr_in_panel(g_fuzz_gui.consumer.param.pointer_above.previous_ptr, &g_panel0)
            || ptr_in_panel(g_fuzz_gui.consumer.param.pointer_above.previous_ptr, &g_panel1)
            || ptr_in_panel(g_fuzz_gui.consumer.param.pointer_above.previous_ptr, g_dyn_panel));
}

static fuzz_panel_t *fuzz_active_panel(void)
{
    const vsf_tgui_root_container_t *root = g_fuzz_gui.consumer.param.root_node_ptr;
    if (root == &g_panel1.use_as__vsf_tgui_panel_t.use_as__vsf_tgui_root_container_t) {
        return &g_panel1;
    }
    if ((g_dyn_panel != NULL) && (root == &g_dyn_panel->use_as__vsf_tgui_panel_t.use_as__vsf_tgui_root_container_t)) {
        return g_dyn_panel;
    }
    return &g_panel0;
}

static vsf_tgui_control_t *fuzz_pick_control(fuzz_panel_t *p, uint8_t sel)
{
    switch (sel % 7u) {
    case 0u: return &p->btnA.use_as__vsf_tgui_label_t.use_as__vsf_tgui_control_t;
    case 1u: return &p->btnB.use_as__vsf_tgui_label_t.use_as__vsf_tgui_control_t;
    case 2u: return &p->nested_box.use_as__vsf_tgui_container_t.use_as__vsf_tgui_control_t;
    case 3u: return &p->nested_box.nested_btn.use_as__vsf_tgui_label_t.use_as__vsf_tgui_control_t;
    case 4u: return &p->nested_box.deep_box.deep_btn.use_as__vsf_tgui_label_t.use_as__vsf_tgui_control_t;
    case 5u: return &p->listCtrl.list.item0.use_as__vsf_tgui_label_t.use_as__vsf_tgui_control_t;
    default: return &p->lblStatus.use_as__vsf_tgui_control_t;
    }
}

static int16_t fuzz_decode_coord(uint8_t hi, uint8_t lo, bool is_x)
{
    uint16_t raw = (uint16_t)(((uint16_t)hi << 8) | lo);
    if ((hi & 0xC0u) == 0u) {
        return (int16_t)(raw % (is_x ? 260u : 180u)) - 10;
    }
    return (int16_t)raw;
}

static void fuzz_reset_env(void)
{
    free(g_dyn_panel);
    g_dyn_panel = NULL;
    memset(fuzz_evtqs, 0, sizeof(fuzz_evtqs));
    memset(fuzz_node_pool, 0, sizeof(fuzz_node_pool));
    memset(fuzz_swi_pending, 0, sizeof(fuzz_swi_pending));
    memset(fuzz_frame_used, 0, sizeof(fuzz_frame_used));
    memset(g_glyph_alpha, 0xAA, sizeof(g_glyph_alpha));
    fuzz_node_free = NULL;
    for (size_t i = 0u; i < dimof(fuzz_node_pool); i++) {
        fuzz_node_pool[i].use_as__vsf_slist_node_t.next = fuzz_node_free;
        fuzz_node_free = &fuzz_node_pool[i];
    }
    g_tick = 1u;
    g_disp_presents = 0u;
    fuzz_guard_init();

    static vsf_kernel_cfg_t kcfg;
    memset(&kcfg, 0, sizeof(kcfg));
    vsf_evtq_init(&fuzz_evtqs[0]);
    vsf_kernel_init(&kcfg);
    vsf_kernel_start();
    fuzz_pump();

    if (g_notifier_registered) {
        vk_input_notifier_unregister(&g_fuzz_notifier);
        g_notifier_registered = false;
    }
    memset(&g_fuzz_gui, 0, sizeof(g_fuzz_gui));
    memset(&g_fuzz_evt_buf, 0, sizeof(g_fuzz_evt_buf));
    memset(&g_fuzz_notifier, 0, sizeof(g_fuzz_notifier));
    fuzz_init_panel_tree(&g_panel0, VSF_TGUI_COLOR_NAVY);
    fuzz_init_panel_tree(&g_panel1, VSF_TGUI_COLOR_OLIVE);

    vsf_tgui_v_bind_disp(&g_fuzz_gui, &g_fuzz_disp_fb.use_as__vk_disp_t, g_fb_guard.pfb, dimof(g_fb_guard.pfb));
    const vsf_tgui_cfg_t cfg = {
        .evt_queue = { .ptr.obj_ptr = g_fuzz_evt_buf, .s32_size = (int32_t)sizeof(g_fuzz_evt_buf) },
        .root_node_ptr = &g_panel0.use_as__vsf_tgui_panel_t.use_as__vsf_tgui_root_container_t,
        .priority = 0,
        .is_ignore_first_refresh = false,
    };
    VSF_ASSERT(vk_tgui_init(&g_fuzz_gui, &cfg) == VSF_ERR_NONE);
    g_fuzz_notifier.mask = (1u << VSF_INPUT_TYPE_TOUCHSCREEN) | (1u << VSF_INPUT_TYPE_KEYBOARD);
    vsf_tgui_input_init(&g_fuzz_gui, &g_fuzz_notifier);
    g_notifier_registered = true;
    fuzz_pump();
    fuzz_verify_invariants();
}

static vsf_tgui_region_t g_fuzz_refresh_region;

static void fuzz_exec_step(const uint8_t s[FUZZ_STEP_BYTES])
{
    uint8_t op = s[0] % 16u;
    int16_t x = fuzz_decode_coord(s[1], s[2], true);
    int16_t y = fuzz_decode_coord(s[3], s[4], false);
    uint8_t idx = s[5] & 3u;
    bool flush_now = ((s[5] & 0x80u) != 0u);
    fuzz_panel_t *ap = fuzz_active_panel();
    vsf_tgui_control_t *ctrl = fuzz_pick_control(ap, s[5] >> 2);

    if (op <= 1u) {
        if (idx < 2u) {
            vsf_tgui_send_touch_evt(&g_fuzz_gui, idx, (vsf_tgui_location_t){ x, y }, (op == 0u), 10);
        }
    } else if (op <= 7u) {
        static const vsf_evt_t ptr_evts[] = {
            VSF_TGUI_EVT_POINTER_DOWN, VSF_TGUI_EVT_POINTER_HOLD,
            VSF_TGUI_EVT_POINTER_UP, VSF_TGUI_EVT_POINTER_CLICK,
            VSF_TGUI_EVT_POINTER_DOUBLE_CLICK, VSF_TGUI_EVT_POINTER_MOVE,
        };
        __vk_tgui_send_touch_evt(&g_fuzz_gui, idx, ptr_evts[op - 2u], (vsf_tgui_location_t){ x, y });
    } else if (op == 8u) {
        static const vsf_evt_t key_evts[] = {
            VSF_TGUI_EVT_KEY_DOWN, VSF_TGUI_EVT_KEY_UP, VSF_TGUI_EVT_KEY_PRESSED,
        };
        static const uint16_t keys[] = {
            VSF_TGUI_KEY_OK, VSF_TGUI_KEY_UP, VSF_TGUI_KEY_DOWN,
            VSF_TGUI_KEY_LEFT, VSF_TGUI_KEY_RIGHT, VSF_TGUI_KEY_CANCEL,
        };
        vsf_tgui_evt_t kevt = {
            .tKeyEvt = {
                .msg = key_evts[s[1] % 3u],
                .hwKeyValue = ((s[2] & 1u) != 0u) ? keys[s[3] % 6u] : (uint16_t)(((uint16_t)s[3] << 8) | s[4]),
            },
        };
        vk_tgui_send_message(&g_fuzz_gui, kevt);
    } else if (op == 9u) {
        __vk_tgui_send_gesture_evt(&g_fuzz_gui, idx, VSF_TGUI_EVT_GESTURE_SLIDE,
                                   (vsf_tgui_location_t){ x, y }, (int32_t)(s[5] * 2));
    } else if (op == 10u) {
        uint8_t mode = s[1] % 3u;
        if (mode == 0u) {
            vk_tgui_set_root_container(&g_fuzz_gui, &g_panel0.use_as__vsf_tgui_panel_t.use_as__vsf_tgui_root_container_t, (s[2] & 1u) != 0u);
        } else if (mode == 1u) {
            vk_tgui_set_root_container(&g_fuzz_gui, &g_panel1.use_as__vsf_tgui_panel_t.use_as__vsf_tgui_root_container_t, (s[2] & 1u) != 0u);
        } else {
            if (g_dyn_panel == NULL) {
                g_dyn_panel = (fuzz_panel_t *)calloc(1u, sizeof(fuzz_panel_t));
                if (g_dyn_panel != NULL) {
                    fuzz_init_panel_tree(g_dyn_panel, VSF_TGUI_COLOR_MAROON);
                }
            }
            if (g_dyn_panel != NULL) {
                vk_tgui_set_root_container(&g_fuzz_gui, &g_dyn_panel->use_as__vsf_tgui_panel_t.use_as__vsf_tgui_root_container_t, true);
            }
        }
        flush_now = true;
    } else if (op == 11u) {
        bool was_dyn = (g_dyn_panel != NULL)
                    && (g_fuzz_gui.consumer.param.root_node_ptr == &g_dyn_panel->use_as__vsf_tgui_panel_t.use_as__vsf_tgui_root_container_t);
        vk_tgui_close_root_container(&g_fuzz_gui);
        fuzz_pump();
        if (was_dyn && (g_fuzz_gui.consumer.param.root_node_ptr == NULL)) {
            VSF_ASSERT(!ptr_in_panel(vsf_tgui_actived_control_get(&g_fuzz_gui), g_dyn_panel));
            VSF_ASSERT(!ptr_in_panel(vsf_tgui_pointed_control_get(&g_fuzz_gui), g_dyn_panel));
            free(g_dyn_panel);
            g_dyn_panel = NULL;
        }
        flush_now = true;
    } else if (op == 12u) {
        uint8_t mut = s[1] % 4u;
        if (mut == 0u) {
            ctrl->Status.Values.bIsVisible = !ctrl->Status.Values.bIsVisible;
        } else if (mut == 1u) {
            ctrl->Status.Values.bIsEnabled = !ctrl->Status.Values.bIsEnabled;
        } else if (mut == 2u) {
            ctrl->Status.Values.bIsHideContentInsideContainer = !ctrl->Status.Values.bIsHideContentInsideContainer;
        } else {
            ctrl->Status.Values.bIsTransparent = !ctrl->Status.Values.bIsTransparent;
        }
        vk_tgui_update_tree(&g_fuzz_gui, (const vsf_tgui_control_t *)ap);
    } else if (op == 13u) {
        g_fuzz_refresh_region = (vsf_tgui_region_t){ .tLocation = { x, y }, .tSize = { (int16_t)(s[1] & 0x7Fu), (int16_t)(s[3] & 0x7Fu) } };
        vk_tgui_refresh_ex(&g_fuzz_gui, ((s[5] & 1u) != 0u) ? ctrl : NULL, ((s[2] & 1u) != 0u) ? &g_fuzz_refresh_region : NULL);
    } else if (op == 14u) {
        vk_tgui_refresh_dirty(&g_fuzz_gui, ctrl);
    } else {
        if ((s[1] & 1u) != 0u) {
            __vk_tgui_send_gesture_evt(&g_fuzz_gui, idx, VSF_TGUI_EVT_GESTURE_WHEEL,
                                       (vsf_tgui_location_t){ 0, y }, 20);
        } else {
            vsf_tgui_low_level_refresh_ready(&g_fuzz_gui);
        }
    }

    if (flush_now) {
        fuzz_pump();
    }
    fuzz_verify_invariants();
}

int fuzz_tgui_run_bytes(const uint8_t *data, size_t size)
{
    fuzz_reset_env();
    if ((data != NULL) && (size >= FUZZ_STEP_BYTES)) {
        size_t steps = size / FUZZ_STEP_BYTES;
        if (steps > FUZZ_MAX_STEPS) {
            steps = FUZZ_MAX_STEPS;
        }
        for (size_t i = 0u; i < steps; i++) {
            fuzz_exec_step(data + (i * FUZZ_STEP_BYTES));
        }
        fuzz_pump();
        fuzz_verify_invariants();
    }
    free(g_dyn_panel);
    g_dyn_panel = NULL;
    return 0;
}

#ifdef VSF_FUZZ_LIBFUZZER
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    return fuzz_tgui_run_bytes(data, size);
}
#endif

static uint32_t fuzz_xorshift32(uint32_t *state)
{
    uint32_t v = *state;
    v = (v == 0u) ? 0x9E3779B9u : v;
    v ^= v << 13;
    v ^= v >> 17;
    v ^= v << 5;
    *state = v;
    return v;
}

static void run_case_curated_seeds(vsf_test_ctx_t *ctx)
{
    /* Seed 0: direct POINTER_DOWN at (170, 20) on btnB with stale (0, 0), then UP/CLICK */
    static const uint8_t seed_pointer_down[] = {
        0, 0, 170, 0, 20, 0,
        1, 0, 170, 0, 20, 0,
    };
    VSF_TEST_ASSERT_EQ_CTX(ctx, fuzz_tgui_run_bytes(seed_pointer_down, sizeof(seed_pointer_down)), 0);
    VSF_TEST_ASSERT_CTX(ctx, vsf_tgui_actived_control_get(&g_fuzz_gui) ==
                             (const vsf_tgui_control_t *)&g_panel0.btnB);

    /* Seed 1: heap panel open, pointer down, depose + free, switch back to panel0 + key/gesture */
    static const uint8_t seed_heap_depose[] = {
        10, 2, 0, 0, 0, 0,
        0, 0, 20, 0, 20, 0x80u,
        1, 0, 20, 0, 20, 0x80u,
        11, 0, 0, 0, 0, 0,
        10, 0, 1, 0, 0, 0,
        8, 2, 1, 0, 0, 0x80u,
        9, 0, 12, 0, 244, 0x80u,
    };
    VSF_TEST_ASSERT_EQ_CTX(ctx, fuzz_tgui_run_bytes(seed_heap_depose, sizeof(seed_heap_depose)), 0);
    VSF_TEST_ASSERT_CTX(ctx, g_dyn_panel == NULL);

    /* Seed 2: negative/OOB coordinates, OOB finger idx=3, rapid hide/disable mid-hold, nested refresh */
    static const uint8_t seed_oob_edge[] = {
        7, 0xFF, 0xF0, 0xFF, 0xF0, 3 | 0x80u,
        2, 0xFF, 0xF0, 0xFF, 0xF0, 3 | 0x80u,
        0, 0, 25, 0, 115, 0x80u,
        12, 0, 0, 0, 0, (4 << 2),
        12, 1, 0, 0, 0, (4 << 2) | 0x80u,
        3, 0, 30, 0, 118, 0x80u,
        13, 20, 1, 20, 1, (4 << 2) | 1 | 0x80u,
        14, 0, 0, 0, 0, (3 << 2) | 0x80u,
    };
    VSF_TEST_ASSERT_EQ_CTX(ctx, fuzz_tgui_run_bytes(seed_oob_edge, sizeof(seed_oob_edge)), 0);
    VSF_TEST_ASSERT_CTX(ctx, g_disp_presents >= 1u);
}

static void run_case_prng_corpus_replay(vsf_test_ctx_t *ctx)
{
    uint8_t buf[FUZZ_STEP_BYTES * 24u];
    uint32_t rng = 0x54475549u;
    for (uint32_t iter = 0u; iter < FUZZ_REPLAY_ITERS; iter++) {
        size_t len = (1u + (fuzz_xorshift32(&rng) % 24u)) * FUZZ_STEP_BYTES;
        for (size_t i = 0u; i < len; i++) {
            buf[i] = (uint8_t)(fuzz_xorshift32(&rng) & 0xFFu);
        }
        VSF_TEST_ASSERT_EQ_CTX(ctx, fuzz_tgui_run_bytes(buf, len), 0);
    }
}

static void __test_tgui_fuzz_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    (void)inst;
    (void)kv;
    switch (case_idx) {
    case 0u:
        run_case_curated_seeds(ctx);
        break;
    case 1u:
        run_case_prng_corpus_replay(ctx);
        break;
    default:
        VSF_TEST_ASSERT_CTX(ctx, false);
        break;
    }
}

const vsf_test_suite_t vsf_test_ui_tgui_fuzz_replay = {
    .name          = "fuzz.replay.tgui",
    .tags          = "integration,ui,tgui,fuzz",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 2u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __test_tgui_fuzz_run,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_ui_tgui_fuzz_replay);

#endif /* VSF_USE_TEST == ENABLED */
