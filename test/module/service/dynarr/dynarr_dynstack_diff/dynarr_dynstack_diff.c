#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "service/dynarr/vsf_dynarr.h"
#include "service/dynstack/vsf_dynstack.h"
#include "service/heap/vsf_heap.h"

static int g_fail_after = -1;
static int g_live_allocs = 0;
static int g_total_allocs = 0;
static int g_total_frees = 0;

static void mock_heap_reset(void)
{
    g_fail_after = -1;
    g_live_allocs = 0;
    g_total_allocs = 0;
    g_total_frees = 0;
}

static void mock_heap_fail_after(int n)
{
    g_fail_after = n;
}

void * vsf_heap_malloc_imp(uint_fast32_t size)
{
    if (g_fail_after == 0) {
        return NULL;
    }
    if (g_fail_after > 0) {
        g_fail_after--;
    }
    void *p = calloc(1, size ? (size_t)size : 1);
    if (p != NULL) {
        g_live_allocs++;
        g_total_allocs++;
    }
    return p;
}

void vsf_heap_free_imp(void *buffer)
{
    if (buffer != NULL) {
        g_live_allocs--;
        g_total_frees++;
        free(buffer);
    }
}

static uint32_t g_rng_state = 0x13579BDFu;
static uint32_t rng_next(void)
{
    uint32_t x = g_rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_rng_state = x;
    return x;
}

static int fail_msg(const char *msg)
{
    fprintf(stderr, "FAIL: %s\n", msg);
    return 1;
}

static int expected_allocs(uint32_t len, uint8_t item_bitlen, uint8_t buf_bitlen)
{
    uint32_t ipb = 1u << item_bitlen;
    uint32_t bpt = 1u << buf_bitlen;
    uint32_t bufs = len ? ((len + ipb - 1u) >> item_bitlen) : 0u;
    uint32_t tables = bufs ? ((bufs + bpt - 1u) >> buf_bitlen) : 0u;
    return (int)(bufs + tables);
}

