#ifndef __TGUI_SYSTEM_PRIV_H__
#define __TGUI_SYSTEM_PRIV_H__

#define __VSF_EDA_CLASS_INHERIT__
#define __VSF_DISP_CLASS_INHERIT__
#define __VSF_TGUI_CONTROLS_CONTROL_CLASS_INHERIT
#define __VSF_TGUI_CONTROLS_CONTAINER_CLASS_INHERIT
#define __VSF_TGUI_CONTROLS_BUTTON_CLASS_INHERIT
#define __VSF_TGUI_CLASS_INHERIT

#include "vsf.h"
#include "component/test/vsf_test/vsf_test.h"

#ifdef __WIN__
#   ifndef WIN32_LEAN_AND_MEAN
#       define WIN32_LEAN_AND_MEAN
#   endif
#   include <windows.h>
#else
#   include <pthread.h>
#   include <unistd.h>
#endif

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SYS_DISP_W              VSF_TGUI_HOR_MAX
#define SYS_DISP_H              VSF_TGUI_VER_MAX
#define SYS_PFB_PIXELS          (2u * SYS_DISP_W * 32u)
#define SYS_CANARY_WORDS        32u
#define SYS_CANARY_VAL          0xDEADC0DEU

#define SYS_COLOR_PANEL0        VSF_TGUI_COLOR_RGB(0x20u, 0x30u, 0x40u)
#define SYS_COLOR_PANEL1        VSF_TGUI_COLOR_RGB(0x30u, 0x20u, 0x50u)
#define SYS_COLOR_BTNA          VSF_TGUI_COLOR_RED
#define SYS_COLOR_BTNB          VSF_TGUI_COLOR_GREEN
#define SYS_COLOR_NESTBOX       VSF_TGUI_COLOR_NAVY
#define SYS_COLOR_CLIP_BTN      VSF_TGUI_COLOR_BLUE

typedef struct sys_fb_guarded_t {
    uint32_t front_guard[SYS_CANARY_WORDS];
    uint32_t fb[2][SYS_DISP_W * SYS_DISP_H];
    uint32_t mid_guard[SYS_CANARY_WORDS];
    uint32_t pfb[SYS_PFB_PIXELS];
    uint32_t back_guard[SYS_CANARY_WORDS];
} sys_fb_guarded_t;

typedef enum sys_cmd_t {
    SYS_CMD_NONE = 0,
    SYS_CMD_SET_ROOT,
    SYS_CMD_CLOSE_ROOT,
    SYS_CMD_TOUCH,
    SYS_CMD_KEY,
    SYS_CMD_MUTATE_CTRL,
    SYS_CMD_REFRESH,
    SYS_CMD_QUIT,
} sys_cmd_t;

def_tgui_panel(sys_panel_t,
    tgui_contains(
        vsf_tgui_button_t btnA;
        vsf_tgui_button_t btnB;
        use_tgui_container(nested_box,
            vsf_tgui_button_t clip_btn;
        )
    )
)
end_def_tgui_panel(sys_panel_t)

typedef struct sys_panel_stats_t {
    volatile uint32_t btnA_down;
    volatile uint32_t btnA_click;
    volatile uint32_t btnA_key_down;
    volatile uint32_t btnA_key_up;
    volatile uint32_t btnA_key_pressed;
    volatile uint16_t btnA_last_key;
    volatile uint32_t btnA_gesture_slide;
    volatile int16_t  btnA_slide_dx;
    volatile int16_t  btnA_slide_dy;
    volatile uint32_t btnB_down;
    volatile uint32_t btnB_click;
    volatile uint32_t btnB_active;
    volatile uint32_t btnB_lost_active;
    volatile uint32_t btnB_key_pressed;
    volatile uint32_t clip_btn_down;
    volatile uint32_t clip_btn_click;
    volatile uint32_t panel_depose;
    volatile bool     btnB_close_on_click;
} sys_panel_stats_t;

typedef struct sys_disp_obs_t {
    volatile uint32_t init_calls;
    volatile uint32_t config_calls;
    volatile uint32_t present_calls;
    const uint32_t   *last_front_buf;
    uint32_t          sample_btnA;
    uint32_t          sample_btnB;
    uint32_t          sample_clip_in;
    uint32_t          sample_clip_left;
    uint32_t          sample_clip_right;
} sys_disp_obs_t;

typedef struct sys_state_t {
    vsf_tgui_t          gui;
    vk_input_notifier_t notifier;
    vsf_teda_t          eda;
#ifdef __WIN__
    CRITICAL_SECTION    lock;
    HANDLE              thread;
#else
    pthread_mutex_t     lock;
    pthread_t           thread;
#endif
    volatile bool       booted;
    volatile bool       stopped;
    volatile sys_cmd_t  cmd;
    volatile bool       cmd_pending;
    volatile bool       cmd_ack;
    uint8_t             cmd_wait_ticks;
    vsf_tgui_root_container_t *cmd_root;
    vsf_tgui_control_t *cmd_ctrl;
    bool                cmd_refresh;
    int16_t             cmd_x;
    int16_t             cmd_y;
    bool                cmd_down;
    uint16_t            cmd_key;
    bool                cmd_visible;
    bool                cmd_enabled;
    const vsf_tgui_control_t *snap_actived;
    const vsf_tgui_control_t *snap_pointed;
    const vsf_tgui_root_container_t *snap_root;
    vsf_tgui_location_t snap_loc0;
    bool                snap_has_loc0;
    uint32_t            snap_present_calls;
    uint32_t            snap_pxA;
    uint32_t            snap_pxB;
    uint32_t            snap_px_clip_in;
    uint32_t            snap_px_clip_left;
    uint32_t            snap_px_clip_right;
} sys_state_t;

extern sys_panel_t g_panel0;
extern sys_panel_t g_panel1;
extern sys_panel_t *g_dyn_panel;
extern sys_panel_stats_t g_stats0;
extern sys_panel_stats_t g_stats1;
extern sys_panel_stats_t g_stats_dyn;
extern sys_disp_obs_t g_disp_obs;
extern sys_state_t g_sys;

void init_sys_panel(sys_panel_t *p, vsf_tgui_v_color_t bg_panel, const char *text_a, const char *text_b);
void sys_ensure_booted(void);
void sys_verify_guards(vsf_test_ctx_t *ctx);
void sys_send_cmd_sync(sys_cmd_t cmd, vsf_tgui_root_container_t *root, bool refresh,
                       int16_t x, int16_t y, bool down);
void sys_send_key_sync(uint16_t keycode, bool is_down);
void sys_mutate_ctrl_sync(vsf_tgui_control_t *ctrl, bool visible, bool enabled);

void run_e2e_keyboard_gesture_and_oob(vsf_test_ctx_t *ctx);
void run_e2e_clip_hold_mutate_and_20cycle_stress(vsf_test_ctx_t *ctx);

#endif /* __TGUI_SYSTEM_PRIV_H__ */