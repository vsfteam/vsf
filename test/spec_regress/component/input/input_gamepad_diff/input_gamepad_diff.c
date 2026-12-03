#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "vsf_usr_cfg.h"
#include "component/input/vsf_input.h"

#define REPORT_BYTES        16
#define MAX_EVENTS          64

typedef struct {
    vk_input_type_t type;
    void *dev;
    uint64_t id;
    uint32_t pre;
    uint32_t cur;
    vk_input_item_info_t info;
} gamepad_evt_rec_t;

static gamepad_evt_rec_t g_events[MAX_EVENTS];
static size_t g_event_count = 0;

void input_gamepad_diff_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "VSF_ASSERT failed: %s at %s:%d\n", expr, file, line);
    abort();
}

static void check_cond(bool cond, const char *expr, int line)
{
    if (!cond) {
        fprintf(stderr, "CHECK failed: %s at line %d\n", expr, line);
        abort();
    }
}

#define CHECK(expr) check_cond((expr), #expr, __LINE__)

static void on_gamepad_notifier(vk_input_notifier_t *notifier, vk_input_type_t type, vk_input_evt_t *evt)
{
    (void)notifier;
    CHECK(g_event_count < MAX_EVENTS);
    vk_gamepad_evt_t *gp = (vk_gamepad_evt_t *)evt;
    gamepad_evt_rec_t *rec = &g_events[g_event_count++];
    rec->type = type;
    rec->dev = evt->dev;
    rec->id = evt->id;
    rec->pre = evt->pre.valu32;
    rec->cur = evt->cur.valu32;
    rec->info = gp->info;
}

static vk_input_item_info_t g_layout[GAMEPAD_ID_NUM] = {
    VSF_GAMEPAD_DEF_ITEM_INFO(  L_UP,           0,   1,  false),
    VSF_GAMEPAD_DEF_ITEM_INFO(  L_DOWN,         1,   1,  false),
    VSF_GAMEPAD_DEF_ITEM_INFO(  L_LEFT,         2,   1,  false),
    VSF_GAMEPAD_DEF_ITEM_INFO(  L_RIGHT,        3,   1,  false),
    VSF_GAMEPAD_DEF_ITEM_INFO(  R_UP,           4,   1,  false),
    VSF_GAMEPAD_DEF_ITEM_INFO(  R_DOWN,         5,   1,  false),
    VSF_GAMEPAD_DEF_ITEM_INFO(  R_LEFT,         6,   1,  false),
    VSF_GAMEPAD_DEF_ITEM_INFO(  R_RIGHT,        7,   1,  false),
    VSF_GAMEPAD_DEF_ITEM_INFO(  LB,             8,   1,  false),
    VSF_GAMEPAD_DEF_ITEM_INFO(  RB,             9,   1,  false),
    VSF_GAMEPAD_DEF_ITEM_INFO(  LS,             10,  1,  false),
    VSF_GAMEPAD_DEF_ITEM_INFO(  RS,             11,  1,  false),
    VSF_GAMEPAD_DEF_ITEM_INFO(  MENU_LEFT,      12,  1,  false),
    VSF_GAMEPAD_DEF_ITEM_INFO(  MENU_RIGHT,     13,  1,  false),
    VSF_GAMEPAD_DEF_ITEM_INFO(  MENU_MAIN,      14,  1,  false),
    VSF_GAMEPAD_DEF_ITEM_INFO(  DPAD,           18,  4,  false),
    VSF_GAMEPAD_DEF_ITEM_INFO_LINEAR(   LT,     24,  8,  false, false),
    VSF_GAMEPAD_DEF_ITEM_INFO_LINEAR(   RT,     32,  8,  false, false),
    VSF_GAMEPAD_DEF_ITEM_INFO_LINEAR(   LX,     40,  16, true,  false),
    VSF_GAMEPAD_DEF_ITEM_INFO_LINEAR(   LY,     56,  16, true,  true),
    VSF_GAMEPAD_DEF_ITEM_INFO_LINEAR(   RX,     76,  12, false, false),
    VSF_GAMEPAD_DEF_ITEM_INFO_LINEAR(   RY,     96,  16, true,  true),
};

static uint32_t ref_extract_bits(const uint8_t *buf, uint32_t bit_offset, uint32_t bit_len)
{
    uint32_t val = 0;
    for (uint32_t i = 0; i < bit_len; i++) {
        uint32_t pos = bit_offset + i;
        uint32_t bit = (uint32_t)((buf[pos >> 3] >> (pos & 7U)) & 1U);
        val |= bit << i;
    }
    return val;
}

