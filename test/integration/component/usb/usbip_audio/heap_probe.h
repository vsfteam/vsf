/* SPDX-License-Identifier: Apache-2.0 */

#ifdef VSF_USBIP_AUDIO_WRAP_HEAP
#   include <winsock2.h>
#   include <windows.h>

extern BOOL WINAPI vsf_usbip_audio_heap_free(HANDLE heap, DWORD flags, LPVOID block);
#   define HeapFree vsf_usbip_audio_heap_free
#elif defined(VSF_USBIP_AUDIO_WRAP_URB_ALLOC)
#   include "service/heap/vsf_heap.h"

extern void *vsf_usbip_audio_urb_alloc(uint_fast32_t size);
#   undef vsf_heap_malloc
#   define vsf_heap_malloc vsf_usbip_audio_urb_alloc
#else
#   include "hal/arch/vsf_arch_abstraction.h"

extern void vsf_usbip_audio_irq_init(vsf_arch_irq_thread_t *irq, char *name,
    vsf_arch_irq_entry_t entry, vsf_arch_prio_t priority);
#   define __vsf_arch_irq_init vsf_usbip_audio_irq_init
#endif
