/*****************************************************************************
 *   Copyright(C)2009-2026 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
 *  You may obtain a copy of the License at                                  *
 *                                                                           *
 *     http://www.apache.org/licenses/LICENSE-2.0                            *
 *                                                                           *
 *  Unless required by applicable law or agreed to in writing, software      *
 *  distributed under the License is distributed on an "AS IS" BASIS,        *
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. *
 *  See the License for the specific language governing permissions and      *
 *  limitations under the License.                                           *
 *                                                                           *
 ****************************************************************************/

/*============================ INCLUDES ======================================*/

#include "vsf.h"
#include "component/test/vsf_test/vsf_test.h"

#if VSF_USE_TEST == ENABLED

#include <stdlib.h>
#include <string.h>

/*============================ MACROS ========================================*/

#define __VSF_TEST_STARTUP_BSS_LARGE_BYTES 8192u
#define __VSF_TEST_STARTUP_BSS_WORDS       64u
#define __VSF_TEST_STARTUP_STACK_DEPTH     4u
#define __VSF_TEST_STARTUP_FRAME_BUF_BYTES 32u
#define __VSF_TEST_STARTUP_RODATA_LUT_LEN  64u
#define __VSF_TEST_STARTUP_RODATA_FNV32    0xD5181F87ul
#define __VSF_TEST_STARTUP_RODATA_STR      "VSF_ARCH_STARTUP_LAYOUT_RODATA_V1"

#define __VSF_TEST_STARTUP_DATA_U8_INIT    0xA5u
#define __VSF_TEST_STARTUP_DATA_U16_INIT   0x5AA5u
#define __VSF_TEST_STARTUP_DATA_U32_INIT   0xDEADBEEFul
#define __VSF_TEST_STARTUP_DATA_U64_INIT   0x0123456789ABCDEFull

#if defined(VSF_USE_HEAP) && (VSF_USE_HEAP == ENABLED)
#define __VSF_TEST_STARTUP_USE_VSF_HEAP 1
#if defined(VSF_HEAP_CFG_STATISTICS) && (VSF_HEAP_CFG_STATISTICS == ENABLED) && \
    (!defined(VSF_USE_ARCH_HEAP) || (VSF_USE_ARCH_HEAP != ENABLED) ||           \
     (defined(VSF_ARCH_HEAP_HAS_STATISTICS) && (VSF_ARCH_HEAP_HAS_STATISTICS == ENABLED)))
#define __VSF_TEST_STARTUP_HAS_HEAP_STATS 1
#else
#define __VSF_TEST_STARTUP_HAS_HEAP_STATS 0
#endif
#else
#define __VSF_TEST_STARTUP_USE_VSF_HEAP   0
#define __VSF_TEST_STARTUP_HAS_HEAP_STATS 0
#endif

/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/

typedef struct vsf_test_startup_data_rec_t {
    uint32_t magic;
    uint16_t seq;
    uint8_t flags;
    uint8_t tag[5];
    uint64_t cookie;
} vsf_test_startup_data_rec_t;

typedef struct vsf_test_startup_stack_trace_t {
    uintptr_t frame_addrs[__VSF_TEST_STARTUP_STACK_DEPTH];
    uintptr_t top_addrs[__VSF_TEST_STARTUP_STACK_DEPTH];
    uintptr_t bot_addrs[__VSF_TEST_STARTUP_STACK_DEPTH];
    bool canary_ok[__VSF_TEST_STARTUP_STACK_DEPTH];
} vsf_test_startup_stack_trace_t;

/*============================ PROTOTYPES ====================================*/

static bool __vsf_test_startup_ranges_disjoint(uintptr_t a_start, size_t a_len, uintptr_t b_start, size_t b_len);
static bool __vsf_test_startup_addr_outside_static(uintptr_t start, size_t len);
static void *__vsf_test_startup_heap_alloc(size_t size);
static void __vsf_test_startup_heap_free(void *ptr);
static void __vsf_test_startup_fill_pattern(uint8_t *buf, size_t len, uint8_t seed);
static bool __vsf_test_startup_verify_pattern(const uint8_t *buf, size_t len, uint8_t seed);
static VSF_CAL_NO_INLINE void __vsf_test_startup_stack_probe_frame(uint8_t depth,
                                                                   vsf_test_startup_stack_trace_t *trace);
static VSF_CAL_NO_INLINE uintptr_t __vsf_test_startup_read_align_probe(uint32_t *align_bytes_out);
static void __vsf_test_startup_case_data_init(void);
static void __vsf_test_startup_case_bss_zero(void);
static void __vsf_test_startup_case_stack_sanity(void);
static void __vsf_test_startup_case_heap_sanity(void);
static void __vsf_test_startup_case_rodata_const(void);
static void __vsf_test_startup_layout_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv);

/*============================ LOCAL VARIABLES ===============================*/