static int test_dynarr_witnesses(void)
{
    vsf_dynarr_t arr;
    uint32_t *p;
    vsf_err_t err;

    mock_heap_reset();
    memset(&arr, 0, sizeof(arr));
    arr.item_size = sizeof(uint32_t);
    arr.item_num_per_buf_bitlen = 2;
    arr.buf_num_per_table_bitlen = 2;
    if (vsf_dynarr_init(&arr) != VSF_ERR_NONE) {
        return fail_msg("dynarr init");
    }

    if (vsf_dynarr_set_size(&arr, 1) != VSF_ERR_NONE) {
        return fail_msg("dynarr initial set_size(1)");
    }
    p = (uint32_t *)vsf_dynarr_get(&arr, 0);
    if (!p) {
        return fail_msg("dynarr get(0)");
    }
    *p = 0xCAFEBABEu;
    int base_allocs = g_live_allocs;

    mock_heap_fail_after(0);
    err = vsf_dynarr_set_size(&arr, 5);
    mock_heap_fail_after(-1);
    if (err != VSF_ERR_NOT_ENOUGH_RESOURCES) {
        return fail_msg("dynarr first-block reject expected VSF_ERR_NOT_ENOUGH_RESOURCES");
    }
    if (vsf_dynarr_get_size(&arr) != 1) {
        fprintf(stderr, "FAIL: dynarr first-block reject dirty len=%u (expect 1)\n",
                (unsigned)vsf_dynarr_get_size(&arr));
        return 1;
    }
    p = (uint32_t *)vsf_dynarr_get(&arr, 0);
    if (!p || *p != 0xCAFEBABEu || vsf_dynarr_get(&arr, 1) != NULL) {
        return fail_msg("dynarr first-block reject corrupted element or OOB visible");
    }
    if (g_live_allocs != base_allocs) {
        fprintf(stderr, "FAIL: dynarr first-block reject leaked allocs live=%d base=%d\n",
                g_live_allocs, base_allocs);
        return 1;
    }

    mock_heap_fail_after(1);
    err = vsf_dynarr_set_size(&arr, 9);
    mock_heap_fail_after(-1);
    if (err != VSF_ERR_NOT_ENOUGH_RESOURCES) {
        return fail_msg("dynarr midway reject expected VSF_ERR_NOT_ENOUGH_RESOURCES");
    }
    if (vsf_dynarr_get_size(&arr) != 1) {
        fprintf(stderr, "FAIL: dynarr midway reject dirty len=%u (expect 1)\n",
                (unsigned)vsf_dynarr_get_size(&arr));
        return 1;
    }
    p = (uint32_t *)vsf_dynarr_get(&arr, 0);
    if (!p || *p != 0xCAFEBABEu) {
        return fail_msg("dynarr midway reject corrupted element");
    }
    if (g_live_allocs != base_allocs) {
        fprintf(stderr, "FAIL: dynarr midway reject leaked allocs live=%d base=%d\n",
                g_live_allocs, base_allocs);
        return 1;
    }

    vsf_dynarr_fini(&arr);
    if (g_live_allocs != 0) {
        return fail_msg("dynarr fini live_allocs != 0");
    }

    for (int fail_at = 0; fail_at <= 5; fail_at++) {
        mock_heap_reset();
        memset(&arr, 0, sizeof(arr));
        arr.item_size = sizeof(uint32_t);
        arr.item_num_per_buf_bitlen = 1;
        arr.buf_num_per_table_bitlen = 1;
        vsf_dynarr_init(&arr);

        if (vsf_dynarr_set_size(&arr, 1) != VSF_ERR_NONE) {
            return fail_msg("dynarr cross-table init set_size(1)");
        }
        *(uint32_t *)vsf_dynarr_get(&arr, 0) = 0x11223344u;
        base_allocs = g_live_allocs;

        mock_heap_fail_after(fail_at);
        err = vsf_dynarr_set_size(&arr, 9);
        mock_heap_fail_after(-1);
        if (err != VSF_ERR_NOT_ENOUGH_RESOURCES) {
            return fail_msg("dynarr cross-table reject expected error");
        }
        if (vsf_dynarr_get_size(&arr) != 1) {
            fprintf(stderr, "FAIL: dynarr cross-table fail_at=%d dirty len=%u\n",
                    fail_at, (unsigned)vsf_dynarr_get_size(&arr));
            return 1;
        }
        if (*(uint32_t *)vsf_dynarr_get(&arr, 0) != 0x11223344u) {
            return fail_msg("dynarr cross-table corrupted elem");
        }
        if (g_live_allocs != base_allocs) {
            fprintf(stderr, "FAIL: dynarr cross-table fail_at=%d leak live=%d base=%d\n",
                    fail_at, g_live_allocs, base_allocs);
            return 1;
        }
        vsf_dynarr_fini(&arr);
        if (g_live_allocs != 0) {
            return fail_msg("dynarr cross-table fini leak");
        }
    }

    for (int fail_at = 0; fail_at <= 5; fail_at++) {
        mock_heap_reset();
        memset(&arr, 0, sizeof(arr));
        arr.item_size = sizeof(uint32_t);
        arr.item_num_per_buf_bitlen = 1;
        arr.buf_num_per_table_bitlen = 1;
        vsf_dynarr_init(&arr);

        mock_heap_fail_after(fail_at);
        err = vsf_dynarr_set_size(&arr, 7);
        mock_heap_fail_after(-1);
        if (err != VSF_ERR_NOT_ENOUGH_RESOURCES) {
            return fail_msg("dynarr empty-start reject expected error");
        }
        if (vsf_dynarr_get_size(&arr) != 0 || g_live_allocs != 0) {
            fprintf(stderr, "FAIL: dynarr empty-start fail_at=%d len=%u live=%d\n",
                    fail_at, (unsigned)vsf_dynarr_get_size(&arr), g_live_allocs);
            return 1;
        }
        vsf_dynarr_fini(&arr);
    }

    return 0;
}

