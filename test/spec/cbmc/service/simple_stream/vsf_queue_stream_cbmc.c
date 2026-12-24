/* @cbmc cfg=core_ext unwind=4 lower_plooc=true extra_args=-DVSF_CBMC_USE_QUEUE_STREAM=1 sources=source/service/simple_stream/queue_stream/vsf_queue_stream.c,source/utilities/template/vsf_list.c */
/* Direct-link CBMC proof for real VSF service/simple_stream/vsf_simple_stream.c,
 * service/simple_stream/queue_stream/vsf_queue_stream.c, and
 * utilities/template/vsf_list.c:
 * verifies bounded queue_stream max_buffer_size and max_entry_num enforcement,
 * multi-node cross-boundary reads, OOM allocation rejection, and zero heap leaks. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#define __VSF_QUEUE_STREAM_CLASS_INHERIT__
#include "service/simple_stream/vsf_simple_stream.h"
#include "service/simple_stream/queue_stream/vsf_queue_stream.h"

enum {
    VSF_CBMC_MAX_BUF = 3u,
    VSF_CBMC_MAX_ENTRIES = 2u,
};

typedef struct vsf_cbmc_qnode_t {
    vsf_slist_node_t buffer_node;
    uint32_t size;
    uint32_t pos;
    uint8_t payload[4];
} vsf_cbmc_qnode_t;

static vsf_cbmc_qnode_t __qnode0;
static vsf_cbmc_qnode_t __qnode1;
static bool __qnode_used[VSF_CBMC_MAX_ENTRIES];
static uint32_t __qnode_next = 0u;
static uint32_t __alloc_live = 0u;
static bool __force_oom = false;

void *vsf_heap_malloc_imp(uint_fast32_t size)
{
    if (__force_oom || __qnode_next >= VSF_CBMC_MAX_ENTRIES) {
        return NULL;
    }
    __CPROVER_assert(size <= sizeof(vsf_cbmc_qnode_t), "bounded queue node allocation");
    uint32_t idx = __qnode_next++;
    __qnode_used[idx] = true;
    __alloc_live++;
    return (idx == 0u) ? (void *)&__qnode0 : (void *)&__qnode1;
}

void vsf_heap_free_imp(void *buffer)
{
    __CPROVER_assert(buffer != NULL, "vsf_heap_free never called with NULL");
    if (buffer == (void *)&__qnode0) {
        __CPROVER_assert(__qnode_used[0], "no double free qnode 0");
        __qnode_used[0] = false;
        __alloc_live--;
    } else if (buffer == (void *)&__qnode1) {
        __CPROVER_assert(__qnode_used[1], "no double free qnode 1");
        __qnode_used[1] = false;
        __alloc_live--;
    } else {
        __CPROVER_assert(false, "vsf_heap_free pointer belongs to qnodes");
    }
}

static uint8_t __nondet_u8(void)
{
    uint8_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

int main(void)
{
    vsf_queue_stream_t qs = {
        .use_as__vsf_stream_t = {
            .op = &vsf_queue_stream_op,
        },
        .max_buffer_size = (int32_t)VSF_CBMC_MAX_BUF,
        .max_entry_num = (int32_t)VSF_CBMC_MAX_ENTRIES,
    };
    vsf_stream_t *s = &qs.use_as__vsf_stream_t;

    vsf_queue_stream_op.init(s);
    __CPROVER_assert(vsf_queue_stream_op.get_buff_length(s) == VSF_CBMC_MAX_BUF, "buff_size matches max_buffer_size");
    __CPROVER_assert(vsf_queue_stream_op.get_data_length(s) == 0u, "starts empty");
    __CPROVER_assert(vsf_queue_stream_op.get_avail_length(s) == VSF_CBMC_MAX_BUF, "starts with full free size");

    uint8_t *rptr = NULL;
    __CPROVER_assert(vsf_queue_stream_op.get_rbuf(s, &rptr) == 0u, "empty get_rbuf returns 0");

    uint8_t w1 = 2u;
    uint8_t w2 = __nondet_u8();
    uint8_t r1 = __nondet_u8();
    bool test_oom = (__nondet_u8() & 1u) != 0u;
    __CPROVER_assume(w2 >= 1u && w2 <= 2u);
    __CPROVER_assume(r1 >= 1u && r1 <= VSF_CBMC_MAX_BUF);

    uint8_t src1[2] = { 0x01u, 0x02u };
    uint8_t src2[2] = { 0x11u, 0x12u };
    uint8_t expected[VSF_CBMC_MAX_BUF] = { 0 };
    uint32_t total = 0u;

    /* Optional OOM check on first write. */
    if (test_oom) {
        __force_oom = true;
        __CPROVER_assert(vsf_queue_stream_op.write(s, src1, w1) == 0u, "OOM write returns 0");
        __CPROVER_assert(vsf_queue_stream_op.get_data_length(s) == 0u && __alloc_live == 0u,
                         "OOM leaves stream and heap clean");
        __force_oom = false;
    }

    uint_fast32_t n1 = vsf_queue_stream_op.write(s, src1, w1);
    __CPROVER_assert(n1 == w1, "first write fits in max_buffer_size");
    for (uint32_t i = 0u; i < n1; i++) {
        expected[total++] = src1[i];
    }
    __CPROVER_assert(__alloc_live == 1u, "first write allocates 1 node");
    __CPROVER_assert(vsf_queue_stream_op.get_data_length(s) == total, "data_size matches after first write");

    uint_fast32_t expect_n2 = VSF_CBMC_MAX_BUF - total;
    if (w2 < expect_n2) {
        expect_n2 = w2;
    }
    uint_fast32_t n2 = vsf_queue_stream_op.write(s, src2, w2);
    __CPROVER_assert(n2 == expect_n2, "second write clamps to remaining max_buffer_size");
    for (uint32_t i = 0u; i < n2; i++) {
        expected[total++] = src2[i];
    }
    __CPROVER_assert(__alloc_live == 2u, "second write allocates second node");

    /* Entry limit reached (max_entry_num == 2): third write must return 0. */
    __CPROVER_assert(vsf_queue_stream_op.get_avail_length(s) == 0u, "free_size is 0 when entry_num == max_entry_num");
    __CPROVER_assert(vsf_queue_stream_op.write(s, src1, 1u) == 0u, "third write blocked by max_entry_num");

    /* get_rbuf points to head node's unread bytes. */
    __CPROVER_assert(vsf_queue_stream_op.get_rbuf(s, &rptr) == n1 && rptr != NULL, "get_rbuf returns head node size");
    __CPROVER_assert(rptr[0] == expected[0], "get_rbuf first byte matches head node");

    /* Read r1 bytes (may be partial within node 1, exact node 1, or span node 1 + node 2). */
    uint8_t dst[VSF_CBMC_MAX_BUF] = { 0 };
    uint_fast32_t expect_r1 = (r1 < total) ? r1 : total;
    uint_fast32_t got1 = vsf_queue_stream_op.read(s, dst, r1);
    __CPROVER_assert(got1 == expect_r1, "first read returns min(r1, total)");
    for (uint32_t i = 0u; i < VSF_CBMC_MAX_BUF; i++) {
        if (i < got1) {
            __CPROVER_assert(dst[i] == expected[i], "first read preserves cross-node FIFO bytes");
        }
    }

    /* Drain any remaining bytes into separate dst2 (zero symbolic pointer offset). */
    uint8_t dst2[VSF_CBMC_MAX_BUF] = { 0 };
    uint_fast32_t rem = total - got1;
    uint_fast32_t got2 = vsf_queue_stream_op.read(s, dst2, VSF_CBMC_MAX_BUF);
    __CPROVER_assert(got2 == rem, "second read drains remaining bytes");
    for (uint32_t i = 0u; i < VSF_CBMC_MAX_BUF; i++) {
        if (i < got2) {
            __CPROVER_assert(dst2[i] == expected[got1 + i], "drain read preserves remaining FIFO bytes");
        }
    }

    __CPROVER_assert(vsf_queue_stream_op.get_data_length(s) == 0u, "stream empty after drain");
    __CPROVER_assert(__alloc_live == 0u, "all allocated queue nodes freed without leak");
    __CPROVER_assert(vsf_queue_stream_op.read(s, dst, 1u) == 0u, "empty read returns 0");

#ifdef VSF_CBMC_COVER
    __CPROVER_cover(test_oom);
    __CPROVER_cover(!test_oom);
    __CPROVER_cover(w1 + w2 > VSF_CBMC_MAX_BUF);
    __CPROVER_cover(r1 < n1);
    __CPROVER_cover(r1 == n1);
    __CPROVER_cover(r1 >= total);
#endif
    return 0;
}