static uint8_t __vsf_startup_data_u8 = __VSF_TEST_STARTUP_DATA_U8_INIT;
static uint16_t __vsf_startup_data_u16 = __VSF_TEST_STARTUP_DATA_U16_INIT;
static uint32_t __vsf_startup_data_u32 = __VSF_TEST_STARTUP_DATA_U32_INIT;
static uint64_t __vsf_startup_data_u64 = __VSF_TEST_STARTUP_DATA_U64_INIT;

static uint32_t __vsf_startup_data_arr[8] = {
    0x11223344ul, 0x55667788ul, 0x99AABBCCul, 0xDDEEFF00ul, 0xCAFEBABEul, 0x8BADF00Dul, 0xFEEDFACEul, 0x13579BDFul,
};

static vsf_test_startup_data_rec_t __vsf_startup_data_struct = {
    .magic = 0x56534631ul,
    .seq = 0x4242u,
    .flags = 0x5Au,
    .tag = { 'V', 'S', 'F', '0', '2' },
    .cookie = 0xFEDCBA9876543210ull,
};

static uint8_t __vsf_startup_bss_large[__VSF_TEST_STARTUP_BSS_LARGE_BYTES];
static uint32_t __vsf_startup_bss_words[__VSF_TEST_STARTUP_BSS_WORDS];
static vsf_test_startup_data_rec_t __vsf_startup_bss_struct;

static const uint32_t __vsf_startup_data_arr_expect[8] = {
    0x11223344ul, 0x55667788ul, 0x99AABBCCul, 0xDDEEFF00ul, 0xCAFEBABEul, 0x8BADF00Dul, 0xFEEDFACEul, 0x13579BDFul,
};

static const uint32_t __vsf_startup_rodata_lut[__VSF_TEST_STARTUP_RODATA_LUT_LEN] = {
    0x58C3B7B2ul, 0xA9F23369ul, 0x637865B4ul, 0x30A5D583ul, 0xA1B7FD06ul, 0x772D30ADul, 0x0C045A28ul, 0x627B7767ul,
    0x17560D9Aul, 0x09430031ul, 0x6BB27BDCul, 0xEA54E58Bul, 0x60C6FD6Eul, 0x2F41A5F5ul, 0xFFD0FED0ul, 0x61E2C3EFul,
    0xB15B2082ul, 0xB9B565F9ul, 0xE6975704ul, 0xBE2DF693ul, 0x495E0AD6ul, 0x7D6CC43Dul, 0x1B1A3878ul, 0x92FBA177ul,
    0xBA2A906Aul, 0xC07C84C1ul, 0x967F972Cul, 0x7A71289Bul, 0x817EC53Eul, 0x9583AB85ul, 0x0A72A720ul, 0xC4F82FFFul,
    0xD00FFD52ul, 0xE92F7C89ul, 0x28D7DC54ul, 0xD5629BA3ul, 0x8F5ECCA6ul, 0x45FF7BCDul, 0xACC0EAC8ul, 0xCD4E8F87ul,
    0xFACB073Aul, 0x92496D51ul, 0x98A0C67Cul, 0x6DCA6FABul, 0x5FE7C10Eul, 0x4C7D5515ul, 0x5DBFA370ul, 0x5038E00Ful,
    0xDA0F4E22ul, 0x09A97719ul, 0xE0EEF5A4ul, 0xDB74C4B3ul, 0x1D374276ul, 0x3A3E575Dul, 0x907D7118ul, 0x99354197ul,
    0xA404720Aul, 0x7912B9E1ul, 0xFF6B09CCul, 0xCFB1BABBul, 0xD51EF0DEul, 0xE8A7A2A5ul, 0xB9DCF3C0ul, 0x8385D41Ful,
};

static const char __vsf_startup_rodata_str[] = __VSF_TEST_STARTUP_RODATA_STR;

static const size_t __vsf_startup_bss_probes[] = {
    0u, 1u, 4095u, 4096u, 4097u, __VSF_TEST_STARTUP_BSS_LARGE_BYTES - 1u,
};

/*============================ GLOBAL VARIABLES ==============================*/

const vsf_test_suite_t vsf_test_arch_startup_layout_suite = {
    .name = "arch_startup_layout",
    .tags = "module,hal,arch,startup,layout",
    .cap_req = NULL,
    .exec_mode = VSF_TEST_EXEC_SYNC,
    .case_count = 5u,
    .params_stride = 0u,
    .timeout_ms = 5000u,
    .params_table = NULL,
    .setup = NULL,
    .run_fn = __vsf_test_startup_layout_run,
    .teardown = NULL,
    .needs_ready = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_arch_startup_layout_suite);

/*============================ IMPLEMENTATION ================================*/

static bool __vsf_test_startup_ranges_disjoint(uintptr_t a_start, size_t a_len, uintptr_t b_start, size_t b_len)
{
    uintptr_t a_end = a_start + (uintptr_t)a_len;
    uintptr_t b_end = b_start + (uintptr_t)b_len;
    if ((a_end < a_start) || (b_end < b_start)) {
        return false;
    }
    return (a_end <= b_start) || (b_end <= a_start);
}

