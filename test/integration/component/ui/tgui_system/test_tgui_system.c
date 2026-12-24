#include "tgui_system_priv.h"

extern void __vsf_kernel_os_start(void);
extern void __vsf_kernel_os_run_priority(vsf_prio_t priority);

static sys_fb_guarded_t g_fb_guard;
static vsf_tgui_evt_t g_evt_buf[16];

sys_panel_t g_panel0;
sys_panel_t g_panel1;
sys_panel_t *g_dyn_panel = NULL;

sys_panel_stats_t g_stats0;
sys_panel_stats_t g_stats1;
sys_panel_stats_t g_stats_dyn;
sys_disp_obs_t g_disp_obs;
sys_state_t g_sys;

static const uint8_t g_glyph_8x8[8] = {
    0x00, 0x3C, 0x42, 0x7E, 0x42, 0x42, 0x42, 0x00,
};
static uint8_t g_glyph_alpha[64];

void tgui_sys_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "TGUI_SYS ASSERT FAIL %s:%d: %s\n", file, line, expr);
    fflush(stderr);
    abort();
}

bool vsf_driver_init(void)
{
    return true;
}

int __vsf_arch_trace(int level, const char *format, ...)
{
    (void)level;
    (void)format;
    return 0;
}

uint8_t vsf_tgui_font_get_char_width(const uint8_t font_index, uint32_t char_u32)
{
    (void)font_index;
    (void)char_u32;
    return 8;
}

uint8_t vsf_tgui_font_get_char_height(const uint8_t font_index)
{
    (void)font_index;
    return 8;
}

void vsf_tgui_font_release_char(const uint8_t font_index, uint32_t char_u32, void *bitmap)
{
    (void)font_index;
    (void)char_u32;
    (void)bitmap;
}

void *vsf_tgui_font_get_char(const uint8_t font_index, uint32_t char_u32, vsf_tgui_region_t *char_region_ptr)
{
    (void)font_index;
    (void)char_u32;
    if (char_region_ptr != NULL) {
        char_region_ptr->tLocation.iX = 0;
        char_region_ptr->tLocation.iY = 0;
        char_region_ptr->tSize.iWidth = 8;
        char_region_ptr->tSize.iHeight = 8;
    }
    for (int r = 0; r < 8; r++) {
        for (int c = 0; c < 8; c++) {
            g_glyph_alpha[r * 8 + c] = (g_glyph_8x8[r] & (1u << (7 - c))) ? 0xFFu : 0x00u;
        }
    }
    return g_glyph_alpha;
}

static void sys_lock(void)
{
#ifdef __WIN__
    EnterCriticalSection(&g_sys.lock);
#else
    pthread_mutex_lock(&g_sys.lock);
#endif
}

static void sys_unlock(void)
{
#ifdef __WIN__
    LeaveCriticalSection(&g_sys.lock);
#else
    pthread_mutex_unlock(&g_sys.lock);
#endif
}

static void sys_sleep_ms(uint32_t ms)
{
#ifdef __WIN__
    Sleep(ms);
#else
    usleep((useconds_t)ms * 1000u);
#endif
}

static void sys_guards_init(void)
{
    for (size_t i = 0u; i < SYS_CANARY_WORDS; i++) {
        g_fb_guard.front_guard[i] = SYS_CANARY_VAL;
        g_fb_guard.mid_guard[i] = SYS_CANARY_VAL;
        g_fb_guard.back_guard[i] = SYS_CANARY_VAL;
    }
    memset(g_fb_guard.fb, 0, sizeof(g_fb_guard.fb));
    memset(g_fb_guard.pfb, 0, sizeof(g_fb_guard.pfb));
}

void sys_verify_guards(vsf_test_ctx_t *ctx)
{
    for (size_t i = 0u; i < SYS_CANARY_WORDS; i++) {
        VSF_TEST_ASSERT_EQ_CTX(ctx, g_fb_guard.front_guard[i], SYS_CANARY_VAL);
        VSF_TEST_ASSERT_EQ_CTX(ctx, g_fb_guard.mid_guard[i], SYS_CANARY_VAL);
        VSF_TEST_ASSERT_EQ_CTX(ctx, g_fb_guard.back_guard[i], SYS_CANARY_VAL);
    }
}

static vsf_err_t vfb_init(void *fb)
{
    (void)fb;
    g_disp_obs.init_calls++;
    return VSF_ERR_NONE;
}