static void ref_write_bits(uint8_t *buf, uint32_t bit_offset, uint32_t bit_len, uint32_t val)
{
    for (uint32_t i = 0; i < bit_len; i++) {
        uint32_t pos = bit_offset + i;
        uint8_t mask = (uint8_t)(1U << (pos & 7U));
        if ((val >> i) & 1U) {
            buf[pos >> 3] |= mask;
        } else {
            buf[pos >> 3] &= (uint8_t)~mask;
        }
    }
}

static size_t verify_pair(void *dev, uint8_t pre[REPORT_BYTES], uint8_t cur[REPORT_BYTES])
{
    bool expected_changed[GAMEPAD_ID_NUM];
    uint32_t expected_pre[GAMEPAD_ID_NUM];
    uint32_t expected_cur[GAMEPAD_ID_NUM];
    size_t expected_count = 0;

    memset(expected_changed, 0, sizeof(expected_changed));
    memset(expected_pre, 0, sizeof(expected_pre));
    memset(expected_cur, 0, sizeof(expected_cur));

    for (size_t id = 0; id < GAMEPAD_ID_NUM; id++) {
        if (g_layout[id].bitlen == 0) {
            continue;
        }
        uint32_t pv = ref_extract_bits(pre, g_layout[id].offset, g_layout[id].bitlen);
        uint32_t cv = ref_extract_bits(cur, g_layout[id].offset, g_layout[id].bitlen);
        expected_pre[id] = pv;
        expected_cur[id] = cv;
        if (pv != cv) {
            expected_changed[id] = true;
            expected_count++;
        }
    }

    g_event_count = 0;
    vk_gamepad_input_parse(dev, g_layout, pre, cur);

    if (expected_count == 0) {
        CHECK(g_event_count == 0);
        return 0;
    }

    CHECK(g_event_count == expected_count + 1);

    size_t seen[GAMEPAD_ID_NUM];
    memset(seen, 0, sizeof(seen));
    size_t dummy_count = 0;

    for (size_t i = 0; i < g_event_count; i++) {
        const gamepad_evt_rec_t *e = &g_events[i];
        CHECK((int)e->type == (int)VSF_INPUT_TYPE_GAMEPAD);
        CHECK(e->dev == dev);
        if (e->id == GAMEPAD_ID_DUMMY) {
            dummy_count++;
            CHECK(i == g_event_count - 1);
        } else {
            CHECK(i < g_event_count - 1);
            CHECK(e->id < GAMEPAD_ID_NUM);
            size_t id = (size_t)e->id;
            CHECK(g_layout[id].bitlen > 0);
            CHECK(expected_changed[id]);
            CHECK(e->pre == expected_pre[id]);
            CHECK(e->cur == expected_cur[id]);
            CHECK(e->info.item == g_layout[id].item);
            CHECK(e->info.offset == g_layout[id].offset);
            CHECK(e->info.bitlen == g_layout[id].bitlen);
            seen[id]++;
        }
    }

    CHECK(dummy_count == 1);
    for (size_t id = 0; id < GAMEPAD_ID_NUM; id++) {
        if (expected_changed[id]) {
            CHECK(seen[id] == 1);
        } else {
            CHECK(seen[id] == 0);
        }
    }
    return expected_count;
}

static uint32_t g_rng = 0x17617801U;

static uint32_t next_u32(void)
{
    uint32_t x = g_rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_rng = x;
    return x;
}

