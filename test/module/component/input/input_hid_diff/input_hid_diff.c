#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "vsf_usr_cfg.h"
#include "component/input/vsf_input.h"

uint_fast16_t get_unaligned_le16(const void *p)
{
    uint16_t v;
    memcpy(&v, p, sizeof(v));
    return v;
}

uint_fast32_t get_unaligned_le32(const void *p)
{
    uint32_t v;
    memcpy(&v, p, sizeof(v));
    return v;
}

typedef struct {
    void *ptr;
    size_t size;
} alloc_rec_t;

static alloc_rec_t g_allocs[4096];
static size_t g_alloc_count = 0;
static size_t g_live_allocs = 0;
static size_t g_total_allocs = 0;
static size_t g_fail_after = (size_t)-1;

void input_hid_diff_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "VSF_ASSERT failed: %s at %s:%d\n", expr, file, line);
    abort();
}

void * input_hid_diff_malloc(uint_fast32_t size)
{
    if (g_total_allocs >= g_fail_after) {
        return NULL;
    }
    void *p = malloc(size == 0 ? 1 : (size_t)size);
    if (p != NULL) {
        g_total_allocs++;
        g_live_allocs++;
        if (g_alloc_count < sizeof(g_allocs) / sizeof(g_allocs[0])) {
            g_allocs[g_alloc_count].ptr = p;
            g_allocs[g_alloc_count].size = size;
            g_alloc_count++;
        }
    }
    return p;
}

void input_hid_diff_free(void *buffer)
{
    if (buffer == NULL) {
        return;
    }
    for (size_t i = 0; i < g_alloc_count; i++) {
        if (g_allocs[i].ptr == buffer) {
            g_allocs[i] = g_allocs[--g_alloc_count];
            g_live_allocs--;
            break;
        }
    }
    free(buffer);
}

static void reset_alloc_tracker(void)
{
    g_alloc_count = 0;
    g_live_allocs = 0;
    g_total_allocs = 0;
    g_fail_after = (size_t)-1;
}

static int g_new_dev_calls = 0;
static int g_free_dev_calls = 0;

void vsf_hid_on_new_dev(vk_input_hid_t *dev)
{
    (void)dev;
    g_new_dev_calls++;
}

void vsf_hid_on_free_dev(vk_input_hid_t *dev)
{
    (void)dev;
    g_free_dev_calls++;
}

typedef struct {
    vk_input_type_t type;
    void *dev;
    uint64_t id;
    uint32_t pre;
    uint32_t cur;
    int notifier_idx;
} evt_log_t;

static evt_log_t g_evt_log[2048];
static size_t g_evt_count = 0;

static void reset_evt_log(void)
{
    g_evt_count = 0;
}

static void on_notifier_evt(vk_input_notifier_t *notifier, vk_input_type_t type, vk_input_evt_t *evt)
{
    if (g_evt_count < sizeof(g_evt_log) / sizeof(g_evt_log[0])) {
        evt_log_t *e = &g_evt_log[g_evt_count++];
        e->type = type;
        e->dev = evt->dev;
        e->id = evt->id;
        e->pre = evt->pre.valu32;
        e->cur = evt->cur.valu32;
        e->notifier_idx = (int)(intptr_t)notifier->param;
    }
}