static vsf_err_t vfb_fini(void *fb) { (void)fb; return VSF_ERR_NONE; }
static vsf_err_t vfb_enable(void *fb) { (void)fb; return VSF_ERR_NONE; }
static vsf_err_t vfb_disable(void *fb) { (void)fb; return VSF_ERR_NONE; }
static uint32_t vfb_capability(void *fb) { (void)fb; return 0u; }

static vsf_err_t vfb_layer_config(void *fb, int layer, uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                                  int color_format, uint_fast8_t alpha, uint32_t default_color,
                                  void *initial_pixel_buffer)
{
    (void)fb; (void)layer; (void)x; (void)y; (void)w; (void)h;
    (void)color_format; (void)alpha; (void)default_color;
    g_disp_obs.config_calls++;
    g_disp_obs.last_front_buf = (const uint32_t *)initial_pixel_buffer;
    return VSF_ERR_NONE;
}

static vsf_err_t vfb_layer_enable(void *fb, int layer) { (void)fb; (void)layer; return VSF_ERR_NONE; }
static vsf_err_t vfb_layer_disable(void *fb, int layer) { (void)fb; (void)layer; return VSF_ERR_NONE; }

static vsf_err_t vfb_layer_present(void *fb, int layer, void *pixel_buffer,
                                   vk_disp_fb_present_done_t on_done, void *param)
{
    (void)fb; (void)layer; (void)on_done; (void)param;
    const uint32_t *px = (const uint32_t *)pixel_buffer;
    g_disp_obs.present_calls++;
    g_disp_obs.last_front_buf = px;
    g_disp_obs.sample_btnA = px[30u * SYS_DISP_W + 30u];
    g_disp_obs.sample_btnB = px[30u * SYS_DISP_W + 150u];
    g_disp_obs.sample_clip_in = px[120u * SYS_DISP_W + 60u];
    g_disp_obs.sample_clip_left = px[120u * SYS_DISP_W + 5u];
    g_disp_obs.sample_clip_right = px[120u * SYS_DISP_W + 115u];
    return VSF_ERR_NONE;
}

static const vk_disp_fb_drv_t g_vfb_drv = {
    .init       = vfb_init,
    .fini       = vfb_fini,
    .enable     = vfb_enable,
    .disable    = vfb_disable,
    .capability = vfb_capability,
    .layer = {
        .config  = vfb_layer_config,
        .enable  = vfb_layer_enable,
        .disable = vfb_layer_disable,
        .present = vfb_layer_present,
    },
};

static sys_panel_stats_t *stats_for_ctrl(const vsf_tgui_control_t *ctrl)
{
    const vsf_tgui_root_container_t *top = vk_tgui_control_get_top(ctrl);
    if (top == &g_panel0.use_as__vsf_tgui_panel_t.use_as__vsf_tgui_root_container_t) {
        return &g_stats0;
    }
    if (top == &g_panel1.use_as__vsf_tgui_panel_t.use_as__vsf_tgui_root_container_t) {
        return &g_stats1;
    }
    if ((g_dyn_panel != NULL) && (top == &g_dyn_panel->use_as__vsf_tgui_panel_t.use_as__vsf_tgui_root_container_t)) {
        return &g_stats_dyn;
    }
    return NULL;
}

static fsm_rt_t on_btn_key_evt(const sys_panel_t *panel, sys_panel_stats_t *st,
                               bool is_a, bool is_b, vsf_evt_t evt, const vsf_tgui_key_evt_t *kevt)
{
    if (is_a) {
        st->btnA_last_key = kevt->hwKeyValue;
        if (evt == VSF_TGUI_EVT_KEY_DOWN) {
            st->btnA_key_down++;
        } else if (evt == VSF_TGUI_EVT_KEY_UP) {
            st->btnA_key_up++;
        } else if (evt == VSF_TGUI_EVT_KEY_PRESSED) {
            st->btnA_key_pressed++;
            if ((kevt->hwKeyValue == VSF_TGUI_KEY_RIGHT) || (kevt->hwKeyValue == VSF_TGUI_KEY_DOWN)) {
                vsf_tgui_control_set_active((const vsf_tgui_control_t *)&panel->btnB);
                return fsm_rt_cpl;
            }
            return (fsm_rt_t)VSF_TGUI_MSG_RT_REFRESH;
        }
    } else if (is_b && (evt == VSF_TGUI_EVT_KEY_PRESSED)) {
        st->btnB_key_pressed++;
        if (kevt->hwKeyValue == VSF_TGUI_KEY_LEFT) {
            vsf_tgui_control_set_active((const vsf_tgui_control_t *)&panel->btnA);
            return fsm_rt_cpl;
        }
        return (fsm_rt_t)VSF_TGUI_MSG_RT_REFRESH;
    }
    return fsm_rt_cpl;
}

