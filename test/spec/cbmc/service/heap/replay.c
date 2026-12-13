#include "service/heap/vsf_heap.c"

enum { unit = 16, block = 112 };
_Static_assert(sizeof(vsf_heap_mcb_t) == unit && VSF_HEAP_CFG_MCB_ALIGN == unit, "VSF ARM heap layout");

static void semihost(unsigned operation, const void *argument)
{
    register unsigned op __asm("r0") = operation;
    register const void *arg __asm("r1") = argument;
    __asm volatile("bkpt 0xab" : "+r"(op) : "r"(arg) : "memory");
}

static void finish(unsigned status, const char *message)
{
    unsigned args[] = { 0x20026, status };
    semihost(4, message);  // SYS_WRITE0
    semihost(0x20, args);  // SYS_EXIT_EXTENDED
    for (;;) {
    }
}

void heap_replay_assert(bool condition, const char *message)
{
    if (!condition) {
        finish(1, message);
    }
}

static uint8_t *first_fit(uint8_t *base, unsigned rounded, unsigned alignment)
{
    for (unsigned offset = unit; offset + rounded <= block; offset += unit) {
        unsigned prefix = offset - unit;
        if ((prefix == 0 || prefix > unit) && (uintptr_t)(base + offset) % alignment == 0) {
            return base + offset;
        }
    }
    return NULL;
}

static void check_allocation(uint8_t *base, unsigned request, unsigned alignment)
{
    vsf_dlist_t lists[20] = { 0 };
    vsf_heap_t heap = { .freelist = lists, .freelist_num = 20 };
    __vsf_heap_init(&heap);
    __vsf_heap_add_buffer(&heap, base, block + unit);
    unsigned rounded = (request + 3u) & ~3u;
    uint8_t *expected = first_fit(base, rounded, alignment);
    void *result = __vsf_heap_malloc_aligned(&heap, request, alignment);
    VSF_ASSERT(result == expected);
    if (result != NULL) {
        VSF_ASSERT(heap.statistics.used_size >= unit + rounded && heap.statistics.used_size <= block);
        __vsf_heap_free(&heap, result);
    }
    VSF_ASSERT(heap.statistics.used_size == 0);
}

void start(void)
{
    static _Alignas(64) uint8_t arena[block + unit + 48];
    unsigned cases = 0;
    for (unsigned phase = 0; phase < 4; phase++) {
        for (unsigned alignment = 1; alignment <= 64; alignment *= 2) {
            for (unsigned request = 1; request <= 128; request++) {
                check_allocation(arena + phase * unit, request, alignment);
                cases++;
            }
        }
    }
    VSF_ASSERT(cases == 3584);
    finish(0, "heap_fit: 3584 ARM allocation/free cases passed\n");
}

__attribute__((section(".vectors"), used)) const uintptr_t vectors[] = { 0x20010000u, (uintptr_t)start };