static uint32_t xorshift32(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static uint32_t ref_buf_get(const uint8_t *buf, uint32_t offset, uint32_t len)
{
    uint32_t res = 0;
    for (uint32_t i = 0; i < len; i++) {
        uint32_t bit = (buf[(offset + i) >> 3] >> ((offset + i) & 7)) & 1u;
        res |= bit << i;
    }
    return res;
}

static void ref_buf_set(uint8_t *buf, uint32_t offset, uint32_t len, uint32_t val)
{
    for (uint32_t i = 0; i < len; i++) {
        uint32_t bytepos = (offset + i) >> 3;
        uint32_t bitpos = (offset + i) & 7;
        if ((val >> i) & 1u) {
            buf[bytepos] |= (uint8_t)(1u << bitpos);
        } else {
            buf[bytepos] &= (uint8_t)~(1u << bitpos);
        }
    }
}

static void fail_diff(const char *msg)
{
    fprintf(stderr, "DIFF FAIL: %s\n", msg);
    exit(1);
}

static void test_bitfield_diff(void)
{
    uint32_t rng = 0x13572468u;
    for (int t = 0; t < 5000; t++) {
        uint8_t dut[32];
        uint8_t ref[32];
        for (size_t i = 0; i < sizeof(dut); i++) {
            uint8_t v = (uint8_t)xorshift32(&rng);
            dut[i] = v;
            ref[i] = v;
        }
        uint32_t len = 1u + (xorshift32(&rng) % 31u);
        uint32_t offset = xorshift32(&rng) % (256u - len);
        uint32_t val = xorshift32(&rng);

        uint32_t g_dut = (uint32_t)vk_input_buf_get_value(dut, (uint_fast8_t)offset, (uint_fast8_t)len);
        uint32_t g_ref = ref_buf_get(ref, offset, len);
        if (g_dut != g_ref) {
            fail_diff("vk_input_buf_get_value mismatch");
        }

        uint32_t op = xorshift32(&rng) % 3u;
        if (op == 0) {
            vk_input_buf_set_value(dut, (uint_fast8_t)offset, (uint_fast8_t)len, val);
            ref_buf_set(ref, offset, len, val);
        } else if (op == 1) {
            vk_input_buf_set(dut, (uint_fast8_t)offset, (uint_fast8_t)len);
            ref_buf_set(ref, offset, len, 0xFFFFFFFFu);
        } else {
            vk_input_buf_clear(dut, (uint_fast8_t)offset, (uint_fast8_t)len);
            ref_buf_set(ref, offset, len, 0u);
        }

        if (memcmp(dut, ref, sizeof(dut)) != 0) {
            fail_diff("vk_input_buf_set/clear/set_value mismatch");
        }
    }
    printf("[PASS] bitfield_diff (5000 trials)\n");
}

static void test_notifier_diff(void)
{
    vk_input_notifier_t n[4];
    bool reg[4] = { false, false, false, false };
    int dev_tokens[3] = { 1, 2, 3 };
    uint32_t rng = 0xCAFEBABEu;

    memset(n, 0, sizeof(n));
    for (int i = 0; i < 4; i++) {
        n[i].on_evt = on_notifier_evt;
        n[i].param = (void *)(intptr_t)i;
    }

    for (int step = 0; step < 2000; step++) {
        uint32_t act = xorshift32(&rng) % 3u;
        if (act == 0) {
            int idx = (int)(xorshift32(&rng) % 4u);
            if (!reg[idx]) {
                uint32_t dev_sel = xorshift32(&rng) % 3u;
                n[idx].dev = dev_sel == 0 ? NULL : &dev_tokens[dev_sel - 1];
                uint32_t m = 0;
                if (xorshift32(&rng) & 1u) m |= (1u << VSF_INPUT_TYPE_HID);
                if (xorshift32(&rng) & 1u) m |= (1u << VSF_INPUT_TYPE_GAMEPAD);
                n[idx].mask = m;
                vk_input_notifier_register(&n[idx]);
                if ((n[idx].mask & (1u << VSF_INPUT_TYPE_SYNC)) == 0) {
                    fail_diff("register did not set VSF_INPUT_TYPE_SYNC mask bit");
                }
                reg[idx] = true;
            }
        } else if (act == 1) {
            int idx = (int)(xorshift32(&rng) % 4u);
            if (reg[idx]) {
                vk_input_notifier_unregister(&n[idx]);
                reg[idx] = false;
            }
        } else {
            vk_input_type_t types[3] = {
                (vk_input_type_t)VSF_INPUT_TYPE_HID,
                (vk_input_type_t)VSF_INPUT_TYPE_GAMEPAD,
                (vk_input_type_t)VSF_INPUT_TYPE_SYNC,
            };
            vk_input_type_t tp = types[xorshift32(&rng) % 3u];
            void *dev = &dev_tokens[xorshift32(&rng) % 2u];
            vk_input_evt_t evt;
            memset(&evt, 0, sizeof(evt));
            evt.dev = dev;
            evt.id = xorshift32(&rng);
            evt.cur.valu32 = xorshift32(&rng);

            reset_evt_log();
            vsf_input_on_evt(tp, &evt);

            uint32_t expected_mask = 0;
            for (int i = 0; i < 4; i++) {
                if (reg[i] && (n[i].dev == NULL || n[i].dev == dev) && (n[i].mask & (1u << tp))) {
                    expected_mask |= (1u << i);
                }
            }
            uint32_t got_mask = 0;
            for (size_t k = 0; k < g_evt_count; k++) {
                if (g_evt_log[k].type != tp || g_evt_log[k].dev != dev || g_evt_log[k].id != evt.id) {
                    fail_diff("notifier event payload mismatch");
                }
                if (got_mask & (1u << g_evt_log[k].notifier_idx)) {
                    fail_diff("duplicate notifier delivery");
                }
                got_mask |= (1u << g_evt_log[k].notifier_idx);
            }
            if (got_mask != expected_mask) {
                fail_diff("notifier delivery set mismatch");
            }
        }
    }

    for (int i = 0; i < 4; i++) {
        if (reg[i]) {
            vk_input_notifier_unregister(&n[i]);
        }
    }
    printf("[PASS] notifier_diff (2000 steps)\n");
}

static void test_gamepad_diff(void)
{
    vk_input_item_info_t info[GAMEPAD_ID_NUM];
    memset(info, 0, sizeof(info));
    uint32_t off = 0;
    for (int i = 0; i < GAMEPAD_ID_NUM; i++) {
        uint32_t blen = (i >= GAMEPAD_ID_ANALOG_MIN && i <= GAMEPAD_ID_ANALOG_MAX) ? 8u : 1u;
        info[i].item = (uint32_t)i;
        info[i].offset = off;
        info[i].bitlen = blen;
        info[i].is_signed = 0;
        info[i].config = 0;
        off += blen;
    }

    vk_input_notifier_t n;
    memset(&n, 0, sizeof(n));
    n.on_evt = on_notifier_evt;
    n.mask = (1u << VSF_INPUT_TYPE_GAMEPAD);
    n.param = (void *)(intptr_t)0;
    vk_input_notifier_register(&n);

    uint32_t rng = 0x55AA33CCu;
    uint8_t pre[16], cur[16];
    int dummy_dev = 42;

    for (int t = 0; t < 2000; t++) {
        for (size_t i = 0; i < sizeof(pre); i++) {
            pre[i] = (uint8_t)xorshift32(&rng);
            cur[i] = (t % 7 == 0) ? pre[i] : (uint8_t)xorshift32(&rng);
        }

        reset_evt_log();
        vk_gamepad_input_parse(&dummy_dev, info, pre, cur);

        size_t exp_cnt = 0;
        for (int i = GAMEPAD_ID_NUM - 1; i >= 0; i--) {
            uint32_t pv = ref_buf_get(pre, info[i].offset, info[i].bitlen);
            uint32_t cv = ref_buf_get(cur, info[i].offset, info[i].bitlen);
            if (pv != cv) {
                if (exp_cnt >= g_evt_count) {
                    fail_diff("gamepad missing event");
                }
                if (g_evt_log[exp_cnt].id != (uint64_t)i ||
                    g_evt_log[exp_cnt].pre != pv ||
                    g_evt_log[exp_cnt].cur != cv ||
                    g_evt_log[exp_cnt].dev != &dummy_dev) {
                    fail_diff("gamepad event mismatch");
                }
                exp_cnt++;
            }
        }
        if (exp_cnt > 0) {
            if (g_evt_count != exp_cnt + 1 || g_evt_log[exp_cnt].id != GAMEPAD_ID_DUMMY) {
                fail_diff("gamepad trailing GAMEPAD_ID_DUMMY mismatch");
            }
        } else {
            if (g_evt_count != 0) {
                fail_diff("gamepad unexpected event when unchanged");
            }
        }
    }

    vk_input_notifier_unregister(&n);
    printf("[PASS] gamepad_diff (2000 trials)\n");
}

typedef struct {
    uint8_t generic_page;
    uint8_t generic_id;
    uint8_t usage_page;
    uint8_t usage_min;
    uint8_t data_flag;
    uint32_t bit_offset;
    uint32_t report_size;
    uint32_t report_count;
} ref_hid_usage_t;

static void test_hid_valid_diff(void)
{
    vk_input_notifier_t n;
    memset(&n, 0, sizeof(n));
    n.on_evt = on_notifier_evt;
    n.mask = (1u << VSF_INPUT_TYPE_HID);
    n.param = (void *)(intptr_t)0;
    vk_input_notifier_register(&n);

    uint32_t rng = 0xDEADBEEFu;

    for (int t = 0; t < 500; t++) {
        reset_alloc_tracker();
        uint8_t desc[128];
        size_t pos = 0;
        ref_hid_usage_t ref_usages[8];
        size_t ref_unum = 0;
        uint32_t total_bits = 0;

        desc[pos++] = 0x05; desc[pos++] = 0x01;
        desc[pos++] = 0x09; desc[pos++] = 0x05;
        desc[pos++] = 0xA1; desc[pos++] = 0x01;

        int num_fields = 1 + (int)(xorshift32(&rng) % 4u);
        for (int f = 0; f < num_fields; f++) {
            uint8_t upage = (f % 2 == 0) ? 0x09 : 0x01;
            uint32_t rsize = (upage == 0x09) ? 1u : (uint32_t)(4u + (xorshift32(&rng) % 5u));
            uint32_t rcnt = 1u + (xorshift32(&rng) % 4u);
            if (total_bits + rsize * rcnt > 128u) {
                break;
            }
            uint8_t umin = (upage == 0x09) ? 1u : 0x30u;
            uint8_t umax = (uint8_t)(umin + rcnt - 1u);
            uint8_t flag = (xorshift32(&rng) & 1u) ? 0x06u : 0x02u;

            desc[pos++] = 0x05; desc[pos++] = upage;
            desc[pos++] = 0x19; desc[pos++] = umin;
            desc[pos++] = 0x29; desc[pos++] = umax;
            desc[pos++] = 0x15; desc[pos++] = 0x00;
            desc[pos++] = 0x25; desc[pos++] = 0x7F;
            desc[pos++] = 0x75; desc[pos++] = (uint8_t)rsize;
            desc[pos++] = 0x95; desc[pos++] = (uint8_t)rcnt;
            desc[pos++] = 0x81; desc[pos++] = flag;

            ref_hid_usage_t *ru = &ref_usages[ref_unum++];
            ru->generic_page = 0x01;
            ru->generic_id = 0x05;
            ru->usage_page = upage;
            ru->usage_min = umin;
            ru->data_flag = flag;
            ru->bit_offset = total_bits;
            ru->report_size = rsize;
            ru->report_count = rcnt;
            total_bits += rsize * rcnt;
        }
        desc[pos++] = 0xC0;

        uint32_t expected_bytes = (total_bits + 7u) >> 3;
        vk_input_hid_t dev;
        uint_fast8_t got_bytes = vk_hid_parse_desc(&dev, desc, (uint_fast32_t)pos);
        if (got_bytes != expected_bytes) {
            fail_diff("vk_hid_parse_desc size mismatch");
        }
        vk_hid_new_dev(&dev);

        uint8_t prev_buf[32];
        uint8_t cur_buf[32];
        memset(prev_buf, 0, sizeof(prev_buf));

        for (int frame = 0; frame < 10; frame++) {
            memset(cur_buf, 0, sizeof(cur_buf));
            for (uint32_t b = 0; b < expected_bytes; b++) {
                cur_buf[b] = (frame % 4 == 0) ? prev_buf[b] : (uint8_t)xorshift32(&rng);
            }

            reset_evt_log();
            vk_hid_process_input(&dev, cur_buf, expected_bytes);

            size_t exp_cnt = 0;
            for (size_t u = 0; u < ref_unum; u++) {
                ref_hid_usage_t *ru = &ref_usages[u];
                for (uint32_t i = 0; i < ru->report_count; i++) {
                    uint32_t cv = ref_buf_get(cur_buf, ru->bit_offset + i * ru->report_size, ru->report_size);
                    uint32_t pv = ref_buf_get(prev_buf, ru->bit_offset + i * ru->report_size, ru->report_size);
                    bool is_rel = (ru->data_flag & 4u) != 0;
                    if (cv != (is_rel ? 0u : pv)) {
                        uint16_t uid = (uint16_t)(ru->usage_min + i);
                        uint64_t eid = (uint64_t)ru->generic_id
                            | ((uint64_t)ru->generic_page << 8)
                            | ((uint64_t)uid << 16)
                            | ((uint64_t)ru->usage_page << 24);
                        if (exp_cnt >= g_evt_count) {
                            fail_diff("hid missing delta event");
                        }
                        if (g_evt_log[exp_cnt].id != eid ||
                            g_evt_log[exp_cnt].pre != pv ||
                            g_evt_log[exp_cnt].cur != cv) {
                            fail_diff("hid delta event mismatch");
                        }
                        exp_cnt++;
                    }
                }
            }
            if (exp_cnt > 0) {
                if (g_evt_count != exp_cnt + 1 || g_evt_log[exp_cnt].id != 0) {
                    fail_diff("hid trailing sync event mismatch");
                }
            } else {
                if (g_evt_count != 0) {
                    fail_diff("hid unexpected event when unchanged");
                }
            }
            memcpy(prev_buf, cur_buf, expected_bytes);
        }

        vk_hid_free_dev(&dev);
        if (g_live_allocs != 0) {
            fail_diff("vk_hid_free_dev leaked heap allocations");
        }
    }

    vk_input_notifier_unregister(&n);
    printf("[PASS] hid_valid_diff (500 descriptors x 10 frames = 5000 frames)\n");
}

static void check_non_crashing_defects(void)
{
    int confirmed = 0;

    {
        reset_alloc_tracker();
        uint8_t d[] = {
            0x05, 0x01,
            0x09, 0x05,
            0xA1, 0x01,
            0xA4,
            0x05, 0x09,
            0xB4,
            0x19, 0x30,
            0x29, 0x30,
            0x75, 0x08,
            0x95, 0x01,
            0x81, 0x02,
            0xC0,
        };
        vk_input_hid_t dev;
        uint_fast8_t sz = vk_hid_parse_desc(&dev, d, sizeof(d));
        vk_hid_report_t *rep = (vk_hid_report_t *)dev.report_list.head;
        vk_hid_usage_t *u = rep ? (vk_hid_usage_t *)rep->usage_list.head : NULL;
        if (sz == 1 && u != NULL && u->usage_page == 0x09) {
            printf("[DEFECT-CONFIRMED] D1: PUSH/POP no-op (usage_page=%u instead of restored 1)\n", u->usage_page);
            confirmed++;
        }
        vk_hid_free_dev(&dev);

        uint8_t pop_only[] = { 0xB4, 0x05, 0x01, 0x09, 0x30, 0x75, 0x08, 0x95, 0x01, 0x81, 0x02 };
        sz = vk_hid_parse_desc(&dev, pop_only, sizeof(pop_only));
        if (sz != 0) {
            printf("[DEFECT-CONFIRMED] D1b: unmatched POP accepted (ret=%u)\n", (unsigned)sz);
            confirmed++;
        }
        vk_hid_free_dev(&dev);
    }

    {
        reset_alloc_tracker();
        uint8_t d[] = {
            0xC0,
            0xA1, 0x01,
            0x05, 0x01, 0x09, 0x30, 0x75, 0x08, 0x95, 0x01, 0x81, 0x02,
        };
        vk_input_hid_t dev;
        uint_fast8_t sz = vk_hid_parse_desc(&dev, d, sizeof(d));
        if (sz == 1) {
            printf("[DEFECT-CONFIRMED] D2: END_COLLECTION underflow wraps uint8_t (0->255->0) and succeeds\n");
            confirmed++;
        }
        vk_hid_free_dev(&dev);
    }

    {
        reset_alloc_tracker();
        uint8_t d[] = {
            0x05, 0x01, 0x09, 0x05, 0xA1, 0x01,
            0x19, 0x01, 0x29, 0x20,
            0x75, 0x08, 0x95, 0x20, 0x81, 0x02,
            0xC0,
        };
        vk_input_hid_t dev;
        uint_fast8_t sz = vk_hid_parse_desc(&dev, d, sizeof(d));
        if (sz == 0) {
            printf("[DEFECT-CONFIRMED] D3: __vk_hid_get_max_input_size truncates 256-bit report to 0\n");
            confirmed++;
        }
        vk_hid_free_dev(&dev);
    }

    {
        reset_alloc_tracker();
        g_new_dev_calls = 0;
        g_free_dev_calls = 0;
        uint8_t d[] = {
            0x05, 0x01, 0x09, 0x05, 0xA1, 0x01,
            0x75, 0x08, 0x95, 0x01, 0x81, 0x02,
        };
        vk_input_hid_t dev;
        uint_fast8_t sz = vk_hid_parse_desc(&dev, d, sizeof(d));
        if (sz == 0 && g_new_dev_calls == 0 && g_free_dev_calls == 1) {
            printf("[DEFECT-CONFIRMED] D4: parse error invokes vsf_hid_on_free_dev without vk_hid_new_dev\n");
            confirmed++;
        }
    }

    {
        reset_alloc_tracker();
        g_free_dev_calls = 0;
        uint8_t d[] = { 0x05, 0x01, 0x09, 0x30, 0x75, 0x08, 0x95, 0x01, 0x81, 0x02 };
        vk_input_hid_t dev;
        vk_hid_parse_desc(&dev, d, sizeof(d));
        vk_hid_free_dev(&dev);
        vk_hid_free_dev(&dev);
        if (g_free_dev_calls == 2 && g_live_allocs == 0) {
            printf("[DEFECT-CONFIRMED] D5: repeated vk_hid_free_dev calls vsf_hid_on_free_dev twice\n");
            confirmed++;
        }
    }

    {
        reset_alloc_tracker();
        uint8_t d[] = {
            0x05, 0x08, 0x09, 0x01, 0x09, 0x02,
            0x75, 0x08, 0x95, 0x02, 0x91, 0x02,
        };
        vk_input_hid_t dev;
        vk_hid_parse_desc(&dev, d, sizeof(d));
        vk_hid_report_t *rep = (vk_hid_report_t *)dev.report_list.head;
        vk_hid_usage_t *u0 = rep ? (vk_hid_usage_t *)rep->usage_list.head : NULL;
        vk_hid_usage_t *u1 = u0 ? (vk_hid_usage_t *)u0->usage_node.next : NULL;
        if (u0 && u1 && u0->data_flag == 0x02 && u1->data_flag == 0x08) {
            printf("[DEFECT-CONFIRMED] D6: HID_ITEM_OUTPUT overwrites value -> u1.data_flag=%u (expected 2)\n", u1->data_flag);
            confirmed++;
        }
        vk_hid_free_dev(&dev);
    }

    {
        uint8_t buf[40];
        memset(buf, 0, sizeof(buf));
        buf[0] = 0xAA;
        buf[32] = 0x55;
        uint_fast32_t v = vk_input_buf_get_value(buf, (uint_fast8_t)256, 8);
        if (v == 0xAA) {
            printf("[DEFECT-CONFIRMED] D7: vk_input_buf_get_value 8-bit offset wraps 256->0 (read 0x%02X instead of 0x55)\n", (unsigned)v);
            confirmed++;
        }
    }

    {
        reset_alloc_tracker();
        uint8_t d[] = { 0x05, 0x01, 0x14, 0x25, 0x01, 0x09, 0x30, 0x75, 0x08, 0x95, 0x01, 0x81, 0x02 };
        vk_input_hid_t dev;
        uint_fast8_t sz = vk_hid_parse_desc(&dev, d, sizeof(d));
        if (sz == 0) {
            printf("[DEFECT-CONFIRMED] D8: HID_ITEM_LOGI_MINI size=0 rejected (HID 1.11 allows size=0)\n");
            confirmed++;
        }
    }

    {
        vk_input_item_info_t dummy[1];
        memset(dummy, 0, sizeof(dummy));
        uint8_t a[4] = {0}, b[4] = {0};
        vk_input_parser_t p;
        memset(&p, 0, sizeof(p));
        p.info = dummy;
        p.num = 0;
        vk_input_item_info_t *r = vk_input_parse(&p, a, b);
        if (r == NULL && p.num == 255) {
            printf("[DEFECT-CONFIRMED] D9: vk_input_parse with num=0 underflows uint8_t num to 255\n");
            confirmed++;
        }
    }

    printf("[PASS] non_crashing_defects confirmed=%d\n", confirmed);
}

static int run_repro(const char *arg)
{
    if (strcmp(arg, "--repro-trunc-short") == 0) {
        uint8_t *buf = malloc(2);
        buf[0] = 0x06;
        buf[1] = 0x01;
        vk_input_hid_t dev;
        vk_hid_parse_desc(&dev, buf, 2);
        vk_hid_free_dev(&dev);
        free(buf);
        return 0;
    }
    if (strcmp(arg, "--repro-trunc-long") == 0) {
        uint8_t *buf = malloc(1);
        buf[0] = 0xFE;
        vk_input_hid_t dev;
        vk_hid_parse_desc(&dev, buf, 1);
        vk_hid_free_dev(&dev);
        free(buf);
        return 0;
    }
    if (strcmp(arg, "--repro-usage-oob") == 0) {
        uint8_t d[] = {
            0x05, 0x09, 0x09, 0x01,
            0x75, 0x01, 0x95, 0x28,
            0x81, 0x02,
        };
        vk_input_hid_t dev;
        vk_hid_parse_desc(&dev, d, sizeof(d));
        vk_hid_free_dev(&dev);
        return 0;
    }
    if (strcmp(arg, "--repro-report-id-oob") == 0) {
        uint8_t d[] = {
            0x05, 0x01, 0x09, 0x05, 0xA1, 0x01,
            0x85, 0x01,
            0x19, 0x30, 0x29, 0x30,
            0x75, 0x08, 0x95, 0x01, 0x81, 0x02,
            0xC0,
        };
        vk_input_hid_t dev;
        vk_hid_parse_desc(&dev, d, sizeof(d));
        uint8_t *pkt = malloc(2);
        pkt[0] = 0x01;
        pkt[1] = 0x42;
        vk_hid_process_input(&dev, pkt, 2);
        free(pkt);
        vk_hid_free_dev(&dev);
        return 0;
    }
    if (strcmp(arg, "--repro-short-input-oob") == 0) {
        uint8_t d[] = {
            0x05, 0x01, 0x09, 0x05, 0xA1, 0x01,
            0x19, 0x30, 0x29, 0x33,
            0x75, 0x08, 0x95, 0x04, 0x81, 0x02,
            0xC0,
        };
        vk_input_hid_t dev;
        vk_hid_parse_desc(&dev, d, sizeof(d));
        uint8_t *pkt = malloc(1);
        pkt[0] = 0x11;
        vk_hid_process_input(&dev, pkt, 1);
        free(pkt);
        vk_hid_free_dev(&dev);
        return 0;
    }
    if (strcmp(arg, "--repro-grow-input-oob") == 0) {
        uint8_t d[] = {
            0x05, 0x01, 0x09, 0x05, 0xA1, 0x01,
            0x19, 0x30, 0x29, 0x31,
            0x75, 0x08, 0x95, 0x02, 0x81, 0x02,
            0xC0,
        };
        vk_input_hid_t dev;
        vk_hid_parse_desc(&dev, d, sizeof(d));
        uint8_t *p1 = malloc(2);
        p1[0] = 1; p1[1] = 2;
        vk_hid_process_input(&dev, p1, 2);
        uint8_t *p2 = malloc(8);
        memset(p2, 0x5A, 8);
        vk_hid_process_input(&dev, p2, 8);
        free(p1);
        free(p2);
        vk_hid_free_dev(&dev);
        return 0;
    }
    if (strcmp(arg, "--repro-shift-ub") == 0) {
        uint8_t buf[4] = { 0x01, 0x02, 0x03, 0x80 };
        volatile uint_fast32_t v = vk_input_buf_get_value(buf, 0, 32);
        (void)v;
        return 0;
    }
    if (strcmp(arg, "--repro-mul-overflow") == 0) {
        uint8_t d[] = {
            0x05, 0x01, 0x19, 0x30, 0x29, 0x30,
            0x76, 0xFF, 0xFF,
            0x96, 0xFF, 0xFF,
            0x81, 0x02,
        };
        vk_input_hid_t dev;
        vk_hid_parse_desc(&dev, d, sizeof(d));
        vk_hid_free_dev(&dev);
        return 0;
    }
    if (strcmp(arg, "--repro-reparse-leak") == 0) {
        uint8_t d[] = { 0x05, 0x01, 0x09, 0x30, 0x75, 0x08, 0x95, 0x01, 0x81, 0x02 };
        vk_input_hid_t dev;
        vk_hid_parse_desc(&dev, d, sizeof(d));
        vk_hid_parse_desc(&dev, d, sizeof(d));
        vk_hid_free_dev(&dev);
        memset(g_allocs, 0, sizeof(g_allocs));
        return 0;
    }
    fprintf(stderr, "Unknown repro: %s\n", arg);
    return 2;
}

static void test_hid_bounds_and_truncation(void)
{
    {
        reset_alloc_tracker();
        uint8_t *buf = malloc(2);
        buf[0] = 0x0A;
        buf[1] = 0x0A;
        vk_input_hid_t dev;
        uint_fast8_t sz = vk_hid_parse_desc(&dev, buf, 2);
        if (sz != 0 || g_live_allocs != 0) {
            fail_diff("truncated 2-byte short item (0x0A 0x0A) not rejected cleanly");
        }
        free(buf);
    }
    {
        reset_alloc_tracker();
        uint8_t *buf = malloc(1);
        buf[0] = 0xFE;
        vk_input_hid_t dev;
        uint_fast8_t sz = vk_hid_parse_desc(&dev, buf, 1);
        if (sz != 0 || g_live_allocs != 0) {
            fail_diff("truncated 1-byte long item (0xFE) not rejected cleanly");
        }
        free(buf);
    }
    {
        reset_alloc_tracker();
        uint8_t *buf = malloc(3);
        buf[0] = 0xFE;
        buf[1] = 0x05;
        buf[2] = 0x01;
        vk_input_hid_t dev;
        uint_fast8_t sz = vk_hid_parse_desc(&dev, buf, 3);
        if (sz != 0 || g_live_allocs != 0) {
            fail_diff("truncated long item payload not rejected cleanly");
        }
        free(buf);
    }
    {
        reset_alloc_tracker();
        uint8_t d[] = { 0xC0 };
        vk_input_hid_t dev;
        uint_fast8_t sz = vk_hid_parse_desc(&dev, d, sizeof(d));
        if (sz != 0 || g_live_allocs != 0) {
            fail_diff("unmatched END_COLLECTION not rejected cleanly");
        }
    }
    {
        reset_alloc_tracker();
        uint8_t d[] = {
            0x05, 0x01, 0x09, 0x05, 0xA1, 0x01,
            0x19, 0x01, 0x29, 0x20,
            0x75, 0x08, 0x95, 0x20, 0x81, 0x02,
            0xC0,
        };
        vk_input_hid_t dev;
        uint_fast8_t sz = vk_hid_parse_desc(&dev, d, sizeof(d));
        if (sz != 32) {
            fail_diff("256-bit HID report max_input_size truncated");
        }
        vk_hid_free_dev(&dev);
        if (g_live_allocs != 0) {
            fail_diff("256-bit HID report leaked allocations");
        }
    }
    printf("[PASS] hid_bounds_and_truncation\n");
}

int main(int argc, char **argv)
{
    if (argc > 1) {
        return run_repro(argv[1]);
    }
    test_bitfield_diff();
    test_notifier_diff();
    test_gamepad_diff();
    test_hid_valid_diff();
    test_hid_bounds_and_truncation();
    check_non_crashing_defects();
    printf("=== ALL INPUT_HID DIFF TESTS PASSED ===\n");
    return 0;
}