static fsm_rt_t on_btn_evt(vsf_tgui_control_t *ctrl, vsf_tgui_msg_t *msg)
{
    const vsf_tgui_root_container_t *top = vk_tgui_control_get_top(ctrl);
    const sys_panel_t *panel = (const sys_panel_t *)top;
    sys_panel_stats_t *st = stats_for_ctrl(ctrl);
    vsf_evt_t evt = msg->use_as__vsf_msgt_msg_t.msg;
    bool is_a = (panel != NULL) && (ctrl == (const vsf_tgui_control_t *)&panel->btnA);
    bool is_b = (panel != NULL) && (ctrl == (const vsf_tgui_control_t *)&panel->btnB);
    bool is_clip = (panel != NULL) && (ctrl == (const vsf_tgui_control_t *)&panel->nested_box.clip_btn);

    if (st == NULL) {
        return fsm_rt_cpl;
    }
    if (evt == VSF_TGUI_EVT_POINTER_DOWN) {
        if (is_a) { st->btnA_down++; }
        else if (is_b) { st->btnB_down++; }
        else if (is_clip) { st->clip_btn_down++; }
    } else if (evt == VSF_TGUI_EVT_POINTER_CLICK) {
        if (is_a) {
            st->btnA_click++;
        } else if (is_b) {
            st->btnB_click++;
            if (st->btnB_close_on_click && (top->gui_ptr != NULL)) {
                vk_tgui_close_root_container(top->gui_ptr);
                return fsm_rt_cpl;
            }
        } else if (is_clip) {
            st->clip_btn_click++;
        }
        return (fsm_rt_t)VSF_TGUI_MSG_RT_REFRESH;
    } else if ((evt == VSF_TGUI_EVT_GET_ACTIVE) && is_b) {
        st->btnB_active++;
    } else if ((evt == VSF_TGUI_EVT_LOST_ACTIVE) && is_b) {
        st->btnB_lost_active++;
    } else if ((evt == VSF_TGUI_EVT_KEY_DOWN) || (evt == VSF_TGUI_EVT_KEY_UP) || (evt == VSF_TGUI_EVT_KEY_PRESSED)) {
        return on_btn_key_evt(panel, st, is_a, is_b, evt, (const vsf_tgui_key_evt_t *)msg);
    } else if ((evt == VSF_TGUI_EVT_GESTURE_SLIDE) && is_a) {
        const vsf_tgui_gesture_evt_t *gevt = (const vsf_tgui_gesture_evt_t *)msg;
        st->btnA_gesture_slide++;
        st->btnA_slide_dx = gevt->delta.use_as__vsf_tgui_location_t.iX;
        st->btnA_slide_dy = gevt->delta.use_as__vsf_tgui_location_t.iY;
    }
    return fsm_rt_cpl;
}

static fsm_rt_t on_panel_evt(vsf_tgui_control_t *ctrl, vsf_tgui_msg_t *msg)
{
    if (msg->use_as__vsf_msgt_msg_t.msg == VSF_TGUI_EVT_ON_DEPOSE) {
        if (ctrl == (const vsf_tgui_control_t *)&g_panel0) {
            g_stats0.panel_depose++;
        } else if (ctrl == (const vsf_tgui_control_t *)&g_panel1) {
            g_stats1.panel_depose++;
        } else if (ctrl == (const vsf_tgui_control_t *)g_dyn_panel) {
            g_stats_dyn.panel_depose++;
        }
    }
    return fsm_rt_cpl;
}

describe_tgui_msgmap(g_panel_msgmap,
    tgui_msg_handler(VSF_TGUI_EVT_ON_DEPOSE, on_panel_evt),
)

describe_tgui_msgmap(g_btn_msgmap,
    tgui_msg_handler(VSF_TGUI_EVT_POINTER_DOWN, on_btn_evt),
    tgui_msg_handler(VSF_TGUI_EVT_POINTER_CLICK, on_btn_evt),
    tgui_msg_handler(VSF_TGUI_EVT_GET_ACTIVE, on_btn_evt),
    tgui_msg_handler(VSF_TGUI_EVT_LOST_ACTIVE, on_btn_evt),
    tgui_msg_handler(VSF_TGUI_EVT_KEY_DOWN, on_btn_evt),
    tgui_msg_handler(VSF_TGUI_EVT_KEY_UP, on_btn_evt),
    tgui_msg_handler(VSF_TGUI_EVT_KEY_PRESSED, on_btn_evt),
    tgui_msg_handler(VSF_TGUI_EVT_GESTURE_SLIDE, on_btn_evt),
)