static bool __vsf_test_startup_addr_outside_static(uintptr_t start, size_t len)
{
    if (!__vsf_test_startup_ranges_disjoint(start, len, (uintptr_t)&__vsf_startup_data_u8,
                                            sizeof(__vsf_startup_data_u8)) ||
        !__vsf_test_startup_ranges_disjoint(start, len, (uintptr_t)&__vsf_startup_data_u16,
                                            sizeof(__vsf_startup_data_u16)) ||
        !__vsf_test_startup_ranges_disjoint(start, len, (uintptr_t)&__vsf_startup_data_u32,
                                            sizeof(__vsf_startup_data_u32)) ||
        !__vsf_test_startup_ranges_disjoint(start, len, (uintptr_t)&__vsf_startup_data_u64,
                                            sizeof(__vsf_startup_data_u64)) ||
        !__vsf_test_startup_ranges_disjoint(start, len, (uintptr_t)__vsf_startup_data_arr,
                                            sizeof(__vsf_startup_data_arr)) ||
        !__vsf_test_startup_ranges_disjoint(start, len, (uintptr_t)&__vsf_startup_data_struct,
                                            sizeof(__vsf_startup_data_struct))) {
        return false;
    }

    if (!__vsf_test_startup_ranges_disjoint(start, len, (uintptr_t)__vsf_startup_bss_large,
                                            sizeof(__vsf_startup_bss_large)) ||
        !__vsf_test_startup_ranges_disjoint(start, len, (uintptr_t)__vsf_startup_bss_words,
                                            sizeof(__vsf_startup_bss_words)) ||
        !__vsf_test_startup_ranges_disjoint(start, len, (uintptr_t)&__vsf_startup_bss_struct,
                                            sizeof(__vsf_startup_bss_struct))) {
        return false;
    }

    if (!__vsf_test_startup_ranges_disjoint(start, len, (uintptr_t)__vsf_startup_rodata_lut,
                                            sizeof(__vsf_startup_rodata_lut)) ||
        !__vsf_test_startup_ranges_disjoint(start, len, (uintptr_t)__vsf_startup_rodata_str,
                                            sizeof(__vsf_startup_rodata_str))) {
        return false;
    }

    return true;
}

static void *__vsf_test_startup_heap_alloc(size_t size)
{
#if __VSF_TEST_STARTUP_USE_VSF_HEAP
    return vsf_heap_malloc((uint_fast32_t)size);
#else
    return malloc(size);
#endif
}

static void __vsf_test_startup_heap_free(void *ptr)
{
#if __VSF_TEST_STARTUP_USE_VSF_HEAP
    vsf_heap_free(ptr);
#else
    free(ptr);
#endif
}

static void __vsf_test_startup_fill_pattern(uint8_t *buf, size_t len, uint8_t seed)
{
    volatile uint8_t *vp = (volatile uint8_t *)buf;
    for (size_t i = 0u; i < len; i++) {
        vp[i] = (uint8_t)(seed ^ (uint8_t)(i * 13u) ^ (uint8_t)(i >> 8));
    }
}

static bool __vsf_test_startup_verify_pattern(const uint8_t *buf, size_t len, uint8_t seed)
{
    volatile const uint8_t *vp = (volatile const uint8_t *)buf;
    for (size_t i = 0u; i < len; i++) {
        uint8_t expect = (uint8_t)(seed ^ (uint8_t)(i * 13u) ^ (uint8_t)(i >> 8));
        if (vp[i] != expect) {
            return false;
        }
    }
    return true;
}

static VSF_CAL_NO_INLINE void __vsf_test_startup_stack_probe_frame(uint8_t depth, vsf_test_startup_stack_trace_t *trace)
{
    volatile uint32_t canary_top = 0xA5A50000ul ^ ((uint32_t)depth * 0x1111ul);
    volatile uint8_t frame_buf[__VSF_TEST_STARTUP_FRAME_BUF_BYTES];
    volatile uint32_t canary_bot = 0x5A5A0000ul ^ ((uint32_t)depth * 0x2222ul);
    uint8_t fill = (uint8_t)(0x40u + depth);

    for (size_t i = 0u; i < __VSF_TEST_STARTUP_FRAME_BUF_BYTES; i++) {
        frame_buf[i] = (uint8_t)(fill ^ (uint8_t)i);
    }

    trace->top_addrs[depth] = (uintptr_t)&canary_top;
    trace->frame_addrs[depth] = (uintptr_t)&frame_buf[0];
    trace->bot_addrs[depth] = (uintptr_t)&canary_bot;

    if ((depth + 1u) < __VSF_TEST_STARTUP_STACK_DEPTH) {
        __vsf_test_startup_stack_probe_frame((uint8_t)(depth + 1u), trace);
    }

    bool ok = (canary_top == (0xA5A50000ul ^ ((uint32_t)depth * 0x1111ul))) &&
              (canary_bot == (0x5A5A0000ul ^ ((uint32_t)depth * 0x2222ul)));
    for (size_t i = 0u; i < __VSF_TEST_STARTUP_FRAME_BUF_BYTES; i++) {
        if (frame_buf[i] != (uint8_t)(fill ^ (uint8_t)i)) {
            ok = false;
            break;
        }
    }
    trace->canary_ok[depth] = ok;
}

