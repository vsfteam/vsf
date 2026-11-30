/*****************************************************************************
 *   Copyright(C)2009-2022 by VSF Team                                       *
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

#include "component/ui/vsf_ui_cfg.h"

#if VSF_USE_UI == ENABLED && VSF_DISP_USE_FB == ENABLED

#define __VSF_DISP_CLASS_INHERIT__
#define __VSF_DISP_FB_CLASS_IMPLEMENT

#include "../../vsf_disp.h"
#include "./vsf_disp_fb.h"

/*============================ MACROS ========================================*/

#ifndef VSF_DISP_FB_CFG_COPY_FRAME
#   define VSF_DISP_FB_CFG_COPY_FRAME               true
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ PROTOTYPES ====================================*/

static vsf_err_t __vk_disp_fb_init(vk_disp_t *pthis);
static vsf_err_t __vk_disp_fb_refresh(vk_disp_t *pthis, vk_disp_area_t *area, void *disp_buff);
static void __vk_disp_fb_present_done(void *param, vsf_err_t err);
static void __vk_disp_fb_refresh_done(void *param, vsf_err_t err);

/*============================ GLOBAL VARIABLES ==============================*/

const vk_disp_drv_t vk_disp_drv_fb = {
    .init                   = __vk_disp_fb_init,
    .refresh                = __vk_disp_fb_refresh,
};

/*============================ IMPLEMENTATION ================================*/

static uint8_t __vk_disp_fb_get_back_buffer_idx(vk_disp_fb_t *disp_fb)
{
    uint8_t back_buffer_idx = disp_fb->front_buffer_idx + 1;
    if (back_buffer_idx >= disp_fb->fb_num) {
        back_buffer_idx = 0;
    }
    return back_buffer_idx;
}

static vk_disp_t * __vk_disp_fb_get_real(vk_disp_t *pthis)
{
#if VSF_DISP_USE_MUX == ENABLED
    while (pthis->param.drv == &vk_disp_mux_drv) {
        pthis = ((vk_disp_mux_t *)pthis)->ctx->disp_real;
    }
#endif
    return pthis;
}

static bool __vk_disp_fb_mux_is_active(vk_disp_t *pthis)
{
#if VSF_DISP_USE_MUX == ENABLED
    while (pthis->param.drv == &vk_disp_mux_drv) {
        if (!vk_disp_mux_is_active((vk_disp_mux_t *)pthis)) {
            return false;
        }
        pthis = ((vk_disp_mux_t *)pthis)->ctx->disp_real;
    }
#endif
    return true;
}

bool vk_disp_fb_is_supported(vk_disp_t *pthis)
{
    return __vk_disp_fb_get_real(pthis)->param.drv == &vk_disp_drv_fb;
}

uint32_t vk_disp_fb_get_capability(vk_disp_t *pthis)
{
    pthis = __vk_disp_fb_get_real(pthis);
    vk_disp_fb_t *disp_fb = (vk_disp_fb_t *)pthis;
    return disp_fb->drv->capability != NULL
            ? disp_fb->drv->capability(disp_fb->drv_param) : 0;
}

uint_fast8_t vk_disp_fb_get_buffer_num(vk_disp_t *pthis)
{
    pthis = __vk_disp_fb_get_real(pthis);
    return ((vk_disp_fb_t *)pthis)->fb_num;
}

vsf_err_t __vk_disp_fb_fast_copy(void *dst, const void *src, uint32_t size)
{
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;

    // Framebuffer rows are normally word-aligned. Keep a byte fallback for
    // arbitrary callers instead of emitting unaligned LDRs.
    if (((uintptr_t)d | (uintptr_t)s | size) & 3u) {
        for (uint32_t i = 0; i < size; i++) {
            d[i] = s[i];
        }
        return VSF_ERR_NONE;
    }

    uint32_t *d32 = (uint32_t *)d;
    const uint32_t *s32 = (const uint32_t *)s;
    uint32_t words = size / sizeof(uint32_t);
    while (words >= 8) {
        d32[0] = s32[0];
        d32[1] = s32[1];
        d32[2] = s32[2];
        d32[3] = s32[3];
        d32[4] = s32[4];
        d32[5] = s32[5];
        d32[6] = s32[6];
        d32[7] = s32[7];
        d32 += 8;
        s32 += 8;
        words -= 8;
    }
    while (words-- != 0) {
        *d32++ = *s32++;
    }
    return VSF_ERR_NONE;
}