static void init_btn_fields(vsf_tgui_button_t *btn, vsf_msgt_container_t *parent,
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
    c->tMSGMap.ptItems = g_btn_msgmap;
    c->tMSGMap.chCount = dimof(g_btn_msgmap);
    lbl->text_color = VSF_TGUI_COLOR_WHITE;
    lbl->tLabel.tString.pstrText = (VSF_TGUI_CFG_STRING_TYPE *)txt;
    lbl->tLabel.tString.s16_size = (int16_t)strlen(txt);
}

void init_sys_panel(sys_panel_t *p, vsf_tgui_v_color_t bg_panel, const char *text_a, const char *text_b)
{
    memset(p, 0, sizeof(*p));
    vsf_tgui_container_t *rc = &p->use_as__vsf_tgui_panel_t.use_as__vsf_tgui_root_container_t.use_as__vsf_tgui_container_t;
    vsf_msgt_container_t *mc = &rc->use_as__vsf_msgt_container_t;
    mc->use_as__vsf_msgt_node_t.id = VSF_TGUI_COMPONENT_ID_PANEL;
    mc->use_as__vsf_msgt_node_t.Attribute._.is_container = true;
    mc->use_as__vsf_msgt_node_t.Attribute._.is_top = true;
    mc->node_ptr = &p->btnA.use_as__vsf_tgui_label_t.use_as__vsf_tgui_control_t.use_as__vsf_msgt_node_t;
    rc->tRegion = (vsf_tgui_region_t){ .tLocation = { 0, 0 }, .tSize = { SYS_DISP_W, SYS_DISP_H } };
    rc->Status.Values.bIsEnabled = true;
    rc->Status.Values.bIsVisible = true;
    rc->background_color = bg_panel;
    rc->tile_trans_rate = 0xFFu;
    rc->show_corner_tile = false;
    rc->tMSGMap.ptItems = g_panel_msgmap;
    rc->tMSGMap.chCount = dimof(g_panel_msgmap);

    init_btn_fields(&p->btnA, mc, (vsf_tgui_region_t){ .tLocation = { 0, 0 }, .tSize = { 100, 80 } }, SYS_COLOR_BTNA, text_a);
    init_btn_fields(&p->btnB, mc, (vsf_tgui_region_t){ .tLocation = { 120, 0 }, .tSize = { 100, 80 } }, SYS_COLOR_BTNB, text_b);

    vsf_tgui_container_t *nb = &p->nested_box.use_as__vsf_tgui_container_t;
    vsf_msgt_container_t *nbm = &nb->use_as__vsf_msgt_container_t;
    nbm->use_as__vsf_msgt_node_t.id = VSF_TGUI_COMPONENT_ID_CONTAINER;
    nbm->use_as__vsf_msgt_node_t.Attribute._.is_container = true;
    nbm->use_as__vsf_msgt_node_t.parent_ptr = mc;
    nbm->node_ptr = &p->nested_box.clip_btn.use_as__vsf_tgui_label_t.use_as__vsf_tgui_control_t.use_as__vsf_msgt_node_t;
    nb->tRegion = (vsf_tgui_region_t){ .tLocation = { 10, 90 }, .tSize = { 100, 60 } };
    nb->Status.Values.bIsEnabled = true;
    nb->Status.Values.bIsVisible = true;
    nb->Status.Values.bIsHideContentInsideContainer = false;
    nb->background_color = SYS_COLOR_NESTBOX;
    nb->tile_trans_rate = 0xFFu;
    nb->show_corner_tile = false;

    init_btn_fields(&p->nested_box.clip_btn, nbm,
                    (vsf_tgui_region_t){ .tLocation = { -10, 10 }, .tSize = { 130, 40 } },
                    SYS_COLOR_CLIP_BTN, "Clip");

    vsf_msgt_node_t *na = &p->btnA.use_as__vsf_tgui_label_t.use_as__vsf_tgui_control_t.use_as__vsf_msgt_node_t;
    vsf_msgt_node_t *nb_node = &p->btnB.use_as__vsf_tgui_label_t.use_as__vsf_tgui_control_t.use_as__vsf_msgt_node_t;
    vsf_msgt_node_t *nbox = &nbm->use_as__vsf_msgt_node_t;
    na->Offset.next = (int16_t)((const uint8_t *)nb_node - (const uint8_t *)na);
    nb_node->Offset.previous = (int16_t)((const uint8_t *)na - (const uint8_t *)nb_node);
    nb_node->Offset.next = (int16_t)((const uint8_t *)nbox - (const uint8_t *)nb_node);
    nbox->Offset.previous = (int16_t)((const uint8_t *)nb_node - (const uint8_t *)nbox);
}