static VSF_CAL_NO_INLINE uintptr_t __vsf_test_startup_read_align_probe(uint32_t *align_bytes_out)
{
    volatile uint64_t align_probe = 0x1122334455667788ull;
    uintptr_t addr = (uintptr_t)&align_probe;
    if ((addr & 15u) == 0u) {
        *align_bytes_out = 16u;
    } else if ((addr & 7u) == 0u) {
        *align_bytes_out = 8u;
    } else if ((addr & 3u) == 0u) {
        *align_bytes_out = 4u;
    } else {
        *align_bytes_out = 1u;
    }
    return addr;
}

static void __vsf_test_startup_case_data_init(void)
{
    volatile uint8_t *p_u8 = &__vsf_startup_data_u8;
    volatile uint16_t *p_u16 = &__vsf_startup_data_u16;
    volatile uint32_t *p_u32 = &__vsf_startup_data_u32;
    volatile uint64_t *p_u64 = &__vsf_startup_data_u64;
    volatile uint32_t *p_arr = __vsf_startup_data_arr;
    volatile vsf_test_startup_data_rec_t *p_rec = &__vsf_startup_data_struct;

    VSF_TEST_ASSERT_HEX_EQ(*p_u8, __VSF_TEST_STARTUP_DATA_U8_INIT);
    VSF_TEST_ASSERT_HEX_EQ(*p_u16, __VSF_TEST_STARTUP_DATA_U16_INIT);
    VSF_TEST_ASSERT_HEX_EQ(*p_u32, __VSF_TEST_STARTUP_DATA_U32_INIT);
    VSF_TEST_ASSERT_HEX_EQ(*p_u64, __VSF_TEST_STARTUP_DATA_U64_INIT);

    for (size_t i = 0u; i < dimof(__vsf_startup_data_arr); i++) {
        VSF_TEST_ASSERT_HEX_EQ(p_arr[i], __vsf_startup_data_arr_expect[i]);
    }

    VSF_TEST_ASSERT_HEX_EQ(p_rec->magic, 0x56534631ul);
    VSF_TEST_ASSERT_HEX_EQ(p_rec->seq, 0x4242u);
    VSF_TEST_ASSERT_HEX_EQ(p_rec->flags, 0x5Au);
    VSF_TEST_ASSERT_EQ(p_rec->tag[0], 'V');
    VSF_TEST_ASSERT_EQ(p_rec->tag[1], 'S');
    VSF_TEST_ASSERT_EQ(p_rec->tag[2], 'F');
    VSF_TEST_ASSERT_EQ(p_rec->tag[3], '0');
    VSF_TEST_ASSERT_EQ(p_rec->tag[4], '2');
    VSF_TEST_ASSERT_HEX_EQ(p_rec->cookie, 0xFEDCBA9876543210ull);

    *p_u8 = (uint8_t)(*p_u8 ^ 0xFFu);
    *p_u16 = (uint16_t)(*p_u16 ^ 0xFFFFu);
    *p_u32 = *p_u32 ^ 0xFFFFFFFFul;
    *p_u64 = *p_u64 ^ 0xFFFFFFFFFFFFFFFFull;
    for (size_t i = 0u; i < dimof(__vsf_startup_data_arr); i++) {
        p_arr[i] ^= 0xA5A55A5Aul;
    }
    p_rec->magic ^= 0x11111111ul;
    p_rec->seq ^= 0x0F0Fu;
    p_rec->flags ^= 0x3Cu;
    p_rec->cookie ^= 0x00FF00FF00FF00FFull;

    VSF_TEST_ASSERT_HEX_EQ(*p_u8, (uint8_t)(__VSF_TEST_STARTUP_DATA_U8_INIT ^ 0xFFu));
    VSF_TEST_ASSERT_HEX_EQ(*p_u16, (uint16_t)(__VSF_TEST_STARTUP_DATA_U16_INIT ^ 0xFFFFu));
    VSF_TEST_ASSERT_HEX_EQ(*p_u32, __VSF_TEST_STARTUP_DATA_U32_INIT ^ 0xFFFFFFFFul);
    VSF_TEST_ASSERT_HEX_EQ(*p_u64, __VSF_TEST_STARTUP_DATA_U64_INIT ^ 0xFFFFFFFFFFFFFFFFull);
    for (size_t i = 0u; i < dimof(__vsf_startup_data_arr); i++) {
        VSF_TEST_ASSERT_HEX_EQ(p_arr[i], __vsf_startup_data_arr_expect[i] ^ 0xA5A55A5Aul);
    }
    VSF_TEST_ASSERT_HEX_EQ(p_rec->magic, 0x56534631ul ^ 0x11111111ul);
    VSF_TEST_ASSERT_HEX_EQ(p_rec->seq, 0x4242u ^ 0x0F0Fu);
    VSF_TEST_ASSERT_HEX_EQ(p_rec->flags, 0x5Au ^ 0x3Cu);
    VSF_TEST_ASSERT_HEX_EQ(p_rec->cookie, 0xFEDCBA9876543210ull ^ 0x00FF00FF00FF00FFull);

    *p_u8 = __VSF_TEST_STARTUP_DATA_U8_INIT;
    *p_u16 = __VSF_TEST_STARTUP_DATA_U16_INIT;
    *p_u32 = __VSF_TEST_STARTUP_DATA_U32_INIT;
    *p_u64 = __VSF_TEST_STARTUP_DATA_U64_INIT;
    for (size_t i = 0u; i < dimof(__vsf_startup_data_arr); i++) {
        p_arr[i] = __vsf_startup_data_arr_expect[i];
    }
    p_rec->magic = 0x56534631ul;
    p_rec->seq = 0x4242u;
    p_rec->flags = 0x5Au;
    p_rec->cookie = 0xFEDCBA9876543210ull;

    VSF_TEST_STEP("data_init", "u32=0x%08lx arr=%u", (unsigned long)*p_u32, (unsigned)dimof(__vsf_startup_data_arr));
}