static bool __vk_disp_fb_gpu_surface_valid(const vk_disp_fb_gpu_surface_t *surface)
{
    if ((surface == NULL) || (surface->data == NULL)
            || (surface->width == 0) || (surface->height == 0)
            || (surface->color_format == VSF_DISP_COLOR_INVALID)) {
        return false;
    }
    uint32_t pixel_size = vsf_disp_get_pixel_format_bytesize(surface->color_format);
    if ((surface->width > UINT32_MAX / pixel_size)
            || (surface->pitch < surface->width * pixel_size)
            || ((uintptr_t)surface->data & (pixel_size - 1))) {
        return false;
    }
    return true;
}

static bool __vk_disp_fb_gpu_clip_rect(const vk_disp_fb_gpu_surface_t *surface,
        const vk_disp_fb_gpu_rect_t *rect, vk_disp_fb_gpu_rect_t *clipped)
{
    if ((rect->w == 0) || (rect->h == 0)) {
        return false;
    }
    int64_t x0 = rect->x > 0 ? rect->x : 0;
    int64_t y0 = rect->y > 0 ? rect->y : 0;
    int64_t x1 = (int64_t)rect->x + rect->w;
    int64_t y1 = (int64_t)rect->y + rect->h;
    if (x1 > surface->width) {
        x1 = surface->width;
    }
    if (y1 > surface->height) {
        y1 = surface->height;
    }
    if ((x0 >= x1) || (y0 >= y1)) {
        return false;
    }
    clipped->x = (int32_t)x0;
    clipped->y = (int32_t)y0;
    clipped->w = (uint32_t)(x1 - x0);
    clipped->h = (uint32_t)(y1 - y0);
    return true;
}

static bool __vk_disp_fb_gpu_clip_copy(const vk_disp_fb_gpu_surface_t *dst,
        const vk_disp_fb_gpu_surface_t *src,
        const vk_disp_fb_gpu_rect_t *dst_rect, const vk_disp_fb_gpu_rect_t *src_rect,
        vk_disp_fb_gpu_rect_t *dst_clipped, vk_disp_fb_gpu_rect_t *src_clipped)
{
    if ((dst_rect->w != src_rect->w) || (dst_rect->h != src_rect->h)) {
        return false;
    }
    vk_disp_fb_gpu_rect_t src_limit, dst_limit;
    if (!__vk_disp_fb_gpu_clip_rect(src, src_rect, &src_limit)
            || !__vk_disp_fb_gpu_clip_rect(dst, dst_rect, &dst_limit)) {
        return false;
    }

    int64_t sx0 = src_limit.x;
    int64_t sy0 = src_limit.y;
    int64_t dx0 = (int64_t)dst_rect->x + (sx0 - src_rect->x);
    int64_t dy0 = (int64_t)dst_rect->y + (sy0 - src_rect->y);
    int64_t w = src_limit.w;
    int64_t h = src_limit.h;
    if (dx0 < 0) {
        w += dx0;
        sx0 -= dx0;
        dx0 = 0;
    }
    if (dy0 < 0) {
        h += dy0;
        sy0 -= dy0;
        dy0 = 0;
    }
    if ((w <= 0) || (h <= 0)
            || (dx0 + w > dst->width) || (dy0 + h > dst->height)) {
        return false;
    }
    src_clipped->x = (int32_t)sx0;
    src_clipped->y = (int32_t)sy0;
    src_clipped->w = (uint32_t)w;
    src_clipped->h = (uint32_t)h;
    dst_clipped->x = (int32_t)dx0;
    dst_clipped->y = (int32_t)dy0;
    dst_clipped->w = (uint32_t)w;
    dst_clipped->h = (uint32_t)h;
    return true;
}