static void sys_capture_snapshot(void)
{
    g_sys.snap_actived = vsf_tgui_actived_control_get(&g_sys.gui);
    g_sys.snap_pointed = vsf_tgui_pointed_control_get(&g_sys.gui);
    g_sys.snap_root = (g_sys.snap_actived != NULL)
        ? vk_tgui_control_get_top(g_sys.snap_actived)
        : NULL;
    const vsf_tgui_location_t *loc = vsf_tgui_get_pointer_location(&g_sys.gui, 0);
    g_sys.snap_has_loc0 = (loc != NULL);
    if (loc != NULL) {
        g_sys.snap_loc0 = *loc;
    }
    g_sys.snap_present_calls = g_disp_obs.present_calls;
    g_sys.snap_pxA = g_disp_obs.sample_btnA;
    g_sys.snap_pxB = g_disp_obs.sample_btnB;
    g_sys.snap_px_clip_in = g_disp_obs.sample_clip_in;
    g_sys.snap_px_clip_left = g_disp_obs.sample_clip_left;
    g_sys.snap_px_clip_right = g_disp_obs.sample_clip_right;
}

static void sys_exec_pending_cmd(void)
{
    if (g_sys.cmd == SYS_CMD_SET_ROOT) {
        vk_tgui_set_root_container(&g_sys.gui, g_sys.cmd_root, g_sys.cmd_refresh);
    } else if (g_sys.cmd == SYS_CMD_CLOSE_ROOT) {
        vk_tgui_close_root_container(&g_sys.gui);
    } else if (g_sys.cmd == SYS_CMD_REFRESH) {
        vk_tgui_refresh(&g_sys.gui);
    } else if (g_sys.cmd == SYS_CMD_TOUCH) {
        if ((g_sys.cmd_x < 0) || (g_sys.cmd_y < 0)) {
            vsf_tgui_send_touch_evt(&g_sys.gui, 0u,
                                    (vsf_tgui_location_t){ g_sys.cmd_x, g_sys.cmd_y },
                                    g_sys.cmd_down, g_sys.cmd_down ? 0u : 10u);
        } else {
            vk_touchscreen_evt_t ts_evt = { 0 };
            ts_evt.use_as__vk_input_evt_t.duration = g_sys.cmd_down ? 0u : 10u;
            ts_evt.info.width = SYS_DISP_W;
            ts_evt.info.height = SYS_DISP_H;
            vsf_input_touchscreen_set(&ts_evt, 0u, g_sys.cmd_down, g_sys.cmd_down ? 100u : 0u,
                                      (uint16_t)g_sys.cmd_x, (uint16_t)g_sys.cmd_y);
            vsf_input_on_evt(VSF_INPUT_TYPE_TOUCHSCREEN, &ts_evt.use_as__vk_input_evt_t);
        }
    } else if (g_sys.cmd == SYS_CMD_KEY) {
        vk_keyboard_evt_t kb_evt = { 0 };
        vsf_input_keyboard_set(&kb_evt, g_sys.cmd_key, g_sys.cmd_down, 0);
        vsf_input_on_evt(VSF_INPUT_TYPE_KEYBOARD, &kb_evt.use_as__vk_input_evt_t);
    } else if ((g_sys.cmd == SYS_CMD_MUTATE_CTRL) && (g_sys.cmd_ctrl != NULL)) {
        g_sys.cmd_ctrl->Status.Values.bIsVisible = g_sys.cmd_visible;
        g_sys.cmd_ctrl->Status.Values.bIsEnabled = g_sys.cmd_enabled;
        const vsf_tgui_root_container_t *top = vk_tgui_control_get_top(g_sys.cmd_ctrl);
        if (top != NULL) {
            vk_tgui_update_tree(&g_sys.gui, (const vsf_tgui_control_t *)top);
        }
    }
}

static vk_disp_fb_t g_disp_fb = {
    .use_as__vk_disp_t = {
        .param = {
            .drv    = &vk_disp_drv_fb,
            .width  = SYS_DISP_W,
            .height = SYS_DISP_H,
            .color  = VSF_DISP_COLOR_ARGB8888,
        },
    },
    .buffer           = g_fb_guard.fb,
    .drv              = &g_vfb_drv,
    .fb_num           = 2u,
    .layer_color_type = VSF_DISP_COLOR_ARGB8888,
    .layer_area       = { .pos = { 0, 0 }, .size = { SYS_DISP_W, SYS_DISP_H } },
    .layer_alpha      = 0xFFu,
};

