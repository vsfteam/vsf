#include "service/heap/vsf_heap.c"

int main(void)
{
    enum { lists = 20, unit = 16 };
    _Static_assert(sizeof(vsf_heap_mcb_t) == unit && VSF_HEAP_CFG_MCB_ALIGN == unit, "VSF ARM heap layout");
    vsf_dlist_t free_lists[lists] = { 0 };
    vsf_heap_t heap = { .freelist = free_lists, .freelist_num = lists };
    unsigned units, request, align_bits, residue;
    __CPROVER_havoc_object(&units);
    __CPROVER_havoc_object(&request);
    __CPROVER_havoc_object(&align_bits);
    __CPROVER_havoc_object(&residue);
    __CPROVER_assume(units >= 2 && units <= UINT16_MAX);
    unsigned block = unit * units;
    __CPROVER_assume(request >= 1 && request <= block - unit && align_bits <= 8 && residue < 256);
    unsigned alignment = 1u << align_bits;
    unsigned padding = __vsf_heap_calc_unaligned_size((void *)(uintptr_t)(0x20000000u + residue), alignment);
    __CPROVER_assert(padding < alignment && ((residue + padding) % alignment) == 0,
                     "padding reaches the first aligned address");

    unsigned rounded = (request + 3u) & ~3u;
    unsigned minimum = ((unit + rounded + unit - 1u) / unit) * unit;
    unsigned hint = unit + rounded + alignment - 1u;
    vsf_dlist_t *home = vsf_heap_get_freelist(&heap, block, false);
    vsf_dlist_t *lower = vsf_heap_get_freelist(&heap, minimum, false);
    vsf_dlist_t *fast = vsf_heap_get_freelist(&heap, hint, true);
    unsigned home_index = (unsigned)(home - free_lists);
    unsigned fast_index = (unsigned)(fast - free_lists);
    __CPROVER_assert(home_index < lists && fast_index < lists, "bucket pointers stay inside the table");
    __CPROVER_assert((16u << home_index) <= block && block < (32u << home_index),
                     "a free block belongs to its floor size class");
    __CPROVER_assert((fast_index == 0 || (8u << fast_index) < hint) && hint <= (16u << fast_index),
                     "the fast hint uses the first power-of-two class that covers it");
    __CPROVER_assert(lower >= free_lists && lower <= home, "the fallback starts no higher than a fitting block");
#ifdef VSF_CBMC_COVER
    __CPROVER_cover(fast > home);
    __CPROVER_cover(fast == home);
    __CPROVER_cover(fast < home);
    __CPROVER_cover(padding == 0);
    __CPROVER_cover(padding == 255);
#endif
    return 0;
}