static void __vsf_test_startup_case_bss_zero(void)
{
    volatile uint8_t *p_large = __vsf_startup_bss_large;
    volatile uint32_t *p_words = __vsf_startup_bss_words;
    volatile const uint8_t *p_struct_bytes = (volatile const uint8_t *)&__vsf_startup_bss_struct;

    for (size_t i = 0u; i < __VSF_TEST_STARTUP_BSS_LARGE_BYTES; i++) {
        VSF_TEST_ASSERT_EQ(p_large[i], 0u);
    }
    for (size_t i = 0u; i < __VSF_TEST_STARTUP_BSS_WORDS; i++) {
        VSF_TEST_ASSERT_EQ(p_words[i], 0ul);
    }
    for (size_t i = 0u; i < sizeof(__vsf_startup_bss_struct); i++) {
        VSF_TEST_ASSERT_EQ(p_struct_bytes[i], 0u);
    }

    for (size_t i = 0u; i < dimof(__vsf_startup_bss_probes); i++) {
        size_t off = __vsf_startup_bss_probes[i];
        uint8_t val = (uint8_t)(0x31u + (uint8_t)(i * 19u));
        p_large[off] = val;
    }
    for (size_t i = 0u; i < dimof(__vsf_startup_bss_probes); i++) {
        size_t off = __vsf_startup_bss_probes[i];
        uint8_t expect = (uint8_t)(0x31u + (uint8_t)(i * 19u));
        VSF_TEST_ASSERT_HEX_EQ(p_large[off], expect);
        p_large[off] = 0u;
    }

    for (size_t i = 0u; i < __VSF_TEST_STARTUP_BSS_WORDS; i++) {
        p_words[i] = 0xA5000000ul | (uint32_t)i;
    }
    for (size_t i = 0u; i < __VSF_TEST_STARTUP_BSS_WORDS; i++) {
        VSF_TEST_ASSERT_HEX_EQ(p_words[i], 0xA5000000ul | (uint32_t)i);
        p_words[i] = 0ul;
    }

    __vsf_startup_bss_struct.magic = 0x12345678ul;
    __vsf_startup_bss_struct.cookie = 0x0F1E2D3C4B5A6978ull;
    VSF_TEST_ASSERT_HEX_EQ(__vsf_startup_bss_struct.magic, 0x12345678ul);
    VSF_TEST_ASSERT_HEX_EQ(__vsf_startup_bss_struct.cookie, 0x0F1E2D3C4B5A6978ull);
    memset(&__vsf_startup_bss_struct, 0, sizeof(__vsf_startup_bss_struct));

    VSF_TEST_METRIC("bss_large_bytes", "%u", (unsigned)__VSF_TEST_STARTUP_BSS_LARGE_BYTES);
    VSF_TEST_STEP("bss_zero", "large=%u words=%u", (unsigned)__VSF_TEST_STARTUP_BSS_LARGE_BYTES,
                  (unsigned)__VSF_TEST_STARTUP_BSS_WORDS);
}