static void sys_eda_evthandler(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_INIT) {
        vsf_tgui_v_bind_disp(&g_sys.gui, &g_disp_fb.use_as__vk_disp_t, g_fb_guard.pfb, dimof(g_fb_guard.pfb));
        const vsf_tgui_cfg_t cfg = {
            .evt_queue = { .ptr.obj_ptr = g_evt_buf, .s32_size = (int32_t)sizeof(g_evt_buf) },
            .root_node_ptr = &g_panel0.use_as__vsf_tgui_panel_t.use_as__vsf_tgui_root_container_t,
            .priority = vsf_prio_0,
            .is_ignore_first_refresh = false,
        };
        vsf_err_t err = vk_tgui_init(&g_sys.gui, &cfg);
        VSF_ASSERT(err == VSF_ERR_NONE);
        g_sys.notifier.mask = (1u << VSF_INPUT_TYPE_TOUCHSCREEN) | (1u << VSF_INPUT_TYPE_KEYBOARD);
        vsf_tgui_input_init(&g_sys.gui, &g_sys.notifier);

        sys_lock();
        g_sys.booted = true;
        sys_unlock();
        vsf_teda_set_timer_ms(2u);
        return;
    }

    if (evt == VSF_EVT_TIMER) {
        bool quit = false;
        sys_lock();
        if (g_sys.cmd == SYS_CMD_QUIT) {
            quit = true;
        } else if (g_sys.cmd_pending) {
            if (g_sys.cmd_wait_ticks == 0u) {
                sys_exec_pending_cmd();
                g_sys.cmd_wait_ticks = 3u;
            } else if (--g_sys.cmd_wait_ticks == 0u) {
                sys_capture_snapshot();
                g_sys.cmd_pending = false;
                g_sys.cmd_ack = true;
            }
        }
        if (quit) {
            g_sys.stopped = true;
        }
        sys_unlock();
        if (!quit) {
            vsf_teda_set_timer_ms(2u);
        }
    }
}

static void sys_run_kernel_loop(void)
{
    __vsf_kernel_os_start();
    g_sys.eda.fn.evthandler = sys_eda_evthandler;
    vsf_err_t err = vsf_teda_init(&g_sys.eda, vsf_prio_0);
    VSF_ASSERT(err == VSF_ERR_NONE);

    for (;;) {
        sys_lock();
        bool stopped = g_sys.stopped;
        sys_unlock();
        if (stopped) {
            break;
        }
        __vsf_kernel_os_run_priority(vsf_prio_0);
        sys_lock();
        stopped = g_sys.stopped;
        sys_unlock();
        if (stopped) {
            break;
        }
        vsf_arch_sleep(0);
    }
}

#ifdef __WIN__
static DWORD WINAPI sys_kernel_thread(LPVOID param) { (void)param; sys_run_kernel_loop(); return 0; }
#else
static void *sys_kernel_thread(void *param) { (void)param; sys_run_kernel_loop(); return NULL; }
#endif

static void sys_wait_cmd_ack(void)
{
    for (uint32_t i = 0u; i < 1000u; i++) {
        sys_lock();
        bool ack = g_sys.cmd_ack;
        sys_unlock();
        if (ack) {
            return;
        }
        sys_sleep_ms(1u);
    }
    abort();
}

void sys_send_cmd_sync(sys_cmd_t cmd, vsf_tgui_root_container_t *root, bool refresh,
                       int16_t x, int16_t y, bool down)
{
    sys_lock();
    g_sys.cmd = cmd;
    g_sys.cmd_root = root;
    g_sys.cmd_refresh = refresh;
    g_sys.cmd_x = x;
    g_sys.cmd_y = y;
    g_sys.cmd_down = down;
    g_sys.cmd_wait_ticks = 0u;
    g_sys.cmd_ack = false;
    g_sys.cmd_pending = true;
    sys_unlock();
    sys_wait_cmd_ack();
}

void sys_send_key_sync(uint16_t keycode, bool is_down)
{
    sys_lock();
    g_sys.cmd = SYS_CMD_KEY;
    g_sys.cmd_key = keycode;
    g_sys.cmd_down = is_down;
    g_sys.cmd_wait_ticks = 0u;
    g_sys.cmd_ack = false;
    g_sys.cmd_pending = true;
    sys_unlock();
    sys_wait_cmd_ack();
}

