#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define __VSF_MENUSYS_IMPLEMENT
#include "component/ui/menusys/vsf_menusys.h"

void menusys_diff_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "VSF_ASSERT failed: %s at %s:%d\n", expr, file, line);
    abort();
}

#define MAX_STACK 3
#define NUM_SCREENS 3
#define MENUS_PER_SCREEN 2
#define ITEMS_PER_MENU 3

typedef struct {
    vsf_menusys_menu_info_t info;
    vsf_menusys_menu_item_t items[ITEMS_PER_MENU];
} test_menu_info_t;

typedef struct {
    vsf_menusys_screen_t screen;
    vsf_menusys_menu_t menus[MENUS_PER_SCREEN];
} test_screen_t;

typedef struct {
    vsf_menusys_t menusys;
    vsf_menusys_screen_t *stack[MAX_STACK];
} test_menusys_t;

typedef struct {
    uint16_t item_pos;
    uint16_t item_pos_pre;
    bool is_switching;
    bool is_updating;
} ref_menu_t;

typedef struct {
    int8_t stack_pos;
    int stack[MAX_STACK];
    ref_menu_t menus[NUM_SCREENS][MENUS_PER_SCREEN];
} ref_model_t;

static test_menu_info_t g_menu_infos[NUM_SCREENS][MENUS_PER_SCREEN];
static test_screen_t g_screens[NUM_SCREENS];
static test_menusys_t g_dut;
static ref_model_t g_ref;
static int g_cb_count = 0;
static int g_cb_mode = 0;

static void ref_set_update(int sid, bool flag)
{
    for (int m = 0; m < MENUS_PER_SCREEN; m++) {
        g_ref.menus[sid][m].is_switching = false;
        g_ref.menus[sid][m].is_updating = flag;
    }
}

static void ref_enter_screen(int sid)
{
    if (g_ref.stack_pos >= 0) {
        ref_set_update(g_ref.stack[g_ref.stack_pos], false);
    }
    ref_set_update(sid, true);
    g_ref.stack[++g_ref.stack_pos] = sid;
}

static void ref_leave_screen(void)
{
    ref_set_update(g_ref.stack[g_ref.stack_pos], false);
    g_ref.stack_pos--;
    if (g_ref.stack_pos >= 0) {
        ref_set_update(g_ref.stack[g_ref.stack_pos], true);
    }
}

static void ref_move_abs(int menu_idx, uint8_t item_idx)
{
    int sid = g_ref.stack[g_ref.stack_pos];
    ref_menu_t *m = &g_ref.menus[sid][menu_idx];
    if (!m->is_updating) {
        uint8_t old_idx = (uint8_t)m->item_pos;
        m->item_pos = item_idx;
        if (old_idx != m->item_pos) {
            m->item_pos_pre = old_idx;
            m->is_switching = true;
            m->is_updating = true;
        }
    }
}

static void check_state(const char *tag, int step)
{
    if (g_dut.menusys.screen_stack_pos != g_ref.stack_pos) {
        fprintf(stderr, "MISMATCH[%s@%d] stack_pos dut=%d ref=%d\n",
                tag, step, g_dut.menusys.screen_stack_pos, g_ref.stack_pos);
        exit(1);
    }
    for (int i = 0; i <= g_ref.stack_pos; i++) {
        vsf_menusys_screen_t *expected = &g_screens[g_ref.stack[i]].screen;
        if (g_dut.stack[i] != expected) {
            fprintf(stderr, "MISMATCH[%s@%d] stack[%d]\n", tag, step, i);
            exit(1);
        }
    }
    if (g_ref.stack_pos >= 0) {
        int sid = g_ref.stack[g_ref.stack_pos];
        for (int m = 0; m < MENUS_PER_SCREEN; m++) {
            vsf_menusys_menu_t *dm = &g_screens[sid].menus[m];
            ref_menu_t *rm = &g_ref.menus[sid][m];
            if (dm->item_pos != rm->item_pos ||
                dm->item_pos_pre != rm->item_pos_pre ||
                dm->is_switching != rm->is_switching ||
                dm->is_updating != rm->is_updating) {
                fprintf(stderr, "MISMATCH[%s@%d] screen=%d menu=%d pos=(%u,%u) pre=(%u,%u) sw=(%d,%d) upd=(%d,%d)\n",
                        tag, step, sid, m,
                        dm->item_pos, rm->item_pos,
                        dm->item_pos_pre, rm->item_pos_pre,
                        dm->is_switching, rm->is_switching,
                        dm->is_updating, rm->is_updating);
                exit(1);
            }
        }
    }
}