static void __vsf_test_startup_case_stack_sanity(void)
{
    uint32_t align_bytes = 0u;
    uintptr_t probe_addr = __vsf_test_startup_read_align_probe(&align_bytes);
    VSF_TEST_ASSERT(align_bytes >= (uint32_t)sizeof(void *));
#if defined(__ARM_ARCH) || defined(__riscv) || defined(__xtensa__) || defined(__aarch64__) || defined(__x86_64__)
    VSF_TEST_ASSERT(align_bytes >= 8u);
#endif
    VSF_TEST_ASSERT(__vsf_test_startup_addr_outside_static(probe_addr, sizeof(uint64_t)));

    vsf_test_startup_stack_trace_t trace;
    memset(&trace, 0, sizeof(trace));
    __vsf_test_startup_stack_probe_frame(0u, &trace);

    for (uint8_t d = 0u; d < __VSF_TEST_STARTUP_STACK_DEPTH; d++) {
        VSF_TEST_ASSERT(trace.canary_ok[d]);
        VSF_TEST_ASSERT(
            __vsf_test_startup_addr_outside_static(trace.frame_addrs[d], __VSF_TEST_STARTUP_FRAME_BUF_BYTES));
        VSF_TEST_ASSERT(__vsf_test_startup_addr_outside_static(trace.top_addrs[d], sizeof(uint32_t)));
        VSF_TEST_ASSERT(__vsf_test_startup_addr_outside_static(trace.bot_addrs[d], sizeof(uint32_t)));
    }

    bool grows_down = (trace.frame_addrs[0] > trace.frame_addrs[1]);
    VSF_TEST_ASSERT(trace.frame_addrs[0] != trace.frame_addrs[1]);
    for (uint8_t d = 1u; d < __VSF_TEST_STARTUP_STACK_DEPTH; d++) {
        uintptr_t prev = trace.frame_addrs[d - 1u];
        uintptr_t cur = trace.frame_addrs[d];
        if (grows_down) {
            VSF_TEST_ASSERT(prev > cur);
            VSF_TEST_ASSERT((prev - cur) >= __VSF_TEST_STARTUP_FRAME_BUF_BYTES);
        } else {
            VSF_TEST_ASSERT(cur > prev);
            VSF_TEST_ASSERT((cur - prev) >= __VSF_TEST_STARTUP_FRAME_BUF_BYTES);
        }
    }

    uintptr_t span = grows_down ? (trace.frame_addrs[0] - trace.frame_addrs[__VSF_TEST_STARTUP_STACK_DEPTH - 1u])
                                : (trace.frame_addrs[__VSF_TEST_STARTUP_STACK_DEPTH - 1u] - trace.frame_addrs[0]);

    VSF_TEST_METRIC("stack_align", "%u", (unsigned)align_bytes);
    VSF_TEST_METRIC("stack_span_bytes", "%lu", (unsigned long)span);
    VSF_TEST_STEP("stack_sanity", "dir=%s align=%u span=%lu", grows_down ? "down" : "up", (unsigned)align_bytes,
                  (unsigned long)span);
}

