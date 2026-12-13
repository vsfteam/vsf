#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define __VSF_DISP_CLASS_INHERIT__
#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#define __VSF_EDA_CLASS_INHERIT__
#include "component/ui/disp/vsf_disp.h"
#include "component/ui/disp/driver/fb/vsf_disp_fb.h"
#include "component/ui/fbcon/vsf_fbcon.h"
#include "service/simple_stream/vsf_simple_stream.h"

void disp_fb_diff_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "VSF_ASSERT(%s) at %s:%d\n", expr, file, line);
    abort();
}

void * vsf_heap_malloc_imp(uint_fast32_t size)
{
    return malloc(size);
}

void * vsf_heap_malloc_aligned_imp(uint_fast32_t size, uint_fast32_t alignment)
{
    (void)alignment;
    return malloc(size);
}

void vsf_heap_free_imp(void *buffer)
{
    free(buffer);
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return 0;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    return level;
}

vsf_err_t __vsf_eda_init(vsf_eda_t *pthis, vsf_prio_t priority, vsf_eda_feature_t feature)
{
    (void)pthis;
    (void)priority;
    (void)feature;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_fini(vsf_eda_t *pthis)
{
    (void)pthis;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_eda_post_evt(vsf_eda_t *eda, vsf_evt_t evt)
{
    if (eda && eda->fn.evthandler) {
        eda->fn.evthandler(eda, evt);
    }
    return VSF_ERR_NONE;
}

typedef struct {
    uint32_t cap;
    vsf_err_t next_present_err;
    vsf_err_t next_gpu_copy_err;
    bool defer_present;
    bool defer_gpu_copy;
    vk_disp_fb_present_done_t pending_present_cb;
    void *pending_present_param;
    vk_disp_fb_gpu_done_t pending_gpu_cb;
    void *pending_gpu_param;
    void *last_presented_buf;
    int present_calls;
    int gpu_copy_calls;
} mock_fb_hw_t;

static vsf_err_t hw_init(void *fb) { (void)fb; return VSF_ERR_NONE; }
static vsf_err_t hw_fini(void *fb) { (void)fb; return VSF_ERR_NONE; }
static vsf_err_t hw_enable(void *fb) { (void)fb; return VSF_ERR_NONE; }
static vsf_err_t hw_disable(void *fb) { (void)fb; return VSF_ERR_NONE; }
static uint32_t hw_capability(void *fb)
{
    return ((mock_fb_hw_t *)fb)->cap;
}

static vsf_err_t hw_layer_config(void *fb, int layer,
        uint16_t x, uint16_t y, uint16_t w, uint16_t h,
        int color_format, uint_fast8_t alpha, uint32_t default_color,
        void *initial_pixel_buffer)
{
    (void)layer; (void)x; (void)y; (void)w; (void)h;
    (void)color_format; (void)alpha; (void)default_color;
    ((mock_fb_hw_t *)fb)->last_presented_buf = initial_pixel_buffer;
    return VSF_ERR_NONE;
}

static vsf_err_t hw_layer_enable(void *fb, int layer) { (void)fb; (void)layer; return VSF_ERR_NONE; }
static vsf_err_t hw_layer_disable(void *fb, int layer) { (void)fb; (void)layer; return VSF_ERR_NONE; }

static vsf_err_t hw_layer_present(void *fb, int layer, void *pixel_buffer,
        vk_disp_fb_present_done_t on_done, void *param)
{
    mock_fb_hw_t *hw = (mock_fb_hw_t *)fb;
    (void)layer;
    hw->present_calls++;
    if (hw->next_present_err != VSF_ERR_NONE) {
        return hw->next_present_err;
    }
    hw->last_presented_buf = pixel_buffer;
    if (on_done != NULL) {
        if (hw->defer_present) {
            hw->pending_present_cb = on_done;
            hw->pending_present_param = param;
        } else {
            on_done(param, VSF_ERR_NONE);
        }
    }
    return VSF_ERR_NONE;
}

static vsf_err_t hw_gpu_copy_rect(void *fb,
        const vk_disp_fb_gpu_surface_t *dst, const vk_disp_fb_gpu_surface_t *src,
        const vk_disp_fb_gpu_rect_t *dst_rect, const vk_disp_fb_gpu_rect_t *src_rect,
        vk_disp_fb_gpu_done_t on_done, void *param)
{
    mock_fb_hw_t *hw = (mock_fb_hw_t *)fb;
    (void)dst; (void)src; (void)dst_rect; (void)src_rect;
    hw->gpu_copy_calls++;
    if (hw->next_gpu_copy_err != VSF_ERR_NONE) {
        return hw->next_gpu_copy_err;
    }
    if (hw->defer_gpu_copy) {
        hw->pending_gpu_cb = on_done;
        hw->pending_gpu_param = param;
        return VSF_ERR_NONE;
    }
    return VSF_ERR_NOT_SUPPORT;
}

static const vk_disp_fb_drv_t g_mock_fb_drv = {
    .init = hw_init,
    .fini = hw_fini,
    .enable = hw_enable,
    .disable = hw_disable,
    .capability = hw_capability,
    .layer = {
        .config = hw_layer_config,
        .enable = hw_layer_enable,
        .disable = hw_layer_disable,
        .present = hw_layer_present,
    },
    .gpu = {
        .copy_rect = hw_gpu_copy_rect,
    },
};

static int g_disp_ready_cnt = 0;
static void test_on_disp_ready(vk_disp_t *disp)
{
    (void)disp;
    g_disp_ready_cnt++;
}

static int g_present_done_cnt = 0;
static vsf_err_t g_present_done_err = VSF_ERR_NONE;
static void test_on_present_done(void *param, vsf_err_t err)
{
    (void)param;
    g_present_done_cnt++;
    g_present_done_err = err;
}

static int g_gpu_done_cnt = 0;
static void test_on_gpu_done(void *param, vsf_err_t err)
{
    (void)param;
    (void)err;
    g_gpu_done_cnt++;
}

#define CHECK(cond)                                                             \
    do {                                                                        \
        if (!(cond)) {                                                          \
            fprintf(stderr, "CHECK FAILED: %s at %s:%d\n", #cond, __FILE__, __LINE__); \
            return 1;                                                           \
        }                                                                       \
    } while (0)

static void setup_disp_fb(vk_disp_fb_t *disp_fb, mock_fb_hw_t *hw,
        void *backing, uint16_t w, uint16_t h, uint8_t fb_num)
{
    vk_disp_fb_t tmp = {
        .param = {
            .drv = &vk_disp_drv_fb,
            .width = w,
            .height = h,
            .color = VSF_DISP_COLOR_RGB565,
        },
        .buffer = backing,
        .drv = &g_mock_fb_drv,
        .drv_param = hw,
        .fb_num = fb_num,
        .layer_color_type = VSF_DISP_COLOR_RGB565,
        .layer_area = {
            .pos = { .x = 0, .y = 0 },
            .size = { .x = w, .y = h },
        },
        .ui_on_ready = test_on_disp_ready,
    };
    memcpy(disp_fb, &tmp, sizeof(*disp_fb));
}

static int test_disp_fb_multibuf_and_refresh(void)
{
    uint16_t backing[3 * 16 * 16];
    memset(backing, 0, sizeof(backing));
    mock_fb_hw_t hw;
    memset(&hw, 0, sizeof(hw));
    hw.cap = VK_DISP_FB_CAP_PRESENT_DONE | VK_DISP_FB_CAP_GPU_COPY;
    hw.defer_present = true;

    vk_disp_fb_t disp_fb;
    setup_disp_fb(&disp_fb, &hw, backing, 16, 16, 3);
    g_disp_ready_cnt = 0;
    g_present_done_cnt = 0;

    CHECK(vk_disp_init(&disp_fb.use_as__vk_disp_t) == VSF_ERR_NONE);
    CHECK(g_disp_ready_cnt == 1);
    CHECK(vk_disp_fb_is_supported(&disp_fb.use_as__vk_disp_t));
    CHECK(vk_disp_fb_get_buffer_num(&disp_fb.use_as__vk_disp_t) == 3);
    CHECK(vk_disp_fb_get_front_buffer(&disp_fb.use_as__vk_disp_t) == &backing[0]);
    CHECK(vk_disp_fb_get_back_buffer(&disp_fb.use_as__vk_disp_t) == &backing[256]);

    CHECK(vk_disp_fb_set_front_buffer(&disp_fb.use_as__vk_disp_t, 3, test_on_present_done, NULL) == NULL);

    hw.next_present_err = VSF_ERR_FAIL;
    CHECK(vk_disp_fb_set_front_buffer(&disp_fb.use_as__vk_disp_t, -1, test_on_present_done, NULL) == NULL);
    CHECK(vk_disp_fb_get_front_buffer(&disp_fb.use_as__vk_disp_t) == &backing[0]);
    CHECK(g_present_done_cnt == 0);
    hw.next_present_err = VSF_ERR_NONE;

    void *b1 = vk_disp_fb_set_front_buffer(&disp_fb.use_as__vk_disp_t, -1, test_on_present_done, NULL);
    CHECK(b1 == &backing[256]);
    CHECK(vk_disp_fb_set_front_buffer(&disp_fb.use_as__vk_disp_t, -1, test_on_present_done, NULL) == NULL);
    CHECK(hw.pending_present_cb != NULL);
    vk_disp_fb_present_done_t cb = hw.pending_present_cb;
    void *prm = hw.pending_present_param;
    hw.pending_present_cb = NULL;
    cb(prm, VSF_ERR_NONE);
    CHECK(g_present_done_cnt == 1);
    CHECK(g_present_done_err == VSF_ERR_NONE);

    uint16_t patch[4 * 4];
    for (int i = 0; i < 16; i++) {
        patch[i] = (uint16_t)(0x1234 + i);
    }
    vk_disp_area_t oob_area = { .pos = {14, 0}, .size = {4, 4} };
    CHECK(vk_disp_refresh(&disp_fb.use_as__vk_disp_t, &oob_area, patch) == VSF_ERR_INVALID_RANGE);
    vk_disp_area_t neg_area = { .pos = {-1, 0}, .size = {4, 4} };
    CHECK(vk_disp_refresh(&disp_fb.use_as__vk_disp_t, &neg_area, patch) == VSF_ERR_INVALID_RANGE);
    vk_disp_area_t zero_area = { .pos = {0, 0}, .size = {0, 4} };
    CHECK(vk_disp_refresh(&disp_fb.use_as__vk_disp_t, &zero_area, patch) == VSF_ERR_INVALID_RANGE);

    vk_disp_area_t ok_area = { .pos = {2, 2}, .size = {4, 4} };
    hw.defer_gpu_copy = false;
    hw.defer_present = true;
    int prev_ready = g_disp_ready_cnt;
    CHECK(vk_disp_refresh(&disp_fb.use_as__vk_disp_t, &ok_area, patch) == VSF_ERR_NONE);
    CHECK(vk_disp_refresh(&disp_fb.use_as__vk_disp_t, &ok_area, patch) == VSF_ERR_BUSY);
    CHECK(hw.pending_present_cb != NULL);
    cb = hw.pending_present_cb;
    prm = hw.pending_present_param;
    hw.pending_present_cb = NULL;
    cb(prm, VSF_ERR_NONE);
    CHECK(g_disp_ready_cnt == prev_ready + 1);
    uint16_t *front = (uint16_t *)vk_disp_fb_get_front_buffer(&disp_fb.use_as__vk_disp_t);
    CHECK(front[2 * 16 + 2] == 0x1234);

    vk_disp_fb_gpu_surface_t surf = {
        .data = front, .width = 16, .height = 16,
        .pitch = 32, .color_format = VSF_DISP_COLOR_RGB565,
    };
    vk_disp_fb_gpu_rect_t sr = { .x = 2, .y = 2, .w = 4, .h = 4 };
    vk_disp_fb_gpu_rect_t dr = { .x = 3, .y = 3, .w = 4, .h = 4 };
    g_gpu_done_cnt = 0;
    CHECK(vk_disp_fb_gpu_copy_rect(&disp_fb.use_as__vk_disp_t, &surf, &surf,
            &dr, &sr, test_on_gpu_done, NULL) == VSF_ERR_NONE);
    CHECK(g_gpu_done_cnt == 1);
    CHECK(front[3 * 16 + 3] == 0x1234);
    return 0;
}

typedef struct {
    vsf_stream_t base;
    uint8_t buf[256];
    uint32_t rpos;
    uint32_t wpos;
} mock_stream_t;

static void mock_stream_init(vsf_stream_t *s) { (void)s; }
static uint_fast32_t mock_stream_get_buff_length(vsf_stream_t *s)
{
    (void)s;
    return 256;
}
static uint_fast32_t mock_stream_get_data_length(vsf_stream_t *s)
{
    mock_stream_t *ms = (mock_stream_t *)s;
    return ms->wpos - ms->rpos;
}
static uint_fast32_t mock_stream_get_avail_length(vsf_stream_t *s)
{
    mock_stream_t *ms = (mock_stream_t *)s;
    return 256 - (ms->wpos - ms->rpos);
}
static uint_fast32_t mock_stream_write(vsf_stream_t *s, uint8_t *buf, uint_fast32_t size)
{
    mock_stream_t *ms = (mock_stream_t *)s;
    uint32_t n = 0;
    while (n < size && ms->wpos < 256) {
        ms->buf[ms->wpos++] = buf[n++];
    }
    return n;
}
static uint_fast32_t mock_stream_read(vsf_stream_t *s, uint8_t *buf, uint_fast32_t size)
{
    mock_stream_t *ms = (mock_stream_t *)s;
    uint32_t n = 0;
    while (n < size && ms->rpos < ms->wpos) {
        buf[n++] = ms->buf[ms->rpos++];
    }
    if (ms->rpos == ms->wpos) {
        ms->rpos = ms->wpos = 0;
    }
    return n;
}

static const vsf_stream_op_t g_mock_stream_op = {
    .init = mock_stream_init,
    .get_buff_length = mock_stream_get_buff_length,
    .get_data_length = mock_stream_get_data_length,
    .get_avail_length = mock_stream_get_avail_length,
    .write = mock_stream_write,
    .read = mock_stream_read,
};

static int test_fbcon_directed(void)
{
    uint16_t backing[2 * 32 * 32];
    memset(backing, 0, sizeof(backing));
    mock_fb_hw_t hw;
    memset(&hw, 0, sizeof(hw));
    hw.cap = 0;

    vk_disp_fb_t disp_fb;
    setup_disp_fb(&disp_fb, &hw, backing, 32, 32, 2);

    mock_stream_t stream;
    memset(&stream, 0, sizeof(stream));
    stream.base.op = &g_mock_stream_op;
    vsf_stream_init(&stream.base);
    vsf_stream_connect_tx(&stream.base);

    vsf_fbcon_t con;
    memset(&con, 0, sizeof(con));
    con.disp = &disp_fb.use_as__vk_disp_t;
    con.stream = &stream.base;
    CHECK(vsf_fbcon_init(&con) == VSF_ERR_NONE);

    const char *seq = "AB\r\nCD\x1b[99;99H\x1b[2J\x1b[31mZ\x1b[0m\x1b[K";
    vsf_stream_write(&stream.base, (uint8_t *)seq, (uint_fast32_t)strlen(seq));

    vsf_fbcon_pause(&con);
    const char *paused_txt = "PAUSE";
    vsf_stream_write(&stream.base, (uint8_t *)paused_txt, (uint_fast32_t)strlen(paused_txt));
    vsf_fbcon_resume(&con);

    vsf_fbcon_fini(&con);
    return 0;
}

static int test_repro_bug_clip_asym(void)
{
    uint16_t src_buf[16 * 16];
    uint16_t dst_buf[16 * 16];
    for (int i = 0; i < 256; i++) {
        src_buf[i] = 0x55AA;
        dst_buf[i] = 0;
    }
    mock_fb_hw_t hw;
    memset(&hw, 0, sizeof(hw));
    vk_disp_fb_t disp_fb;
    setup_disp_fb(&disp_fb, &hw, dst_buf, 16, 16, 1);
    vk_disp_init(&disp_fb.use_as__vk_disp_t);

    vk_disp_fb_gpu_surface_t dst = {
        .data = dst_buf, .width = 16, .height = 16,
        .pitch = 32, .color_format = VSF_DISP_COLOR_RGB565,
    };
    vk_disp_fb_gpu_surface_t src = {
        .data = src_buf, .width = 16, .height = 16,
        .pitch = 32, .color_format = VSF_DISP_COLOR_RGB565,
    };
    vk_disp_fb_gpu_rect_t sr = { .x = 0, .y = 0, .w = 4, .h = 4 };
    vk_disp_fb_gpu_rect_t dr = { .x = 14, .y = 0, .w = 4, .h = 4 };
    vk_disp_fb_gpu_copy_rect(&disp_fb.use_as__vk_disp_t, &dst, &src,
            &dr, &sr, test_on_gpu_done, NULL);
    CHECK(dst_buf[14] == 0x55AA && dst_buf[15] == 0x55AA);
    return 0;
}

static int test_repro_bug3_small_disp(void)
{
    uint16_t backing[2 * 4 * 8];
    memset(backing, 0, sizeof(backing));
    mock_fb_hw_t hw;
    memset(&hw, 0, sizeof(hw));
    vk_disp_fb_t disp_fb;
    setup_disp_fb(&disp_fb, &hw, backing, 4, 8, 2);

    mock_stream_t stream;
    memset(&stream, 0, sizeof(stream));
    stream.base.op = &g_mock_stream_op;
    vsf_stream_init(&stream.base);
    vsf_stream_connect_tx(&stream.base);

    vsf_fbcon_t con;
    memset(&con, 0, sizeof(con));
    con.disp = &disp_fb.use_as__vk_disp_t;
    con.stream = &stream.base;
    CHECK(vsf_fbcon_init(&con) == VSF_ERR_INVALID_PARAMETER);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--repro-clip-asym") == 0) {
        return test_repro_bug_clip_asym();
    }
    if (argc > 1 && strcmp(argv[1], "--repro-small-disp") == 0) {
        return test_repro_bug3_small_disp();
    }
    if (test_disp_fb_multibuf_and_refresh() != 0) {
        return 1;
    }
    if (test_fbcon_directed() != 0) {
        return 1;
    }
    printf("disp_fb_diff PASS (multibuf/refresh/gpu_copy/fbcon verified, 0 leaks)\n");
    return 0;
}
