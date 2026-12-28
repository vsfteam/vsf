#ifndef __BTSTACK_RUN_LOOP_H__
#define __BTSTACK_RUN_LOOP_H__

#include <stdbool.h>
#include <stdint.h>

#include "btstack_linked_list.h"

typedef struct btstack_timer_source {
    btstack_linked_item_t item;
    void (*process)(struct btstack_timer_source *ts);
    void *context;
    uint32_t timeout;
} btstack_timer_source_t;

typedef struct btstack_data_source {
    btstack_linked_item_t item;
} btstack_data_source_t;

typedef struct btstack_context_callback_registration {
    btstack_linked_item_t item;
    void (*callback)(void *context);
    void *context;
} btstack_context_callback_registration_t;

typedef struct btstack_run_loop {
    void (*init)(void);
    void (*add_data_source)(btstack_data_source_t *data_source);
    bool (*remove_data_source)(btstack_data_source_t *data_source);
    void (*enable_data_source_callbacks)(btstack_data_source_t *data_source, uint16_t callback_types);
    void (*disable_data_source_callbacks)(btstack_data_source_t *data_source, uint16_t callback_types);
    void (*set_timer)(btstack_timer_source_t *ts, uint32_t timeout_in_ms);
    void (*add_timer)(btstack_timer_source_t *ts);
    bool (*remove_timer)(btstack_timer_source_t *ts);
    void (*execute)(void);
    void (*dump_timer)(void);
    uint32_t (*get_time_ms)(void);
    void (*execute_on_main_thread)(btstack_context_callback_registration_t *callback_registration);
    void (*trigger_exit)(void);
} btstack_run_loop_t;

#endif