static void __vsf_test_startup_case_heap_sanity(void)
{
    volatile uint32_t stack_anchor = 0x2468ACE0ul;
    uintptr_t stack_addr = (uintptr_t)&stack_anchor;

#if __VSF_TEST_STARTUP_HAS_HEAP_STATS
    vsf_heap_statistics_t st_before = { 0 };
    vsf_heap_statistics(&st_before);
    VSF_TEST_ASSERT(st_before.all_size > 0u);
#endif

    void *p16 = __vsf_test_startup_heap_alloc(16u);
    void *p256 = __vsf_test_startup_heap_alloc(256u);
    VSF_TEST_ASSERT(p16 != NULL);
    VSF_TEST_ASSERT(p256 != NULL);

    size_t large_size = 4096u;
#if __VSF_TEST_STARTUP_HAS_HEAP_STATS
    vsf_heap_statistics_t st_mid = { 0 };
    vsf_heap_statistics(&st_mid);
    if (st_mid.largest_free_block < (4096u + 64u)) {
        if (st_mid.largest_free_block >= (2048u + 64u)) {
            large_size = 2048u;
        } else if (st_mid.largest_free_block >= (1024u + 64u)) {
            large_size = 1024u;
        } else {
            large_size = 512u;
        }
    }
#endif

    void *p_large = __vsf_test_startup_heap_alloc(large_size);
    VSF_TEST_ASSERT(p_large != NULL);

    size_t req_align = sizeof(void *);
#if __VSF_TEST_STARTUP_USE_VSF_HEAP && (!defined(VSF_USE_ARCH_HEAP) || (VSF_USE_ARCH_HEAP != ENABLED))
    if (VSF_HEAP_ALIGN > req_align) {
        req_align = VSF_HEAP_ALIGN;
    }
#endif

    uintptr_t a16 = (uintptr_t)p16;
    uintptr_t a256 = (uintptr_t)p256;
    uintptr_t a_large = (uintptr_t)p_large;

    VSF_TEST_ASSERT_EQ(a16 & (req_align - 1u), 0u);
    VSF_TEST_ASSERT_EQ(a256 & (req_align - 1u), 0u);
    VSF_TEST_ASSERT_EQ(a_large & (req_align - 1u), 0u);

    VSF_TEST_ASSERT(__vsf_test_startup_ranges_disjoint(a16, 16u, a256, 256u));
    VSF_TEST_ASSERT(__vsf_test_startup_ranges_disjoint(a16, 16u, a_large, large_size));
    VSF_TEST_ASSERT(__vsf_test_startup_ranges_disjoint(a256, 256u, a_large, large_size));

    VSF_TEST_ASSERT(__vsf_test_startup_addr_outside_static(a16, 16u));
    VSF_TEST_ASSERT(__vsf_test_startup_addr_outside_static(a256, 256u));
    VSF_TEST_ASSERT(__vsf_test_startup_addr_outside_static(a_large, large_size));
    VSF_TEST_ASSERT(__vsf_test_startup_ranges_disjoint(a16, 16u, stack_addr, sizeof(stack_anchor)));
    VSF_TEST_ASSERT(__vsf_test_startup_ranges_disjoint(a256, 256u, stack_addr, sizeof(stack_anchor)));
    VSF_TEST_ASSERT(__vsf_test_startup_ranges_disjoint(a_large, large_size, stack_addr, sizeof(stack_anchor)));

    __vsf_test_startup_fill_pattern((uint8_t *)p16, 16u, 0x11u);
    __vsf_test_startup_fill_pattern((uint8_t *)p256, 256u, 0x55u);
    __vsf_test_startup_fill_pattern((uint8_t *)p_large, large_size, 0x99u);

    VSF_TEST_ASSERT(__vsf_test_startup_verify_pattern((const uint8_t *)p16, 16u, 0x11u));
    VSF_TEST_ASSERT(__vsf_test_startup_verify_pattern((const uint8_t *)p256, 256u, 0x55u));
    VSF_TEST_ASSERT(__vsf_test_startup_verify_pattern((const uint8_t *)p_large, large_size, 0x99u));

    __vsf_test_startup_heap_free(p256);
    VSF_TEST_ASSERT(__vsf_test_startup_verify_pattern((const uint8_t *)p16, 16u, 0x11u));
    VSF_TEST_ASSERT(__vsf_test_startup_verify_pattern((const uint8_t *)p_large, large_size, 0x99u));

    void *p256_re = __vsf_test_startup_heap_alloc(256u);
    VSF_TEST_ASSERT(p256_re != NULL);
    __vsf_test_startup_fill_pattern((uint8_t *)p256_re, 256u, 0xCCu);
    VSF_TEST_ASSERT(__vsf_test_startup_verify_pattern((const uint8_t *)p16, 16u, 0x11u));
    VSF_TEST_ASSERT(__vsf_test_startup_verify_pattern((const uint8_t *)p256_re, 256u, 0xCCu));
    VSF_TEST_ASSERT(__vsf_test_startup_verify_pattern((const uint8_t *)p_large, large_size, 0x99u));

    __vsf_test_startup_heap_free(p16);
    __vsf_test_startup_heap_free(p256_re);
    __vsf_test_startup_heap_free(p_large);

    void *p16_cyc2 = __vsf_test_startup_heap_alloc(16u);
    void *p256_cyc2 = __vsf_test_startup_heap_alloc(256u);
    void *p_large_cyc2 = __vsf_test_startup_heap_alloc(large_size);
    VSF_TEST_ASSERT(p16_cyc2 != NULL);
    VSF_TEST_ASSERT(p256_cyc2 != NULL);
    VSF_TEST_ASSERT(p_large_cyc2 != NULL);
    __vsf_test_startup_fill_pattern((uint8_t *)p16_cyc2, 16u, 0x22u);
    __vsf_test_startup_fill_pattern((uint8_t *)p256_cyc2, 256u, 0x66u);
    __vsf_test_startup_fill_pattern((uint8_t *)p_large_cyc2, large_size, 0xAAu);
    VSF_TEST_ASSERT(__vsf_test_startup_verify_pattern((const uint8_t *)p16_cyc2, 16u, 0x22u));
    VSF_TEST_ASSERT(__vsf_test_startup_verify_pattern((const uint8_t *)p256_cyc2, 256u, 0x66u));
    VSF_TEST_ASSERT(__vsf_test_startup_verify_pattern((const uint8_t *)p_large_cyc2, large_size, 0xAAu));
    __vsf_test_startup_heap_free(p16_cyc2);
    __vsf_test_startup_heap_free(p256_cyc2);
    __vsf_test_startup_heap_free(p_large_cyc2);

#if __VSF_TEST_STARTUP_HAS_HEAP_STATS
    vsf_heap_statistics_t st_after = { 0 };
    vsf_heap_statistics(&st_after);
    VSF_TEST_ASSERT_EQ(st_after.used_size, st_before.used_size);
    VSF_TEST_METRIC("heap_used_before", "%lu", (unsigned long)st_before.used_size);
    VSF_TEST_METRIC("heap_used_after", "%lu", (unsigned long)st_after.used_size);
#endif

    VSF_TEST_METRIC("heap_large_bytes", "%u", (unsigned)large_size);
    VSF_TEST_STEP("heap_sanity", "align=%u large=%u", (unsigned)req_align, (unsigned)large_size);
}

