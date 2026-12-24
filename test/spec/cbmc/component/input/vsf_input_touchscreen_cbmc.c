/* @cbmc-json {"name": "vsf_input_touchscreen", "group": "component", "sources": [], "defines": ["__OOC_DEBUG__=1", "PLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___"], "flags": ["-std=gnu11"], "unwind": 2, "cfg_dir": "test/unit/component/input/touchscreen", "lower_plooc": true, "mutants": [{"name": "signed_shift_y", "file": "source/component/input/protocol/vsf_input_touchscreen.h", "find": "((uint64_t)(uint16_t)(__y) << 16)", "replace": "((__y) << 16)"}]} */
#include "component/input/vsf_input.h"
#include <stdbool.h>
#include <stdint.h>

void input_ts_assert_fail(const char *expr, const char *file, int line)
{
    (void)expr; (void)file; (void)line;
    __CPROVER_assert(false, "input_ts_assert_fail");
}

static uint8_t nondet_u8(void) { uint8_t v; __CPROVER_havoc_object(&v); return v; }
static uint16_t nondet_u16(void) { uint16_t v; __CPROVER_havoc_object(&v); return v; }
static int16_t nondet_i16(void) { int16_t v; __CPROVER_havoc_object(&v); return v; }
static bool nondet_bool(void) { return (nondet_u8() & 1u) != 0u; }

int main(void)
{
    vk_touchscreen_evt_t evt = { 0 };
    uint8_t id = nondet_u8();
    bool is_down = nondet_bool();
    uint16_t pressure = nondet_u16();
    uint16_t ux = nondet_u16();
    uint16_t uy = nondet_u16();
    bool xy_valid = nondet_bool();

    vsf_input_touchscreen_set(&evt, id, is_down, pressure, ux, uy, xy_valid);
    __CPROVER_assert(vsf_input_touchscreen_get_id(&evt) == id, "id round-trip");
    __CPROVER_assert(vsf_input_touchscreen_is_down(&evt) == is_down, "is_down round-trip");
    __CPROVER_assert(vsf_input_touchscreen_get_pressure(&evt) == pressure, "pressure round-trip");
    __CPROVER_assert(vsf_input_touchscreen_get_x(&evt) == ux, "u16 x round-trip");
    __CPROVER_assert(vsf_input_touchscreen_get_y(&evt) == uy, "u16 y round-trip");
    __CPROVER_assert(vsf_input_touchscreen_is_xy_valid(&evt) == xy_valid, "xy_valid round-trip");

    int16_t sx = nondet_i16();
    int16_t sy = nondet_i16();
    vsf_input_touchscreen_set(&evt, id, is_down, pressure, sx, sy);
    __CPROVER_assert(vsf_input_touchscreen_get_id(&evt) == id, "signed i16 id preserved");
    __CPROVER_assert(vsf_input_touchscreen_is_down(&evt) == is_down, "signed i16 down preserved");
    __CPROVER_assert(vsf_input_touchscreen_get_pressure(&evt) == pressure, "signed i16 pressure preserved");
    __CPROVER_assert((int16_t)vsf_input_touchscreen_get_x(&evt) == sx, "signed i16 x preserved");
    __CPROVER_assert((int16_t)vsf_input_touchscreen_get_y(&evt) == sy, "signed i16 y preserved");
    __CPROVER_assert(vsf_input_touchscreen_is_xy_valid(&evt), "6-arg sets xy_valid=true");
    return 0;
}