static int test_dynarr_diff_random(void)
{
    const uint8_t cfgs[][2] = { {1, 1}, {1, 2}, {2, 2}, {2, 3} };
    const uint32_t max_len = 24;
    uint32_t ref[24];

    for (size_t c = 0; c < sizeof(cfgs) / sizeof(cfgs[0]); c++) {
        vsf_dynarr_t arr;
        uint32_t ref_len = 0;

        mock_heap_reset();
        memset(&arr, 0, sizeof(arr));
        arr.item_size = sizeof(uint32_t);
        arr.item_num_per_buf_bitlen = cfgs[c][0];
        arr.buf_num_per_table_bitlen = cfgs[c][1];
        vsf_dynarr_init(&arr);
        memset(ref, 0, sizeof(ref));

        for (int step = 0; step < 2000; step++) {
            uint32_t op = rng_next() % 10;
            if (op < 5) {
                uint32_t target = rng_next() % (max_len + 1);
                bool inject_oom = (rng_next() % 3 == 0);
                int fail_at = inject_oom ? (int)(rng_next() % 6) : -1;
                mock_heap_fail_after(fail_at);
                vsf_err_t err = vsf_dynarr_set_size(&arr, target);
                mock_heap_fail_after(-1);
                if (err == VSF_ERR_NONE) {
                    if (target > ref_len) {
                        for (uint32_t i = ref_len; i < target; i++) {
                            uint32_t v = rng_next();
                            ref[i] = v;
                            *(uint32_t *)vsf_dynarr_get(&arr, i) = v;
                        }
                    }
                    ref_len = target;
                } else {
                    if (err != VSF_ERR_NOT_ENOUGH_RESOURCES) {
                        return fail_msg("dynarr random unexpected error code");
                    }
                }
            } else if (op < 9 && ref_len > 0) {
                uint32_t idx = rng_next() % ref_len;
                uint32_t v = rng_next();
                ref[idx] = v;
                *(uint32_t *)vsf_dynarr_get(&arr, idx) = v;
            } else {
                vsf_dynarr_fini(&arr);
                ref_len = 0;
            }

            if (vsf_dynarr_get_size(&arr) != ref_len) {
                fprintf(stderr, "FAIL: dynarr random step=%d len=%u ref=%u\n",
                        step, (unsigned)vsf_dynarr_get_size(&arr), (unsigned)ref_len);
                return 1;
            }
            int exp_a = expected_allocs(ref_len, cfgs[c][0], cfgs[c][1]);
            if (g_live_allocs != exp_a) {
                fprintf(stderr, "FAIL: dynarr random step=%d live_allocs=%d expect=%d\n",
                        step, g_live_allocs, exp_a);
                return 1;
            }
            for (uint32_t i = 0; i < ref_len; i++) {
                uint32_t *elem = (uint32_t *)vsf_dynarr_get(&arr, i);
                if (!elem || *elem != ref[i]) {
                    return fail_msg("dynarr random element mismatch");
                }
            }
            if (vsf_dynarr_get(&arr, ref_len) != NULL) {
                return fail_msg("dynarr random OOB get != NULL");
            }
        }
        vsf_dynarr_fini(&arr);
        if (g_live_allocs != 0) {
            return fail_msg("dynarr random end leak");
        }
    }
    return 0;
}

static int test_dynstack_witnesses(void)
{
    vsf_dynstack_t stack;
    uint32_t rec1[2] = { 0x11223344u, 0x55667788u };
    uint32_t rec2[2] = { 0x99AABBCCu, 0xDDEEFF00u };
    uint32_t out[4];

    mock_heap_reset();
    memset(&stack, 0, sizeof(stack));
    stack.item_size = sizeof(rec1);
    stack.item_num_per_buf_bitlen = 2;
    stack.buf_num_per_table_bitlen = 2;
    if (vsf_dynstack_init(&stack) != VSF_ERR_NONE) {
        return fail_msg("dynstack init");
    }

    if (vsf_dynstack_push(&stack, rec1, 1) != VSF_ERR_NONE) {
        return fail_msg("dynstack push rec1");
    }
    for (int i = 0; i < 4; i++) {
        out[i] = 0xDEADBEEFu;
    }

    vsf_err_t err = vsf_dynstack_pop_ext(&stack, out, sizeof(out));
    if (err != VSF_ERR_FAIL) {
        return fail_msg("dynstack short pop_ext expected VSF_ERR_FAIL");
    }
    if (stack.sp != 1) {
        fprintf(stderr, "FAIL: dynstack short pop_ext sp=%u (expect 1)\n",
                (unsigned)stack.sp);
        return 1;
    }
    uint32_t *top = (uint32_t *)vsf_dynstack_get(&stack, 0);
    if (!top || top[0] != rec1[0] || top[1] != rec1[1]) {
        return fail_msg("dynstack short pop_ext corrupted top");
    }
    for (int i = 0; i < 4; i++) {
        if (out[i] != 0xDEADBEEFu) {
            fprintf(stderr, "FAIL: dynstack short pop_ext clobbered out[%d]=0x%08X\n",
                    i, out[i]);
            return 1;
        }
    }

    err = vsf_dynstack_pop_ext(&stack, out, 12);
    if (err != VSF_ERR_FAIL || stack.sp != 1 || out[2] != 0xDEADBEEFu) {
        return fail_msg("dynstack short unaligned pop_ext corrupted state");
    }

    if (vsf_dynstack_push(&stack, rec2, 1) != VSF_ERR_NONE) {
        return fail_msg("dynstack push rec2");
    }
    err = vsf_dynstack_pop_ext(&stack, out, sizeof(out));
    if (err != VSF_ERR_NONE) {
        return fail_msg("dynstack sufficient pop_ext failed");
    }
    if (stack.sp != 0) {
        return fail_msg("dynstack sufficient pop_ext sp != 0");
    }
    if (out[0] != rec1[0] || out[1] != rec1[1] || out[2] != rec2[0] || out[3] != rec2[1]) {
        return fail_msg("dynstack sufficient pop_ext output mismatch");
    }

    if (vsf_dynstack_pop_ext(&stack, out, 0) != VSF_ERR_NONE) {
        return fail_msg("dynstack pop_ext len=0 failed");
    }

    vsf_dynstack_fini(&stack);
    if (g_live_allocs != 0) {
        return fail_msg("dynstack fini leak");
    }
    return 0;
}