static void __vsf_test_startup_case_rodata_const(void)
{
    volatile const uint32_t *lut = __vsf_startup_rodata_lut;
    uint32_t lcg = 0x13579BDFul;
    uint32_t fnv = 0x811C9DC5ul;

    for (size_t i = 0u; i < __VSF_TEST_STARTUP_RODATA_LUT_LEN; i++) {
        lcg = (lcg * 1664525ul) + 1013904223ul;
        uint32_t v = lut[i];
        VSF_TEST_ASSERT_HEX_EQ(v, lcg);

        for (uint32_t shift = 0u; shift < 32u; shift += 8u) {
            fnv ^= (uint32_t)((v >> shift) & 0xFFu);
            fnv *= 0x01000193ul;
        }
    }
    VSF_TEST_ASSERT_HEX_EQ(fnv, __VSF_TEST_STARTUP_RODATA_FNV32);

    const char expect_str[] = __VSF_TEST_STARTUP_RODATA_STR;
    volatile const char *ro_str = __vsf_startup_rodata_str;
    for (size_t i = 0u; i < sizeof(expect_str); i++) {
        VSF_TEST_ASSERT_EQ(ro_str[i], expect_str[i]);
    }

    uintptr_t lut_addr = (uintptr_t)__vsf_startup_rodata_lut;
    uintptr_t str_addr = (uintptr_t)__vsf_startup_rodata_str;
    volatile uint32_t stack_probe = 0u;

    VSF_TEST_ASSERT(__vsf_test_startup_ranges_disjoint(lut_addr, sizeof(__vsf_startup_rodata_lut),
                                                       (uintptr_t)&__vsf_startup_data_u32,
                                                       sizeof(__vsf_startup_data_u32)));
    VSF_TEST_ASSERT(__vsf_test_startup_ranges_disjoint(
        lut_addr, sizeof(__vsf_startup_rodata_lut), (uintptr_t)__vsf_startup_data_arr, sizeof(__vsf_startup_data_arr)));
    VSF_TEST_ASSERT(__vsf_test_startup_ranges_disjoint(lut_addr, sizeof(__vsf_startup_rodata_lut),
                                                       (uintptr_t)&__vsf_startup_data_struct,
                                                       sizeof(__vsf_startup_data_struct)));
    VSF_TEST_ASSERT(__vsf_test_startup_ranges_disjoint(lut_addr, sizeof(__vsf_startup_rodata_lut),
                                                       (uintptr_t)__vsf_startup_bss_large,
                                                       sizeof(__vsf_startup_bss_large)));
    VSF_TEST_ASSERT(__vsf_test_startup_ranges_disjoint(lut_addr, sizeof(__vsf_startup_rodata_lut),
                                                       (uintptr_t)__vsf_startup_bss_words,
                                                       sizeof(__vsf_startup_bss_words)));
    VSF_TEST_ASSERT(__vsf_test_startup_ranges_disjoint(lut_addr, sizeof(__vsf_startup_rodata_lut),
                                                       (uintptr_t)&stack_probe, sizeof(stack_probe)));
    VSF_TEST_ASSERT(__vsf_test_startup_ranges_disjoint(str_addr, sizeof(__vsf_startup_rodata_str),
                                                       (uintptr_t)__vsf_startup_bss_large,
                                                       sizeof(__vsf_startup_bss_large)));
    VSF_TEST_ASSERT(__vsf_test_startup_ranges_disjoint(str_addr, sizeof(__vsf_startup_rodata_str),
                                                       (uintptr_t)&stack_probe, sizeof(stack_probe)));

    void *heap_probe = __vsf_test_startup_heap_alloc(32u);
    VSF_TEST_ASSERT(heap_probe != NULL);
    VSF_TEST_ASSERT(
        __vsf_test_startup_ranges_disjoint(lut_addr, sizeof(__vsf_startup_rodata_lut), (uintptr_t)heap_probe, 32u));
    VSF_TEST_ASSERT(
        __vsf_test_startup_ranges_disjoint(str_addr, sizeof(__vsf_startup_rodata_str), (uintptr_t)heap_probe, 32u));
    __vsf_test_startup_heap_free(heap_probe);

    VSF_TEST_METRIC("rodata_fnv32", "0x%08lx", (unsigned long)fnv);
    VSF_TEST_STEP("rodata_const", "fnv32=0x%08lx lut=%u", (unsigned long)fnv,
                  (unsigned)__VSF_TEST_STARTUP_RODATA_LUT_LEN);
}

static void __vsf_test_startup_layout_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(runner);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    switch (case_idx) {
    case 0u:
        __vsf_test_startup_case_data_init();
        break;
    case 1u:
        __vsf_test_startup_case_bss_zero();
        break;
    case 2u:
        __vsf_test_startup_case_stack_sanity();
        break;
    case 3u:
        __vsf_test_startup_case_heap_sanity();
        break;
    case 4u:
        __vsf_test_startup_case_rodata_const();
        break;
    default:
        VSF_TEST_ASSERT(false);
        break;
    }
}

#endif /* VSF_USE_TEST == ENABLED */

/* EOF */
