/* SPDX-License-Identifier: Apache-2.0 */

#ifndef __VSF_USR_CFG_H__
#define __VSF_USR_CFG_H__

#include <stdlib.h>

#define VSF_ASSERT(expr)                                do { if (!(expr)) { abort(); } } while (0)
#define VSF_USE_HEAP                                    ENABLED
#define VSF_HEAP_SIZE                                   (1024 * 1024)
#define VSF_USE_AUDIO                                   ENABLED
#define VSF_AUDIO_USE_PLAYBACK                          ENABLED
#define VSF_USBD_CFG_HW_PRIORITY                        vsf_arch_prio_1
#define VSF_USBD_CFG_EDA_PRIORITY                       vsf_prio_1
#define VSF_ARCH_CFG_LOW_LANTECY                        ENABLED
#define VSF_USE_USB_DEVICE                              ENABLED
#define VSF_USBD_USE_DCD_USBIP                           ENABLED
#define VSF_USBD_USE_UAC                                 ENABLED
#define VSF_USE_SIMPLE_STREAM                           ENABLED
#define VSF_KERNEL_CFG_SUPPORT_THREAD                   DISABLED
#define VSF_KERNEL_CFG_SUPPORT_CALLBACK_TIMER            ENABLED

#endif