int main(void)
{
    int dev_sentinel = 0x42;
    void *dev = &dev_sentinel;

    vk_input_notifier_t notifier;
    memset(&notifier, 0, sizeof(notifier));
    notifier.on_evt = on_gamepad_notifier;
    notifier.dev = dev;
    notifier.mask = (vk_input_mask_t)(1U << VSF_INPUT_TYPE_GAMEPAD);
    vk_input_notifier_register(&notifier);

    uint8_t pre[REPORT_BYTES];
    uint8_t cur[REPORT_BYTES];
    size_t total_pairs = 0;
    size_t empty_batches = 0;
    size_t multi_field_batches = 0;

    memset(pre, 0, sizeof(pre));
    memset(cur, 0, sizeof(cur));
    CHECK(verify_pair(dev, pre, cur) == 0);
    total_pairs++;
    empty_batches++;

    memset(pre, 0xA5, sizeof(pre));
    memset(cur, 0xA5, sizeof(cur));
    CHECK(verify_pair(dev, pre, cur) == 0);
    total_pairs++;
    empty_batches++;

    memset(pre, 0, sizeof(pre));
    memset(cur, 0, sizeof(cur));
    ref_write_bits(cur, 15, 3, 0x7U);
    ref_write_bits(cur, 22, 2, 0x3U);
    ref_write_bits(cur, 72, 4, 0xFU);
    ref_write_bits(cur, 88, 8, 0xFFU);
    ref_write_bits(cur, 112, 16, 0xFFFFU);
    CHECK(verify_pair(dev, pre, cur) == 0);
    total_pairs++;
    empty_batches++;

    for (size_t id = 1; id < GAMEPAD_ID_NUM; id++) {
        if (g_layout[id].bitlen == 0) {
            continue;
        }
        memset(pre, 0, sizeof(pre));
        memset(cur, 0, sizeof(cur));
        uint32_t max_val = (1U << g_layout[id].bitlen) - 1U;
        ref_write_bits(cur, g_layout[id].offset, g_layout[id].bitlen, max_val);
        CHECK(verify_pair(dev, pre, cur) == 1);
        total_pairs++;

        CHECK(verify_pair(dev, cur, pre) == 1);
        total_pairs++;
    }

    const size_t pair_ids[] = {
        GAMEPAD_ID_LU, GAMEPAD_ID_RB, GAMEPAD_ID_DPAD,
        GAMEPAD_ID_LT, GAMEPAD_ID_LX, GAMEPAD_ID_RX, GAMEPAD_ID_RY,
    };
    const size_t num_pair_ids = sizeof(pair_ids) / sizeof(pair_ids[0]);
    for (size_t a = 0; a < num_pair_ids; a++) {
        for (size_t b = a + 1; b < num_pair_ids; b++) {
            memset(pre, 0, sizeof(pre));
            memset(cur, 0, sizeof(cur));
            size_t ia = pair_ids[a];
            size_t ib = pair_ids[b];
            ref_write_bits(pre, g_layout[ia].offset, g_layout[ia].bitlen, 0U);
            ref_write_bits(cur, g_layout[ia].offset, g_layout[ia].bitlen, 1U);
            uint32_t vb = (g_layout[ib].bitlen == 1) ? 1U : ((1U << g_layout[ib].bitlen) - 1U);
            ref_write_bits(pre, g_layout[ib].offset, g_layout[ib].bitlen, 0U);
            ref_write_bits(cur, g_layout[ib].offset, g_layout[ib].bitlen, vb);
            CHECK(verify_pair(dev, pre, cur) == 2);
            total_pairs++;
            multi_field_batches++;
        }
    }

    memset(pre, 0x00, sizeof(pre));
    memset(cur, 0xFF, sizeof(cur));
    size_t all_changed = verify_pair(dev, pre, cur);
    CHECK(all_changed == 22);
    total_pairs++;
    multi_field_batches++;

    for (size_t iter = 0; iter < 10000; iter++) {
        for (size_t j = 0; j < REPORT_BYTES; j++) {
            pre[j] = (uint8_t)(next_u32() & 0xFFU);
        }
        uint32_t mode = next_u32() % 4U;
        if (mode == 0) {
            memcpy(cur, pre, REPORT_BYTES);
        } else if (mode == 1) {
            memcpy(cur, pre, REPORT_BYTES);
            size_t idx = 1 + (next_u32() % (GAMEPAD_ID_NUM - 1));
            if (g_layout[idx].bitlen > 0) {
                uint32_t mask = (1U << g_layout[idx].bitlen) - 1U;
                uint32_t oldv = ref_extract_bits(pre, g_layout[idx].offset, g_layout[idx].bitlen);
                uint32_t newv = (oldv ^ 1U) & mask;
                ref_write_bits(cur, g_layout[idx].offset, g_layout[idx].bitlen, newv);
            }
        } else if (mode == 2) {
            memcpy(cur, pre, REPORT_BYTES);
            for (int k = 0; k < 2; k++) {
                size_t idx = pair_ids[next_u32() % num_pair_ids];
                uint32_t mask = (1U << g_layout[idx].bitlen) - 1U;
                uint32_t newv = next_u32() & mask;
                ref_write_bits(cur, g_layout[idx].offset, g_layout[idx].bitlen, newv);
            }
        } else {
            for (size_t j = 0; j < REPORT_BYTES; j++) {
                cur[j] = (uint8_t)(next_u32() & 0xFFU);
            }
        }
        size_t n = verify_pair(dev, pre, cur);
        total_pairs++;
        if (n == 0) {
            empty_batches++;
        } else if (n >= 2) {
            multi_field_batches++;
        }
    }

    vk_input_notifier_unregister(&notifier);

    printf("PASS input_gamepad_diff: pairs=%zu empty_batches=%zu multi_field_batches=%zu\n",
           total_pairs, empty_batches, multi_field_batches);
    return 0;
}
