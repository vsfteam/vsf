/* @acsl-json {"unit": "component_input_touchscreen", "description": "Touchscreen bit-packing macro RTE safety and field round-trip", "mode": "wp", "cpp_args": ["-include", "test/unit/component/input/touchscreen/vsf_usr_cfg.h", "-Itest/unit/component/input/touchscreen", "-D__OOC_DEBUG__=1", "-DPLOOC_CFG_REMOVE_MEMORY_LAYOUT_BOUNDARY___USE_WITH_CAUTION___"], "wp_args": ["-acsl-import", "test/spec/acsl/component/input/vsf_input_touchscreen.acsl", "-wp-rte", "-wp-model", "Bytes"], "functions": ["ts_pack_u16_7", "ts_pack_i16_6"], "provers": "qed,alt-ergo,z3", "timeout": 15, "mutants": [{"name": "signed_shift_y", "file": "source/component/input/protocol/vsf_input_touchscreen.h", "old": "                (__evt)->id = ((uint32_t)(uint8_t)(__id)                        \\\n                    | ((uint32_t)(!!(__is_down)) << 8));                        \\\n                (__evt)->cur.valu64 = (uint64_t)(uint16_t)(__x)                 \\\n                    | ((uint64_t)(uint16_t)(__y) << 16)                         \\\n                    | ((uint64_t)(uint16_t)(__pressure) << 32)                  \\\n                    | ((uint64_t)(!!(__xy_valid)) << 48);", "new": "                (__evt)->id = ((__id) | (!!(__is_down) << 8));                  \\\n                (__evt)->cur.valu64 = (__x) | ((__y) << 16)                     \\\n                    | ((uint64_t)(__pressure) << 32)                            \\\n                    | ((uint64_t)(!!(__xy_valid)) << 48);"}]} */
#include "component/input/vsf_input.h"
#include <stdbool.h>
#include <stdint.h>

void ts_pack_u16_7(vk_touchscreen_evt_t *evt, uint8_t id, bool is_down,
                   uint16_t pressure, uint16_t x, uint16_t y, bool xy_valid)
{
    vsf_input_touchscreen_set(evt, id, is_down, pressure, x, y, xy_valid);
}

void ts_pack_i16_6(vk_touchscreen_evt_t *evt, uint8_t id, bool is_down,
                   uint16_t pressure, int16_t x, int16_t y)
{
    vsf_input_touchscreen_set(evt, id, is_down, pressure, x, y);
}
