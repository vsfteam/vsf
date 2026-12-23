#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hal/arch/vsf_arch.h"

static void (*__g_protect_hook)(void) = NULL;

static vsf_protect_t __test_mem_stream_protect(void)
{
    if (__g_protect_hook != NULL) {
        void (*hook)(void) = __g_protect_hook;
        __g_protect_hook = NULL;
        hook();
    }
    return 0;
}

static void __test_mem_stream_unprotect(vsf_protect_t orig)
{
    (void)orig;
}

#define vsf_protect_test()          __test_mem_stream_protect()
#define vsf_unprotect_test(__orig)  __test_mem_stream_unprotect(__orig)

#include "service/simple_stream/mem_stream/vsf_mem_stream.c"

void vsf_test_assert_fail(const char *expr, const char *file, int line)
{
    fprintf(stderr, "VSF_ASSERT failed: %s at %s:%d\n", expr, file, line);
    abort();
}

#define CHECK(cond)                                                             \
    do {                                                                        \
        if (!(cond)) {                                                          \
            fprintf(stderr, "CHECK failed at line %d: %s\n", __LINE__, #cond);  \
            return 1;                                                           \
        }                                                                       \
    } while (0)

static vsf_mem_stream_t *__g_isr_stream = NULL;

static void __isr_inject_write(void)
{
    const uint8_t extra[4] = { 0xD1, 0xD2, 0xD3, 0xD4 };
    vsf_stream_write(&__g_isr_stream->use_as__vsf_stream_t, (uint8_t *)extra, sizeof(extra));
}

static int test_read_preserves_concurrent_isr_write(void)
{
    uint8_t storage[32] = { 0 };
    vsf_mem_stream_t ms = {
        .op = &vsf_mem_stream_op,
        .buffer = storage,
        .size = sizeof(storage),
    };
    vsf_stream_init(&ms.use_as__vsf_stream_t);

    const uint8_t initial[6] = { 0x11, 0x22, 0x33, 0x44, 0x55, 0x66 };
    CHECK(6 == vsf_stream_write(&ms.use_as__vsf_stream_t, (uint8_t *)initial, sizeof(initial)));

    __g_isr_stream = &ms;
    __g_protect_hook = __isr_inject_write;

    uint8_t out1[6] = { 0 };
    CHECK(6 == vsf_stream_read(&ms.use_as__vsf_stream_t, out1, sizeof(out1)));
    CHECK(0 == memcmp(out1, initial, sizeof(initial)));
    CHECK(4 == vsf_stream_get_data_size(&ms.use_as__vsf_stream_t));

    uint8_t out2[4] = { 0 };
    const uint8_t expected[4] = { 0xD1, 0xD2, 0xD3, 0xD4 };
    CHECK(4 == vsf_stream_read(&ms.use_as__vsf_stream_t, out2, sizeof(out2)));
    CHECK(0 == memcmp(out2, expected, sizeof(expected)));
    CHECK(0 == vsf_stream_get_data_size(&ms.use_as__vsf_stream_t));
    return 0;
}

static int test_get_wbuf_holds_position_during_concurrent_drain(void)
{
    uint8_t storage[32] = { 0 };
    vsf_mem_stream_t ms = {
        .op = &vsf_mem_stream_op,
        .buffer = storage,
        .size = sizeof(storage),
    };
    vsf_stream_init(&ms.use_as__vsf_stream_t);

    const uint8_t first[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    CHECK(8 == vsf_stream_write(&ms.use_as__vsf_stream_t, (uint8_t *)first, sizeof(first)));

    uint8_t *wptr = NULL;
    uint_fast32_t wlen = vsf_stream_get_wbuf(&ms.use_as__vsf_stream_t, &wptr);
    CHECK(wptr == &storage[8]);
    CHECK(wlen == 24);

    uint8_t drained[8] = { 0 };
    CHECK(8 == vsf_stream_read(&ms.use_as__vsf_stream_t, drained, sizeof(drained)));
    CHECK(0 == memcmp(drained, first, sizeof(first)));
    CHECK(ms.wpos == 8);
    CHECK(ms.rpos == 8);

    const uint8_t second[4] = { 0xA1, 0xA2, 0xA3, 0xA4 };
    memcpy(wptr, second, sizeof(second));
    CHECK(4 == vsf_stream_write(&ms.use_as__vsf_stream_t, NULL, sizeof(second)));

    uint8_t out[4] = { 0 };
    CHECK(4 == vsf_stream_read(&ms.use_as__vsf_stream_t, out, sizeof(out)));
    CHECK(0 == memcmp(out, second, sizeof(second)));
    return 0;
}

int main(void)
{
    if (test_read_preserves_concurrent_isr_write() != 0) {
        return EXIT_FAILURE;
    }
    if (test_get_wbuf_holds_position_during_concurrent_drain() != 0) {
        return EXIT_FAILURE;
    }
    puts("vsf_mem_stream_unit: ALL PASS");
    return EXIT_SUCCESS;
}
