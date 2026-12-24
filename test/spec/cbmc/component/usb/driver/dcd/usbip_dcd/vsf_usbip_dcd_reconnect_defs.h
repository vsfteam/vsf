#ifndef VSF_USBIP_DCD_RECONNECT_DEFS_H
#define VSF_USBIP_DCD_RECONNECT_DEFS_H

#ifndef VSF_USBD_CFG_EDA_PRIORITY
#define VSF_USBD_CFG_EDA_PRIORITY vsf_prio_0
#endif

extern void *vsf_heap_malloc(unsigned int size);
extern void vsf_heap_free(void *buffer);

#endif