void sys_mutate_ctrl_sync(vsf_tgui_control_t *ctrl, bool visible, bool enabled)
{
    sys_lock();
    g_sys.cmd = SYS_CMD_MUTATE_CTRL;
    g_sys.cmd_ctrl = ctrl;
    g_sys.cmd_visible = visible;
    g_sys.cmd_enabled = enabled;
    g_sys.cmd_wait_ticks = 0u;
    g_sys.cmd_ack = false;
    g_sys.cmd_pending = true;
    sys_unlock();
    sys_wait_cmd_ack();
}

void sys_ensure_booted(void)
{
    if (g_sys.booted) {
        return;
    }
    memset(&g_sys, 0, sizeof(g_sys));
    memset(&g_disp_obs, 0, sizeof(g_disp_obs));
    memset(&g_stats0, 0, sizeof(g_stats0));
    memset(&g_stats1, 0, sizeof(g_stats1));
    memset(&g_stats_dyn, 0, sizeof(g_stats_dyn));
    sys_guards_init();
    init_sys_panel(&g_panel0, SYS_COLOR_PANEL0, "A0", "B0");
    init_sys_panel(&g_panel1, SYS_COLOR_PANEL1, "A1", "B1");

#ifdef __WIN__
    InitializeCriticalSection(&g_sys.lock);
    g_sys.thread = CreateThread(NULL, 0, sys_kernel_thread, NULL, 0, NULL);
    VSF_ASSERT(g_sys.thread != NULL);
#else
    pthread_mutex_init(&g_sys.lock, NULL);
    int rc = pthread_create(&g_sys.thread, NULL, sys_kernel_thread, NULL);
    VSF_ASSERT(rc == 0);
#endif

    for (uint32_t i = 0u; i < 1000u; i++) {
        sys_lock();
        bool booted = g_sys.booted;
        sys_unlock();
        if (booted) {
            break;
        }
        sys_sleep_ms(1u);
    }
    VSF_ASSERT(g_sys.booted);
    sys_send_cmd_sync(SYS_CMD_NONE, NULL, false, 0, 0, false);
}

void tgui_system_shutdown(void)
{
    if (!g_sys.booted) {
        return;
    }
    sys_lock();
    g_sys.cmd = SYS_CMD_QUIT;
    sys_unlock();
    vsf_arch_wakeup();

    for (uint32_t i = 0u; i < 1000u; i++) {
        sys_lock();
        bool stopped = g_sys.stopped;
        sys_unlock();
        if (stopped) {
            break;
        }
        sys_sleep_ms(1u);
    }

#ifdef __WIN__
    WaitForSingleObject(g_sys.thread, 2000u);
    CloseHandle(g_sys.thread);
    g_sys.thread = NULL;
    DeleteCriticalSection(&g_sys.lock);
#else
    pthread_join(g_sys.thread, NULL);
    pthread_mutex_destroy(&g_sys.lock);
#endif
    free(g_dyn_panel);
    g_dyn_panel = NULL;
    g_sys.booted = false;
}

static void run_e2e_pointer_down_click_and_render(vsf_test_ctx_t *ctx)
{
    sys_ensure_booted();
    sys_verify_guards(ctx);

    VSF_TEST_ASSERT_CTX(ctx, g_disp_obs.init_calls >= 1u);
    VSF_TEST_ASSERT_CTX(ctx, g_disp_obs.config_calls >= 1u);
    VSF_TEST_ASSERT_CTX(ctx, g_sys.snap_present_calls >= 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_sys.snap_pxB, SYS_COLOR_BTNB.value);
    VSF_TEST_ASSERT_CTX(ctx, g_sys.snap_root == &g_panel0.use_as__vsf_tgui_panel_t.use_as__vsf_tgui_root_container_t);

    uint32_t presents_before = g_sys.snap_present_calls;
    sys_send_cmd_sync(SYS_CMD_TOUCH, NULL, false, 150, 30, true);
    VSF_TEST_ASSERT_CTX(ctx, g_sys.snap_has_loc0);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_sys.snap_loc0.iX, 150);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_sys.snap_loc0.iY, 30);
    VSF_TEST_ASSERT_CTX(ctx, g_sys.snap_actived == (const vsf_tgui_control_t *)&g_panel0.btnB);
    VSF_TEST_ASSERT_CTX(ctx, g_sys.snap_pointed == (const vsf_tgui_control_t *)&g_panel0.btnB);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_stats0.btnB_down, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_stats0.btnB_active, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_stats0.btnA_down, 0u);

    sys_send_cmd_sync(SYS_CMD_TOUCH, NULL, false, 150, 30, false);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_stats0.btnB_click, 1u);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_stats0.btnA_click, 0u);
    VSF_TEST_ASSERT_CTX(ctx, g_sys.snap_present_calls > presents_before);
    sys_verify_guards(ctx);
}

