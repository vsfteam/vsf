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
#ifndef __VSF_DISP_FRAME_BUFFER_H__
#define __VSF_DISP_FRAME_BUFFER_H__

/*============================ INCLUDES ======================================*/

#include "component/ui/vsf_ui_cfg.h"

#if VSF_USE_UI == ENABLED && VSF_DISP_USE_FB == ENABLED

#include "kernel/vsf_kernel.h"
#include "hal/vsf_hal.h"

#if     defined(__VSF_DISP_FB_CLASS_IMPLEMENT)
#   undef __VSF_DISP_FB_CLASS_IMPLEMENT
#   define __VSF_CLASS_IMPLEMENT__
#endif

#include "utilities/ooc_class.h"

#ifdef __cplusplus
extern "C" {
#endif

/*============================ MACROS ========================================*/

#define VK_DISP_FB_CAP_PRESENT_DONE             (1UL << 0)
#define VK_DISP_FB_CAP_GPU_COPY                 (1UL << 1)
#define VK_DISP_FB_CAP_GPU_FILL                 (1UL << 2)
#define VK_DISP_FB_CAP_GPU_BLIT                 (1UL << 3)
#define VK_DISP_FB_CAP_GPU_BLEND                (1UL << 4)
#define VK_DISP_FB_CAP_GPU_ROTATE_SCALE         (1UL << 5)
#define VK_DISP_FB_CAP_GPU_ASYNC                (1UL << 6)

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef void (*vk_disp_fb_present_done_t)(void *param, vsf_err_t err);
typedef void (*vk_disp_fb_gpu_done_t)(void *param, vsf_err_t err);

// Explicit GPU surfaces avoid inferring format and stride from a byte count.
// pitch is in bytes; color_format carries VSF_DISP_COLOR_* values.
typedef struct vk_disp_fb_gpu_surface_t {
    void                    *data;
    uint32_t                width;
    uint32_t                height;
    uint32_t                pitch;
    uint32_t                color_format;
} vk_disp_fb_gpu_surface_t;

typedef struct vk_disp_fb_gpu_rect_t {
    int32_t                 x;
    int32_t                 y;
    uint32_t                w;
    uint32_t                h;
} vk_disp_fb_gpu_rect_t;

typedef struct vk_disp_fb_gpu_point_t {
    int32_t                 x;
    int32_t                 y;
} vk_disp_fb_gpu_point_t;

typedef struct vk_disp_fb_gpu_transform_t {
    uint32_t                rotate_degrees;
    float                   xscale;
    float                   yscale;
} vk_disp_fb_gpu_transform_t;

// keey vk_disp_fb_drv_t independent of ui module, because maybe it's implemented in hal
typedef struct vk_disp_fb_drv_t {
    vsf_err_t (*init)(void *fb);
    vsf_err_t (*fini)(void *fb);
    vsf_err_t (*enable)(void *fb);
    vsf_err_t (*disable)(void *fb);
    uint32_t (*capability)(void *fb);

    struct {
        vsf_err_t (*config)(void *fb, int layer,
                    uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                    int color_format, uint_fast8_t alpha, uint32_t default_color,
                    void *initial_pixel_buffer);
        vsf_err_t (*enable)(void *fb, int layer);
        vsf_err_t (*disable)(void *fb, int layer);
        vsf_err_t (*present)(void *fb, int layer, void *pixel_buffer,
                    vk_disp_fb_present_done_t on_done, void *param);
    } layer;

    struct {
        // Explicit 2D operations. Submission returns after accepting the
        // request; on_done may run in ISR context or inline for CPU fallback.
        // Buffers must remain valid and unchanged until on_done is called.
        vsf_err_t (*copy_rect)(void *fb,
            const vk_disp_fb_gpu_surface_t *dst, const vk_disp_fb_gpu_surface_t *src,
            const vk_disp_fb_gpu_rect_t *dst_rect, const vk_disp_fb_gpu_rect_t *src_rect,
            vk_disp_fb_gpu_done_t on_done, void *param);
        vsf_err_t (*fill)(void *fb, const vk_disp_fb_gpu_surface_t *dst,
            const vk_disp_fb_gpu_rect_t *area, uint32_t color, uint32_t color_format,
            vk_disp_fb_gpu_done_t on_done, void *param);
        vsf_err_t (*blit)(void *fb,
            const vk_disp_fb_gpu_surface_t *dst, const vk_disp_fb_gpu_surface_t *src,
            const vk_disp_fb_gpu_point_t *dst_pos, const vk_disp_fb_gpu_rect_t *src_rect,
            const vk_disp_fb_gpu_transform_t *transform, uint_fast8_t alpha,
            vk_disp_fb_gpu_done_t on_done, void *param);
        vsf_err_t (*blend)(void *fb, const vk_disp_fb_gpu_surface_t *dst,
            const vk_disp_fb_gpu_surface_t *src0, const vk_disp_fb_gpu_surface_t *src1,
            const vk_disp_fb_gpu_rect_t *dst_rect,
            const vk_disp_fb_gpu_rect_t *src0_rect, const vk_disp_fb_gpu_rect_t *src1_rect,
            uint_fast8_t alpha0, uint_fast8_t alpha1,
            vk_disp_fb_gpu_done_t on_done, void *param);
    } gpu;
} vk_disp_fb_drv_t;

vsf_class(vk_disp_fb_t) {
    public_member(
        implement(vk_disp_t)

        // user can provide the frame buffer here
        //  if NULL, frame buffer will be allocated from heap
        void                    *buffer;

        const vk_disp_fb_drv_t  *drv;
        void                    *drv_param;

        uint32_t                fb_size;
        uint32_t                layer_default_color;
        vk_disp_color_type_t    layer_color_type;
        vk_disp_area_t          layer_area;
        uint8_t                 fb_num;
        uint8_t                 layer_idx;
        uint8_t                 layer_alpha;
    )

    private_member(
        void                    *fb_buffer;
        uint8_t                 front_buffer_idx;
        vk_disp_fb_present_done_t pending_on_done;
        void                    *pending_param;
        bool                    copy_pending;
        uint8_t                 refresh_stage;
        vk_disp_area_t          refresh_area;
        void                    *refresh_buff;
    )
};

/*============================ GLOBAL VARIABLES ==============================*/

extern const vk_disp_drv_t vk_disp_drv_fb;

#if VSF_HAL_USE_FB == ENABLED
// hal can not include display module, so declare hal structures here
// vsf_disp_hw_fb_drv is used for the first layer,
//  while vsf_disp_hw_fb_layer_drv is used for other layers, which has only layer APIs
extern const vk_disp_fb_drv_t vsf_disp_hw_fb_drv;
extern const vk_disp_fb_drv_t vsf_disp_hw_fb_layer_drv;
#endif

/*============================ PROTOTYPES ====================================*/

extern bool vk_disp_fb_is_supported(vk_disp_t *disp);
extern uint32_t vk_disp_fb_get_capability(vk_disp_t *disp);
extern uint_fast8_t vk_disp_fb_get_buffer_num(vk_disp_t *disp);
extern void * vk_disp_fb_get_buffer(vk_disp_t *disp, uint_fast8_t idx);
extern void * vk_disp_fb_get_front_buffer(vk_disp_t *disp);
extern void * vk_disp_fb_get_back_buffer(vk_disp_t *disp);
extern vsf_err_t __vk_disp_fb_fast_copy(void *dst, const void *src, uint32_t size);

// Explicit GPU operations are asynchronous submissions. VSF_ERR_NONE means
// the request was accepted; on_done is required and may run in ISR/worker
// context or inline for CPU fallback. Buffers must remain valid until on_done.
// Drivers return VSF_ERR_NOT_SUPPORT for unsupported layouts. copy_rect
// completes inline through CPU fallback only when no GPU hook is available or
// the layout is unsupported; NOT_READY/BUSY/FAIL are propagated, not hidden by
// CPU fallback. Other operations leave fallback to the caller.
extern vsf_err_t vk_disp_fb_gpu_copy_rect(vk_disp_t *disp,
    const vk_disp_fb_gpu_surface_t *dst, const vk_disp_fb_gpu_surface_t *src,
    const vk_disp_fb_gpu_rect_t *dst_rect, const vk_disp_fb_gpu_rect_t *src_rect,
    vk_disp_fb_gpu_done_t on_done, void *param);
extern vsf_err_t vk_disp_fb_gpu_fill(vk_disp_t *disp,
    const vk_disp_fb_gpu_surface_t *dst, const vk_disp_fb_gpu_rect_t *area,
    uint32_t color, uint32_t color_format,
    vk_disp_fb_gpu_done_t on_done, void *param);
extern vsf_err_t vk_disp_fb_gpu_blit(vk_disp_t *disp,
    const vk_disp_fb_gpu_surface_t *dst, const vk_disp_fb_gpu_surface_t *src,
    const vk_disp_fb_gpu_point_t *dst_pos, const vk_disp_fb_gpu_rect_t *src_rect,
    const vk_disp_fb_gpu_transform_t *transform, uint_fast8_t alpha,
    vk_disp_fb_gpu_done_t on_done, void *param);
extern vsf_err_t vk_disp_fb_gpu_blend(vk_disp_t *disp,
    const vk_disp_fb_gpu_surface_t *dst,
    const vk_disp_fb_gpu_surface_t *src0, const vk_disp_fb_gpu_surface_t *src1,
    const vk_disp_fb_gpu_rect_t *dst_rect,
    const vk_disp_fb_gpu_rect_t *src0_rect, const vk_disp_fb_gpu_rect_t *src1_rect,
    uint_fast8_t alpha0, uint_fast8_t alpha1,
    vk_disp_fb_gpu_done_t on_done, void *param);

// If idx < 0, publish the buffer returned by get_back_buffer. With no callback
// this is fire-and-forget and never invokes ui_on_ready. on_done may run in ISR
// context, or inline for drivers without PRESENT_DONE, and must defer rendering
// to task context. A synchronous submission failure returns NULL, restores the
// previous front index and does not invoke on_done.
extern void *__vk_disp_fb_set_front_buffer(vk_disp_t *disp, int_fast8_t idx,
        vk_disp_fb_present_done_t on_done, void *param);

#define __vk_disp_fb_set_front_buffer2(disp, idx, on_done, param) \
        __vk_disp_fb_set_front_buffer(disp, idx, on_done, param)
#define __vk_disp_fb_set_front_buffer1(disp, idx, on_done) \
        __vk_disp_fb_set_front_buffer2(disp, idx, on_done, NULL)
#define __vk_disp_fb_set_front_buffer0(disp, idx) \
        __vk_disp_fb_set_front_buffer1(disp, idx, NULL)
#define vk_disp_fb_set_front_buffer(disp, idx, ...) \
        __PLOOC_EVAL(__vk_disp_fb_set_front_buffer, __VA_ARGS__) \
            ((disp), (idx), ##__VA_ARGS__)

#ifdef __cplusplus
}
#endif

#endif  // VSF_USE_UI && VSF_DISP_USE_FB
#endif  // __VSF_DISP_FRAME_BUFFER_H__
