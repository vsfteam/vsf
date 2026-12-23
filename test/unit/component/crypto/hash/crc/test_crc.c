#include <inttypes.h>
#include <stddef.h>
#include <stdint.h>

#include "component/crypto/hash/crc/vsf_crc.h"
#include "component/test/vsf_test/vsf_test.h"

typedef struct crc_vector_t {
    const uint8_t *data;
    size_t         len;
    bool           use_ramp_256;
    uint32_t       expected[4];
} crc_vector_t;

static const uint8_t s_vec_check[] = { '1', '2', '3', '4', '5', '6', '7', '8', '9' };
static const uint8_t s_vec_bit7[]  = { 0x80u };
static const uint8_t s_vec_all1[]  = { 0xFFu };
static const uint8_t s_vec_mixed[] = { 0x80u, 0x00u, 0xFFu, 0x7Fu };

static const crc_vector_t s_crc_vectors[] = {
    { NULL,        0u,                  false, { 0x00u, 0x0000u, 0x0000u, 0xFFFFFFFFu } },
    { s_vec_check, sizeof(s_vec_check), false, { 0xF4u, 0x31C3u, 0xFEE8u, 0x0376E6E7u } },
    { s_vec_bit7,  sizeof(s_vec_bit7),  false, { 0x89u, 0x9188u, 0x8303u, 0x27045F5Au } },
    { s_vec_all1,  sizeof(s_vec_all1),  false, { 0xF3u, 0x1EF0u, 0x0202u, 0xFFFFFF00u } },
    { s_vec_mixed, sizeof(s_vec_mixed), false, { 0x9Cu, 0x51BFu, 0x8331u, 0xF7A664F5u } },
    { NULL,        256u,                true,  { 0x14u, 0x7E55u, 0x3B7Au, 0x494A116Au } },
};

static void __vsf_test_crc_run(vsf_test_ctx_t *runner, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(case_idx);
    VSF_UNUSED_PARAM(inst);
    VSF_UNUSED_PARAM(kv);

    const crc_vector_t *vec = (const crc_vector_t *)runner->params;
    VSF_TEST_ASSERT_CTX(runner, vec != NULL);

    uint8_t ramp[256];
    const uint8_t *data = vec->data;
    if (vec->use_ramp_256) {
        for (size_t i = 0; i < sizeof(ramp); i++) {
            ramp[i] = (uint8_t)i;
        }
        data = ramp;
    }

    const vsf_crc_t crc32_mpeg2 = {
        .bitlen = VSF_CRC_BITLEN32,
        .poly = 0x04C11DB7u,
    };
    const vsf_crc_t *const algorithms[] = {
        &vsf_crc8_ccitt, &vsf_crc16_ccitt, &vsf_crc16_ibm, &crc32_mpeg2,
    };
    static const char *const alg_names[] = {
        "crc8_ccitt", "crc16_ccitt", "crc16_ibm", "crc32_mpeg2",
    };
    const uint_fast32_t seeds[] = { 0u, 0u, 0u, UINT32_MAX };
    size_t split = vec->len / 2u;

    for (size_t i = 0; i < dimof(algorithms); i++) {
        const vsf_crc_t *crc = algorithms[i];
        uint_fast32_t full = vsf_crc(crc, seeds[i], (uint8_t *)data, vec->len);
        uint_fast32_t partial = vsf_crc(crc, seeds[i], (uint8_t *)data, split);
        uint_fast32_t continued = vsf_crc(crc, partial, (uint8_t *)(data != NULL ? data + split : NULL), vec->len - split);

        VSF_TEST_METRIC_CTX(runner, alg_names[i], "%08" PRIxFAST32 "_%08" PRIxFAST32, full, continued);
        VSF_TEST_ASSERT_HEX_EQ_CTX(runner, full, vec->expected[i]);
        VSF_TEST_ASSERT_HEX_EQ_CTX(runner, continued, vec->expected[i]);
    }
}

const vsf_test_suite_t vsf_test_crc_unit = {
    .name          = "crc_unit",
    .tags          = "unit,crypto,crc",
    .cap_req       = NULL,
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = (uint16_t)dimof(s_crc_vectors),
    .params_stride = sizeof(s_crc_vectors[0]),
    .params_table  = s_crc_vectors,
    .run_fn        = __vsf_test_crc_run,
};
VSF_TEST_SUITE_REGISTER(vsf_test_crc_unit);