static void __vk_disp_fb_gpu_copy_rect_cpu(const vk_disp_fb_gpu_surface_t *dst,
        const vk_disp_fb_gpu_surface_t *src,
        const vk_disp_fb_gpu_rect_t *dst_rect, const vk_disp_fb_gpu_rect_t *src_rect)
{
    uint32_t pixel_size = vsf_disp_get_pixel_format_bytesize(src->color_format);
    uint32_t row_bytes = src_rect->w * pixel_size;
    bool same_surface = dst->data == src->data;
    bool overlap = false;
    if (same_surface) {
        uintptr_t src_start = (uintptr_t)src->data
                + src_rect->y * src->pitch + src_rect->x * pixel_size;
        uintptr_t dst_start = (uintptr_t)dst->data
                + dst_rect->y * dst->pitch + dst_rect->x * pixel_size;
        uintptr_t src_end = src_start + (src_rect->h - 1) * src->pitch + row_bytes;
        uintptr_t dst_end = dst_start + (dst_rect->h - 1) * dst->pitch + row_bytes;
        overlap = (src_start < dst_end) && (dst_start < src_end);
    }

    if (overlap) {
        bool backward = (dst_rect->y > src_rect->y)
                || ((dst_rect->y == src_rect->y) && (dst_rect->x > src_rect->x));
        for (int32_t yy = backward ? src_rect->h - 1 : 0;
                backward ? yy >= 0 : yy < (int32_t)src_rect->h;
                backward ? yy-- : yy++) {
            uint8_t *d = (uint8_t *)dst->data
                    + (dst_rect->y + yy) * dst->pitch + dst_rect->x * pixel_size;
            const uint8_t *s = (uint8_t *)src->data
                    + (src_rect->y + yy) * src->pitch + src_rect->x * pixel_size;
            if (backward) {
                for (int32_t xx = row_bytes - 1; xx >= 0; xx--) {
                    d[xx] = s[xx];
                }
            } else {
                __vk_disp_fb_fast_copy(d, s, row_bytes);
            }
        }
    } else {
        for (uint32_t y = 0; y < src_rect->h; y++) {
            uint8_t *d = (uint8_t *)dst->data
                    + (dst_rect->y + y) * dst->pitch + dst_rect->x * pixel_size;
            const uint8_t *s = (uint8_t *)src->data
                    + (src_rect->y + y) * src->pitch + src_rect->x * pixel_size;
            __vk_disp_fb_fast_copy(d, s, row_bytes);
        }
    }
}