static void run_e2e_depose_clears_focus_and_heap_switch(vsf_test_ctx_t *ctx)
{
    sys_ensure_booted();

    g_dyn_panel = (sys_panel_t *)calloc(1u, sizeof(sys_panel_t));
    VSF_TEST_ASSERT_CTX(ctx, g_dyn_panel != NULL);
    memset(&g_stats_dyn, 0, sizeof(g_stats_dyn));
    init_sys_panel(g_dyn_panel, SYS_COLOR_PANEL0, "DA", "DB");
    g_stats_dyn.btnB_close_on_click = true;

    sys_send_cmd_sync(SYS_CMD_CLOSE_ROOT, NULL, false, 0, 0, false);
    sys_send_cmd_sync(SYS_CMD_SET_ROOT,
                      &g_dyn_panel->use_as__vsf_tgui_panel_t.use_as__vsf_tgui_root_container_t,
                      true, 0, 0, false);
    VSF_TEST_ASSERT_CTX(ctx, g_sys.snap_root == &g_dyn_panel->use_as__vsf_tgui_panel_t.use_as__vsf_tgui_root_container_t);

    sys_send_cmd_sync(SYS_CMD_TOUCH, NULL, false, 30, 30, true);
    sys_send_cmd_sync(SYS_CMD_TOUCH, NULL, false, 30, 30, false);
    VSF_TEST_ASSERT_CTX(ctx, g_sys.snap_actived == (const vsf_tgui_control_t *)&g_dyn_panel->btnA);

    sys_send_cmd_sync(SYS_CMD_TOUCH, NULL, false, 150, 30, true);
    sys_send_cmd_sync(SYS_CMD_TOUCH, NULL, false, 150, 30, false);

    VSF_TEST_ASSERT_EQ_CTX(ctx, g_stats_dyn.panel_depose, 1u);
    VSF_TEST_ASSERT_CTX(ctx, g_sys.snap_root == NULL);
    VSF_TEST_ASSERT_CTX(ctx, g_sys.snap_actived == NULL);
    VSF_TEST_ASSERT_CTX(ctx, g_sys.snap_pointed == NULL);

    free(g_dyn_panel);
    g_dyn_panel = NULL;

    uint32_t presents_before = g_sys.snap_present_calls;
    sys_send_cmd_sync(SYS_CMD_SET_ROOT,
                      &g_panel1.use_as__vsf_tgui_panel_t.use_as__vsf_tgui_root_container_t,
                      true, 0, 0, false);
    sys_send_cmd_sync(SYS_CMD_TOUCH, NULL, false, 150, 30, true);
    sys_send_cmd_sync(SYS_CMD_TOUCH, NULL, false, 150, 30, false);
    VSF_TEST_ASSERT_CTX(ctx, g_sys.snap_actived == (const vsf_tgui_control_t *)&g_panel1.btnB);
    VSF_TEST_ASSERT_EQ_CTX(ctx, g_stats1.btnB_click, 1u);
    VSF_TEST_ASSERT_CTX(ctx, g_sys.snap_present_calls > presents_before);
    sys_verify_guards(ctx);
}

static void __test_tgui_system_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    (void)inst;
    (void)kv;
    switch (case_idx) {
    case 0:
        run_e2e_pointer_down_click_and_render(ctx);
        break;
    case 1:
        run_e2e_depose_clears_focus_and_heap_switch(ctx);
        break;
    case 2:
        run_e2e_keyboard_gesture_and_oob(ctx);
        break;
    case 3:
        run_e2e_clip_hold_mutate_and_20cycle_stress(ctx);
        break;
    default:
        VSF_TEST_ASSERT_CTX(ctx, false);
        break;
    }
}

const vsf_test_suite_t vsf_test_ui_tgui_system = {
    .name          = "ui.integration.tgui_system",
    .tags          = "integration,ui,tgui",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = 4u,
    .params_stride = 0u,
    .timeout_ms    = 0u,
    .params_table  = NULL,
    .setup         = NULL,
    .run_fn        = __test_tgui_system_run,
    .teardown      = NULL,
};
VSF_TEST_SUITE_REGISTER(vsf_test_ui_tgui_system);