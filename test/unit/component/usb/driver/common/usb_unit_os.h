#ifndef __USB_UNIT_OS_H__
#define __USB_UNIT_OS_H__

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct usb_unit_mutex_t usb_unit_mutex_t;
typedef struct usb_unit_event_t usb_unit_event_t;
typedef struct usb_unit_thread_t usb_unit_thread_t;

usb_unit_mutex_t *usb_unit_mutex_create(void);
void usb_unit_mutex_destroy(usb_unit_mutex_t *mtx);
void usb_unit_mutex_lock(usb_unit_mutex_t *mtx);
void usb_unit_mutex_unlock(usb_unit_mutex_t *mtx);

usb_unit_event_t *usb_unit_event_create(bool manual_reset, bool initial_state);
void usb_unit_event_destroy(usb_unit_event_t *evt);
void usb_unit_event_set(usb_unit_event_t *evt);
void usb_unit_event_reset(usb_unit_event_t *evt);
/* Returns true if signaled, false on timeout (timeout_ms == 0xFFFFFFFFu means infinite). */
bool usb_unit_event_wait(usb_unit_event_t *evt, uint32_t timeout_ms);

usb_unit_thread_t *usb_unit_thread_create(void (*fn)(void *), void *arg);
void usb_unit_thread_join_and_destroy(usb_unit_thread_t *th);
void usb_unit_sleep_ms(uint32_t ms);

#ifdef __cplusplus
}
#endif

#endif