static void test_anchor_callback(vsf_menusys_menu_t *menu, uint_fast16_t idx)
{
    (void)menu;
    (void)idx;
    g_cb_count++;
    if (g_cb_mode == 1 && g_ref.stack_pos + 1 < MAX_STACK) {
        int next_sid = (g_ref.stack[g_ref.stack_pos] + 1) % NUM_SCREENS;
        vsf_menusys_enter_screen(&g_dut.menusys, &g_screens[next_sid].screen);
        ref_enter_screen(next_sid);
    } else if (g_cb_mode == 2 && g_ref.stack_pos > 0) {
        vsf_menusys_leave_screen(&g_dut.menusys);
        ref_leave_screen();
    } else if (g_cb_mode == 3) {
        vsf_menusys_init(&g_dut.menusys);
        g_ref.stack_pos = -1;
    }
}

static void setup_fixtures(void)
{
    memset(&g_menu_infos, 0, sizeof(g_menu_infos));
    memset(&g_screens, 0, sizeof(g_screens));
    memset(&g_dut, 0, sizeof(g_dut));
    memset(&g_ref, 0, sizeof(g_ref));

    g_dut.menusys.screen_stack_size = MAX_STACK;

    for (int s = 0; s < NUM_SCREENS; s++) {
        g_screens[s].screen.menu_num = MENUS_PER_SCREEN;
        for (int m = 0; m < MENUS_PER_SCREEN; m++) {
            g_menu_infos[s][m].info.item_num = ITEMS_PER_MENU;
            g_menu_infos[s][m].info.id = (uint8_t)(s * 10 + m);
            g_menu_infos[s][m].items[0].anchor_type = VSF_MENU_ITEM_ANCHOR_TYPE_NONE;
            g_menu_infos[s][m].items[1].anchor_type = VSF_MENU_ITEM_ANCHOR_TYPE_MENU;
            g_menu_infos[s][m].items[1].anchor.screen = (s + 1 < NUM_SCREENS)
                ? &g_screens[s + 1].screen : NULL;
            g_menu_infos[s][m].items[2].anchor_type = VSF_MENU_ITEM_ANCHOR_TYPE_CALLBACK;
            g_menu_infos[s][m].items[2].anchor.callback = test_anchor_callback;
            g_screens[s].menus[m].info = &g_menu_infos[s][m].info;
        }
    }
    vsf_menusys_init(&g_dut.menusys);
    g_ref.stack_pos = -1;
}

