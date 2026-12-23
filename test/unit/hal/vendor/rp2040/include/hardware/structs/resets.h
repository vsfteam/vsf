#ifndef _HARDWARE_STRUCTS_RESETS_H
#define _HARDWARE_STRUCTS_RESETS_H

#include <stdint.h>

typedef struct {
    volatile uint32_t reset;
    volatile uint32_t wdsel;
    volatile uint32_t reset_done;
} resets_hw_t;

extern resets_hw_t g_mock_rp2040_resets_hw;
#define resets_hw (&g_mock_rp2040_resets_hw)

#endif