static int test_dynstack_diff_random(void)
{
    vsf_dynstack_t stack;
    const uint32_t max_depth = 32;
    uint32_t ref[32][2];
    uint32_t ref_sp = 0;

    mock_heap_reset();
    memset(&stack, 0, sizeof(stack));
    stack.item_size = 8;
    stack.item_num_per_buf_bitlen = 2;
    stack.buf_num_per_table_bitlen = 2;
    vsf_dynstack_init(&stack);

    for (int step = 0; step < 3000; step++) {
        uint32_t op = rng_next() % 10;
        if (op < 4 && ref_sp < max_depth) {
            uint32_t item[2] = { rng_next(), rng_next() };
            if (vsf_dynstack_push(&stack, item, 1) != VSF_ERR_NONE) {
                return fail_msg("dynstack random push failed");
            }
            ref[ref_sp][0] = item[0];
            ref[ref_sp][1] = item[1];
            ref_sp++;
        } else if (op < 8) {
            uint32_t req_words = rng_next() % 11;
            uint32_t req_bytes = req_words * 4u;
            uint32_t req_items = req_words ? ((req_words - 1u) / 2u + 1u) : 0u;
            uint32_t out[12];
            uint32_t sentinel[12];
            for (int i = 0; i < 12; i++) {
                sentinel[i] = 0xA5000000u ^ (uint32_t)i ^ (uint32_t)step;
                out[i] = sentinel[i];
            }

            vsf_err_t err = vsf_dynstack_pop_ext(&stack, out, req_bytes);
            if (req_items <= ref_sp) {
                if (err != VSF_ERR_NONE) {
                    return fail_msg("dynstack random sufficient pop_ext failed");
                }
                uint32_t expected[12];
                memcpy(expected, sentinel, sizeof(expected));
                uint32_t rem = req_words;
                uint32_t pos = req_words;
                uint32_t sim_sp = ref_sp;
                while (rem > 0) {
                    sim_sp--;
                    uint32_t take = (rem % 2u) ? (rem % 2u) : 2u;
                    for (int i = (int)take - 1; i >= 0; i--) {
                        expected[--pos] = ref[sim_sp][i];
                        rem--;
                    }
                }
                ref_sp = sim_sp;
                if (memcmp(out, expected, sizeof(expected)) != 0) {
                    return fail_msg("dynstack random sufficient pop_ext data mismatch");
                }
            } else {
                if (err != VSF_ERR_FAIL) {
                    return fail_msg("dynstack random short pop_ext did not fail");
                }
                if (memcmp(out, sentinel, sizeof(sentinel)) != 0) {
                    return fail_msg("dynstack random short pop_ext clobbered out");
                }
            }
        } else if (op == 8 && ref_sp > 0) {
            uint32_t *p = (uint32_t *)vsf_dynstack_pop(&stack, 1);
            ref_sp--;
            if (!p || p[0] != ref[ref_sp][0] || p[1] != ref[ref_sp][1]) {
                return fail_msg("dynstack random pop mismatch");
            }
        } else {
            vsf_dynstack_reset(&stack);
            ref_sp = 0;
        }

        if (stack.sp != ref_sp) {
            fprintf(stderr, "FAIL: dynstack random step=%d sp=%u ref=%u\n",
                    step, (unsigned)stack.sp, (unsigned)ref_sp);
            return 1;
        }
        for (uint32_t off = 0; off < ref_sp; off++) {
            uint32_t *p = (uint32_t *)vsf_dynstack_get(&stack, off);
            uint32_t idx = ref_sp - 1u - off;
            if (!p || p[0] != ref[idx][0] || p[1] != ref[idx][1]) {
                return fail_msg("dynstack random elem mismatch");
            }
        }
    }

    vsf_dynstack_fini(&stack);
    if (g_live_allocs != 0) {
        return fail_msg("dynstack random end leak");
    }
    return 0;
}

int main(void)
{
    if (test_dynarr_witnesses() != 0) {
        return 1;
    }
    if (test_dynarr_diff_random() != 0) {
        return 1;
    }
    if (test_dynstack_witnesses() != 0) {
        return 1;
    }
    if (test_dynstack_diff_random() != 0) {
        return 1;
    }
    printf("PASS: vsf_dynarr_dynstack_diff\n");
    return 0;
}