static uint32_t xorshift32(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static int run_diff_suite(void)
{
    setup_fixtures();
    check_state("init", 0);

    uint32_t rng = 0x5A17C0DEu;
    int_fast16_t poll_idx = -1;
    int steps = 5000;

    for (int step = 1; step <= steps; step++) {
        uint32_t op = xorshift32(&rng) % 8;
        if (op == 0) {
            if (g_ref.stack_pos + 1 < MAX_STACK) {
                int sid = (int)(xorshift32(&rng) % NUM_SCREENS);
                vsf_menusys_enter_screen(&g_dut.menusys, &g_screens[sid].screen);
                ref_enter_screen(sid);
            }
        } else if (op == 1) {
            if (g_ref.stack_pos >= 0) {
                vsf_menusys_leave_screen(&g_dut.menusys);
                ref_leave_screen();
            }
        } else if (op == 2) {
            if (g_ref.stack_pos >= 0) {
                uint8_t mid = (uint8_t)(xorshift32(&rng) % MENUS_PER_SCREEN);
                uint8_t item = (uint8_t)(xorshift32(&rng) % ITEMS_PER_MENU);
                vsf_menusys_move_item_absolute(&g_dut.menusys, mid, item);
                ref_move_abs(mid, item);
            }
        } else if (op == 3) {
            if (g_ref.stack_pos >= 0) {
                uint8_t mid = (uint8_t)(xorshift32(&rng) % MENUS_PER_SCREEN);
                int8_t deltas[4] = {-2, -1, 1, 2};
                int8_t d = deltas[xorshift32(&rng) % 4];
                int sid = g_ref.stack[g_ref.stack_pos];
                uint8_t target = (uint8_t)((g_ref.menus[sid][mid].item_pos + ITEMS_PER_MENU + d) % ITEMS_PER_MENU);
                vsf_menusys_move_item_relative(&g_dut.menusys, mid, d);
                ref_move_abs(mid, target);
            }
        } else if (op == 4) {
            vsf_menusys_menu_t *m = vsf_menusys_poll(&g_dut.menusys, &poll_idx);
            if (m != NULL) {
                int sid = g_ref.stack[g_ref.stack_pos];
                int mid = (int)(m - &g_screens[sid].menus[0]);
                if (mid < 0 || mid >= MENUS_PER_SCREEN || !g_ref.menus[sid][mid].is_updating) {
                    fprintf(stderr, "MISMATCH[poll@%d] unexpected menu=%d\n", step, mid);
                    return 1;
                }
                vsf_menusys_menu_updated(&g_dut.menusys, m);
                g_ref.menus[sid][mid].is_updating = false;
            }
        } else if (op == 5) {
            if (g_ref.stack_pos >= 0) {
                uint8_t mid = (uint8_t)(xorshift32(&rng) % MENUS_PER_SCREEN);
                int sid = g_ref.stack[g_ref.stack_pos];
                uint16_t pos = g_ref.menus[sid][mid].item_pos;
                vsf_menusys_menu_item_t *it = &g_menu_infos[sid][mid].items[pos];
                if (it->anchor_type == VSF_MENU_ITEM_ANCHOR_TYPE_NONE) {
                    vsf_menusys_select_cur_item(&g_dut.menusys, mid);
                } else if (it->anchor_type == VSF_MENU_ITEM_ANCHOR_TYPE_MENU) {
                    if (it->anchor.screen != NULL) {
                        if (g_ref.stack_pos + 1 < MAX_STACK) {
                            int target_sid = (int)((test_screen_t *)it->anchor.screen - &g_screens[0]);
                            vsf_menusys_select_cur_item(&g_dut.menusys, mid);
                            ref_enter_screen(target_sid);
                        }
                    } else {
                        vsf_menusys_select_cur_item(&g_dut.menusys, mid);
                        ref_leave_screen();
                    }
                } else if (it->anchor_type == VSF_MENU_ITEM_ANCHOR_TYPE_CALLBACK) {
                    g_cb_mode = (int)(xorshift32(&rng) % 4);
                    int before = g_cb_count;
                    vsf_menusys_select_cur_item(&g_dut.menusys, mid);
                    if (g_cb_count != before + 1) {
                        fprintf(stderr, "MISMATCH[cb@%d] callback not invoked\n", step);
                        return 1;
                    }
                }
            }
        } else if (op == 6) {
            if (g_ref.stack_pos >= 0) {
                int sid = g_ref.stack[g_ref.stack_pos];
                for (int m = 0; m < MENUS_PER_SCREEN; m++) {
                    if (g_ref.menus[sid][m].is_updating) {
                        vsf_menusys_menu_updated(&g_dut.menusys, &g_screens[sid].menus[m]);
                        g_ref.menus[sid][m].is_updating = false;
                    }
                }
            }
        } else {
            if ((xorshift32(&rng) % 32) == 0) {
                vsf_menusys_init(&g_dut.menusys);
                g_ref.stack_pos = -1;
                poll_idx = -1;
            }
        }
        check_state("step", step);
    }

    printf("menusys_diff: PASS (%d steps, callbacks=%d)\n", steps, g_cb_count);
    return 0;
}

static int repro_stack_overflow(void)
{
    setup_fixtures();
    const uint8_t cap = 2;
    size_t alloc_sz = sizeof(vsf_menusys_t) + cap * sizeof(vsf_menusys_screen_t *);
    vsf_menusys_t *ms = (vsf_menusys_t *)calloc(1, alloc_sz);
    if (!ms) {
        return 1;
    }
    ms->screen_stack_size = cap;
    vsf_menusys_init(ms);
    vsf_menusys_enter_screen(ms, &g_screens[0].screen);
    vsf_menusys_enter_screen(ms, &g_screens[1].screen);
    vsf_menusys_enter_screen(ms, &g_screens[2].screen);
    int rc = (ms->screen_stack_pos == (int8_t)(cap - 1) &&
              ms->screen_stack[1] == &g_screens[1].screen) ? 0 : 1;
    free(ms);
    return rc;
}

static int repro_leave_stale_update(void)
{
    setup_fixtures();
    vsf_menusys_enter_screen(&g_dut.menusys, &g_screens[0].screen);
    vsf_menusys_enter_screen(&g_dut.menusys, &g_screens[1].screen);
    vsf_menusys_leave_screen(&g_dut.menusys);
    if (g_screens[1].menus[0].is_updating || g_screens[1].menus[1].is_updating) {
        fprintf(stderr, "FAIL: popped screen[1] still has is_updating=true\n");
        return 1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--repro-stack-overflow") == 0) {
        return repro_stack_overflow();
    }
    if (argc > 1 && strcmp(argv[1], "--repro-leave-stale-update") == 0) {
        return repro_leave_stale_update();
    }
    return run_diff_suite();
}