vsf_err_t vk_disp_fb_gpu_copy_rect(vk_disp_t *pthis,
        const vk_disp_fb_gpu_surface_t *dst, const vk_disp_fb_gpu_surface_t *src,
        const vk_disp_fb_gpu_rect_t *dst_rect, const vk_disp_fb_gpu_rect_t *src_rect,
        vk_disp_fb_gpu_done_t on_done, void *param)
{
    if ((on_done == NULL) || (dst_rect == NULL) || (src_rect == NULL)
            || !__vk_disp_fb_gpu_surface_valid(dst)
            || !__vk_disp_fb_gpu_surface_valid(src)
            || (dst->color_format != src->color_format)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    pthis = __vk_disp_fb_get_real(pthis);
    if (pthis->param.drv != &vk_disp_drv_fb) {
        return VSF_ERR_NOT_SUPPORT;
    }
    vk_disp_fb_t *disp_fb = (vk_disp_fb_t *)pthis;
    vk_disp_fb_gpu_rect_t dst_clipped, src_clipped;
    if (!__vk_disp_fb_gpu_clip_copy(dst, src, dst_rect, src_rect,
            &dst_clipped, &src_clipped)) {
        on_done(param, VSF_ERR_NONE);
        return VSF_ERR_NONE;
    }
    if (disp_fb->drv->gpu.copy_rect != NULL) {
        vsf_err_t err = disp_fb->drv->gpu.copy_rect(disp_fb->drv_param,
                dst, src, &dst_clipped, &src_clipped, on_done, param);
        if (err != VSF_ERR_NOT_SUPPORT) {
            return err;
        }
    }
    __vk_disp_fb_gpu_copy_rect_cpu(dst, src, &dst_clipped, &src_clipped);
    on_done(param, VSF_ERR_NONE);
    return VSF_ERR_NONE;
}

vsf_err_t vk_disp_fb_gpu_fill(vk_disp_t *pthis,
        const vk_disp_fb_gpu_surface_t *dst, const vk_disp_fb_gpu_rect_t *area,
        uint32_t color, uint32_t color_format,
        vk_disp_fb_gpu_done_t on_done, void *param)
{
    if ((on_done == NULL) || (area == NULL) || !__vk_disp_fb_gpu_surface_valid(dst)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    pthis = __vk_disp_fb_get_real(pthis);
    if (pthis->param.drv != &vk_disp_drv_fb) {
        return VSF_ERR_NOT_SUPPORT;
    }
    vk_disp_fb_t *disp_fb = (vk_disp_fb_t *)pthis;
    return disp_fb->drv->gpu.fill != NULL
            ? disp_fb->drv->gpu.fill(disp_fb->drv_param, dst, area, color,
                    color_format, on_done, param)
            : VSF_ERR_NOT_SUPPORT;
}

vsf_err_t vk_disp_fb_gpu_blit(vk_disp_t *pthis,
        const vk_disp_fb_gpu_surface_t *dst, const vk_disp_fb_gpu_surface_t *src,
        const vk_disp_fb_gpu_point_t *dst_pos, const vk_disp_fb_gpu_rect_t *src_rect,
        const vk_disp_fb_gpu_transform_t *transform, uint_fast8_t alpha,
        vk_disp_fb_gpu_done_t on_done, void *param)
{
    if ((on_done == NULL) || (dst_pos == NULL) || (src_rect == NULL)
            || (transform == NULL) || !__vk_disp_fb_gpu_surface_valid(dst)
            || !__vk_disp_fb_gpu_surface_valid(src)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    pthis = __vk_disp_fb_get_real(pthis);
    if (pthis->param.drv != &vk_disp_drv_fb) {
        return VSF_ERR_NOT_SUPPORT;
    }
    vk_disp_fb_t *disp_fb = (vk_disp_fb_t *)pthis;
    return disp_fb->drv->gpu.blit != NULL
            ? disp_fb->drv->gpu.blit(disp_fb->drv_param, dst, src,
                    dst_pos, src_rect, transform, alpha, on_done, param)
            : VSF_ERR_NOT_SUPPORT;
}

vsf_err_t vk_disp_fb_gpu_blend(vk_disp_t *pthis,
        const vk_disp_fb_gpu_surface_t *dst,
        const vk_disp_fb_gpu_surface_t *src0, const vk_disp_fb_gpu_surface_t *src1,
        const vk_disp_fb_gpu_rect_t *dst_rect,
        const vk_disp_fb_gpu_rect_t *src0_rect, const vk_disp_fb_gpu_rect_t *src1_rect,
        uint_fast8_t alpha0, uint_fast8_t alpha1,
        vk_disp_fb_gpu_done_t on_done, void *param)
{
    if ((on_done == NULL) || (dst_rect == NULL) || (src0_rect == NULL)
            || (src1_rect == NULL) || !__vk_disp_fb_gpu_surface_valid(dst)
            || !__vk_disp_fb_gpu_surface_valid(src0)
            || !__vk_disp_fb_gpu_surface_valid(src1)
            || (dst_rect->w != src0_rect->w) || (dst_rect->w != src1_rect->w)
            || (dst_rect->h != src0_rect->h) || (dst_rect->h != src1_rect->h)) {
        return VSF_ERR_INVALID_PARAMETER;
    }
    pthis = __vk_disp_fb_get_real(pthis);
    if (pthis->param.drv != &vk_disp_drv_fb) {
        return VSF_ERR_NOT_SUPPORT;
    }
    vk_disp_fb_t *disp_fb = (vk_disp_fb_t *)pthis;
    return disp_fb->drv->gpu.blend != NULL
            ? disp_fb->drv->gpu.blend(disp_fb->drv_param, dst, src0, src1,
                    dst_rect, src0_rect, src1_rect, alpha0, alpha1, on_done, param)
            : VSF_ERR_NOT_SUPPORT;
}

void * vk_disp_fb_get_buffer(vk_disp_t *pthis, uint_fast8_t idx)
{
    pthis = __vk_disp_fb_get_real(pthis);
    vk_disp_fb_t *disp_fb = (vk_disp_fb_t *)pthis;
    return ((uint8_t *)disp_fb->fb_buffer + idx * disp_fb->fb_size);
}

static void __vk_disp_fb_present_done(void *param, vsf_err_t err)
{
    vk_disp_fb_t *disp_fb = param;
    vk_disp_fb_present_done_t on_done;
    void *user_param;

    // Release the public slot before invoking user code so a completion callback
    // can safely submit another request.
    vsf_protect_t orig = vsf_protect_int();
        on_done = disp_fb->pending_on_done;
        user_param = disp_fb->pending_param;
        disp_fb->pending_on_done = NULL;
        disp_fb->pending_param = NULL;
    vsf_unprotect_int(orig);

    if (on_done != NULL) {
        on_done(user_param, err);
    }
}

static void __vk_disp_fb_refresh_done(void *param, vsf_err_t err)
{
    // vk_disp_refresh has no asynchronous error return channel. The request is
    // released exactly once; callers needing the error use set_front_buffer.
    (void)err;
    vk_disp_on_ready(param);
}

void *__vk_disp_fb_set_front_buffer(vk_disp_t *pthis, int_fast8_t idx,
        vk_disp_fb_present_done_t on_done, void *param)
{
    bool is_active = __vk_disp_fb_mux_is_active(pthis);
    pthis = __vk_disp_fb_get_real(pthis);
    vk_disp_fb_t *disp_fb = (vk_disp_fb_t *)pthis;
    vsf_protect_t orig = vsf_protect_int();
    if (disp_fb->copy_pending) {
        vsf_unprotect_int(orig);
        return NULL;
    }
    vsf_unprotect_int(orig);
    uint8_t previous_idx = disp_fb->front_buffer_idx;
    uint8_t next_idx = idx < 0 ? __vk_disp_fb_get_back_buffer_idx(disp_fb) : (uint8_t)idx;
    if (next_idx >= disp_fb->fb_num) {
        return NULL;
    }
    void *buffer = vk_disp_fb_get_buffer(pthis, next_idx);

    if (!is_active) {
        if (on_done != NULL) {
            on_done(param, VSF_ERR_NONE);
        }
        return buffer;
    }

    if (on_done != NULL) {
        vsf_protect_t orig = vsf_protect_int();
        if (disp_fb->pending_on_done != NULL) {
            vsf_unprotect_int(orig);
            return NULL;
        }
        disp_fb->pending_on_done = on_done;
        disp_fb->pending_param = param;
        vsf_unprotect_int(orig);
    }

    disp_fb->front_buffer_idx = next_idx;
    uint32_t capability = vk_disp_fb_get_capability(pthis);
    bool driver_done = (on_done != NULL)
                    && (capability & VK_DISP_FB_CAP_PRESENT_DONE);
    vsf_err_t err = disp_fb->drv->layer.present(disp_fb->drv_param,
            disp_fb->layer_idx, buffer,
            driver_done ? __vk_disp_fb_present_done : NULL,
            driver_done ? disp_fb : NULL);
    if (err != VSF_ERR_NONE) {
        disp_fb->front_buffer_idx = previous_idx;
        if (on_done != NULL) {
            vsf_protect_t orig = vsf_protect_int();
            disp_fb->pending_on_done = NULL;
            disp_fb->pending_param = NULL;
            vsf_unprotect_int(orig);
        }
        return NULL;
    }

    // Legacy drivers ignore the callback parameters. Complete inline only after
    // successful submission, and never describe this as a hardware EOF.
    if ((on_done != NULL) && !driver_done) {
        __vk_disp_fb_present_done(disp_fb, VSF_ERR_NONE);
    }
    return buffer;
}

void * vk_disp_fb_get_front_buffer(vk_disp_t *pthis)
{
    pthis = __vk_disp_fb_get_real(pthis);
    return vk_disp_fb_get_buffer(pthis, ((vk_disp_fb_t *)pthis)->front_buffer_idx);
}

void * vk_disp_fb_get_back_buffer(vk_disp_t *pthis)
{
    pthis = __vk_disp_fb_get_real(pthis);
    return vk_disp_fb_get_buffer(pthis, __vk_disp_fb_get_back_buffer_idx((vk_disp_fb_t *)pthis));
}

static vsf_err_t __vk_disp_fb_init(vk_disp_t *pthis)
{
    vk_disp_fb_t *disp_fb = (vk_disp_fb_t *)pthis;
    vk_disp_area_t *area = &disp_fb->layer_area;
    VSF_UI_ASSERT((disp_fb != NULL) && (disp_fb->drv != NULL) && (disp_fb->fb_num > 0));
    VSF_UI_ASSERT((area->size.x != 0) && (area->size.y != 0));

    if (disp_fb->drv->init != NULL) {
        disp_fb->drv->init(disp_fb->drv_param);
    }

    if (!disp_fb->fb_size) {
        uint_fast8_t pixel_byte_size = vsf_disp_get_pixel_format_bytesize(disp_fb->layer_color_type);
        disp_fb->fb_size = area->size.x * area->size.y * pixel_byte_size;
    }
    if (disp_fb->buffer != NULL) {
        disp_fb->fb_buffer = disp_fb->buffer;
    } else {
#if VSF_USE_HEAP == ENABLED
        uint_fast32_t size = disp_fb->fb_num * disp_fb->fb_size;
        disp_fb->fb_buffer = vsf_heap_malloc(size);
        memset(disp_fb->fb_buffer, 0, size);
#else
        VSF_UI_ASSERT(false);
#endif
    }

    disp_fb->drv->layer.disable(disp_fb->drv_param, disp_fb->layer_idx);

    disp_fb->front_buffer_idx = 0;
    disp_fb->pending_on_done = NULL;
    disp_fb->pending_param = NULL;
    disp_fb->copy_pending = false;
    disp_fb->refresh_stage = 0;
    disp_fb->refresh_area = (vk_disp_area_t){0};
    disp_fb->refresh_buff = NULL;
    vsf_err_t err = disp_fb->drv->layer.config(disp_fb->drv_param, disp_fb->layer_idx,
                area->pos.x, area->pos.y, area->size.x, area->size.y,
                disp_fb->layer_color_type, disp_fb->layer_alpha, disp_fb->layer_default_color,
                vk_disp_fb_get_buffer(pthis, disp_fb->front_buffer_idx));
    if (VSF_ERR_NONE == err) {
        disp_fb->drv->layer.enable(disp_fb->drv_param, disp_fb->layer_idx);
        disp_fb->drv->enable(disp_fb->drv_param);
        vk_disp_on_ready(pthis);
    }
    return VSF_ERR_NONE;
}

static void __vk_disp_fb_refresh_copy_done(void *param, vsf_err_t err);

static vsf_err_t __vk_disp_fb_refresh_submit_copy(vk_disp_fb_t *disp_fb)
{
    vk_disp_t *pthis = &disp_fb->use_as__vk_disp_t;
    uint_fast8_t pixel_byte_size = vsf_disp_get_pixel_format_bytesize(disp_fb->layer_color_type);
    uint32_t line_size = pixel_byte_size * disp_fb->layer_area.size.x;
    vk_disp_fb_gpu_surface_t dst_surface = {
        .data = vk_disp_fb_get_back_buffer(pthis),
        .width = disp_fb->layer_area.size.x,
        .height = disp_fb->layer_area.size.y,
        .pitch = line_size,
        .color_format = disp_fb->layer_color_type,
    };
    vk_disp_fb_gpu_rect_t full_rect = {
        .x = 0, .y = 0,
        .w = disp_fb->layer_area.size.x, .h = disp_fb->layer_area.size.y,
    };

    if (disp_fb->refresh_stage == 0) {
        vk_disp_fb_gpu_surface_t front_surface = dst_surface;
        front_surface.data = vk_disp_fb_get_front_buffer(pthis);
        return vk_disp_fb_gpu_copy_rect(pthis, &dst_surface, &front_surface,
                &full_rect, &full_rect, __vk_disp_fb_refresh_copy_done, disp_fb);
    }

    vk_disp_area_t *area = &disp_fb->refresh_area;
    vk_disp_fb_gpu_surface_t src_surface = {
        .data = disp_fb->refresh_buff,
        .width = area->size.x,
        .height = area->size.y,
        .pitch = pixel_byte_size * area->size.x,
        .color_format = disp_fb->layer_color_type,
    };
    vk_disp_fb_gpu_rect_t src_rect = { .x = 0, .y = 0,
        .w = area->size.x, .h = area->size.y };
    vk_disp_fb_gpu_rect_t dst_rect = { .x = area->pos.x, .y = area->pos.y,
        .w = area->size.x, .h = area->size.y };
    return vk_disp_fb_gpu_copy_rect(pthis, &dst_surface, &src_surface,
            &dst_rect, &src_rect, __vk_disp_fb_refresh_copy_done, disp_fb);
}

static void __vk_disp_fb_refresh_present(vk_disp_fb_t *disp_fb)
{
    vk_disp_t *pthis = &disp_fb->use_as__vk_disp_t;
    bool wait_done = (VSF_USE_KERNEL == ENABLED)
                  && (vk_disp_fb_get_capability(pthis) & VK_DISP_FB_CAP_PRESENT_DONE);
    void *buffer = vk_disp_fb_set_front_buffer(pthis, -1,
            wait_done ? __vk_disp_fb_refresh_done : NULL,
            wait_done ? pthis : NULL);
    if ((buffer == NULL) || !wait_done) {
        vk_disp_on_ready(pthis);
    }
}

static void __vk_disp_fb_refresh_copy_done(void *param, vsf_err_t err)
{
    vk_disp_fb_t *disp_fb = param;
    vk_disp_t *pthis = &disp_fb->use_as__vk_disp_t;
    vsf_protect_t orig = vsf_protect_int();
        disp_fb->copy_pending = false;
    vsf_unprotect_int(orig);

    if (err != VSF_ERR_NONE) {
        vk_disp_on_ready(pthis);
        return;
    }
    if (disp_fb->refresh_stage == 0) {
        disp_fb->refresh_stage = 1;
        disp_fb->copy_pending = true;
        err = __vk_disp_fb_refresh_submit_copy(disp_fb);
        if (err != VSF_ERR_NONE) {
            disp_fb->copy_pending = false;
            vk_disp_on_ready(pthis);
        }
        return;
    }
    __vk_disp_fb_refresh_present(disp_fb);
}

static vsf_err_t __vk_disp_fb_refresh(vk_disp_t *pthis, vk_disp_area_t *area, void *disp_buff)
{
    vk_disp_fb_t *disp_fb = (vk_disp_fb_t *)pthis;
    VSF_UI_ASSERT((disp_fb != NULL) && (disp_buff != NULL));

    vsf_protect_t orig = vsf_protect_int();
    bool is_busy = disp_fb->copy_pending || (disp_fb->pending_on_done != NULL);
    vsf_unprotect_int(orig);
    if (is_busy) {
        return VSF_ERR_BUSY;
    }

    if (NULL == area) {
        disp_fb->refresh_area.pos.x = 0;
        disp_fb->refresh_area.pos.y = 0;
        disp_fb->refresh_area.size.x = disp_fb->layer_area.size.x;
        disp_fb->refresh_area.size.y = disp_fb->layer_area.size.y;
    } else {
        disp_fb->refresh_area = *area;
    }
    vk_disp_area_t *real_area = &disp_fb->refresh_area;
    if ((real_area->pos.x < 0) || (real_area->pos.y < 0)
            || (real_area->size.x == 0) || (real_area->size.y == 0)
            || (real_area->pos.x + real_area->size.x > disp_fb->layer_area.size.x)
            || (real_area->pos.y + real_area->size.y > disp_fb->layer_area.size.y)) {
        return VSF_ERR_INVALID_RANGE;
    }

    disp_fb->refresh_buff = disp_buff;
    bool partial = (real_area->pos.x != 0) || (real_area->pos.y != 0)
                 || (real_area->size.x != disp_fb->layer_area.size.x)
                 || (real_area->size.y != disp_fb->layer_area.size.y);
    disp_fb->refresh_stage = partial ? 0 : 1;
    disp_fb->copy_pending = true;
    vsf_err_t err = __vk_disp_fb_refresh_submit_copy(disp_fb);
    if (err != VSF_ERR_NONE) {
        disp_fb->copy_pending = false;
        return VSF_ERR_FAIL;
    }
    return VSF_ERR_NONE;
}
#endif

/* EOF */
