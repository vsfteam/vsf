#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "component/crypto/hash/crc/vsf_crc.h"
#include CRC_SOURCE

static uint32_t ref_crc(unsigned bitlen, uint32_t poly, uint32_t initial,
                        const uint8_t *buf, size_t len)
{
    uint64_t mask = (bitlen == 32) ? 0xFFFFFFFFULL : ((1ULL << bitlen) - 1ULL);
    uint64_t msb  = 1ULL << (bitlen - 1);
    uint64_t rem  = (uint64_t)initial & mask;
    unsigned shift = bitlen - 8;

    for (size_t i = 0; i < len; i++) {
        rem ^= ((uint64_t)buf[i]) << shift;
        for (unsigned b = 0; b < 8; b++) {
            if (rem & msb) {
                rem = ((rem << 1) ^ poly) & mask;
            } else {
                rem = (rem << 1) & mask;
            }
        }
    }
    return (uint32_t)(rem & mask);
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

int main(void)
{
    const vsf_crc_t crc32_mpeg2 = {
        .bitlen = VSF_CRC_BITLEN32,
        .poly   = 0x04C11DB7U,
    };
    const vsf_crc_t *cfgs[4] = {
        &vsf_crc8_ccitt,
        &vsf_crc16_ccitt,
        &vsf_crc16_ibm,
        &crc32_mpeg2,
    };
    const char *names[4] = { "crc8_ccitt", "crc16_ccitt", "crc16_ibm", "crc32_mpeg2" };

    int fails = 0;

    uint8_t check[9] = { '1','2','3','4','5','6','7','8','9' };
    struct {
        const vsf_crc_t *cfg;
        uint32_t init;
        uint32_t expect;
        const char *label;
    } vecs[] = {
        { &vsf_crc8_ccitt,  0x00U,       0xF4U,       "crc8_ccitt/check" },
        { &vsf_crc16_ccitt, 0xFFFFU,     0x29B1U,     "crc16_ccitt_ffff/check" },
        { &vsf_crc16_ccitt, 0x0000U,     0x31C3U,     "crc16_ccitt_0000/check" },
        { &vsf_crc16_ibm,   0x0000U,     0xFEE8U,     "crc16_ibm/check" },
        { &crc32_mpeg2,     0xFFFFFFFFU, 0x0376E6E7U, "crc32_mpeg2/check" },
    };
    for (size_t i = 0; i < sizeof(vecs) / sizeof(vecs[0]); i++) {
        uint32_t got = (uint32_t)vsf_crc(vecs[i].cfg, vecs[i].init, check, sizeof(check));
        uint32_t ref = ref_crc(vecs[i].cfg->bitlen, vecs[i].cfg->poly, vecs[i].init, check, sizeof(check));
        if (got != vecs[i].expect || got != ref) {
            printf("FAIL vec %s: got=0x%08X ref=0x%08X expect=0x%08X\n",
                   vecs[i].label, got, ref, vecs[i].expect);
            fails++;
        }
    }

    uint8_t hibit[4] = { 0x80, 0xFF, 0x81, 0xFE };
    uint32_t got32 = (uint32_t)vsf_crc(&crc32_mpeg2, 0xFFFFFFFFU, hibit, sizeof(hibit));
    uint32_t ref32 = ref_crc(32, crc32_mpeg2.poly, 0xFFFFFFFFU, hibit, sizeof(hibit));
    if (got32 != ref32) {
        printf("FAIL crc32 hibit: got=0x%08X ref=0x%08X\n", got32, ref32);
        fails++;
    }

    uint32_t rng = 0xC0DEC0DEU;
    uint8_t buf[64];
    int steps = 0;
    for (int c = 0; c < 4; c++) {
        for (int t = 0; t < 2500; t++) {
            size_t len = xorshift32(&rng) % (sizeof(buf) + 1);
            for (size_t i = 0; i < len; i++) {
                buf[i] = (uint8_t)(xorshift32(&rng) & 0xFFU);
            }
            uint32_t init = xorshift32(&rng);
            uint32_t full = (uint32_t)vsf_crc(cfgs[c], init, buf, (uint_fast32_t)len);
            uint32_t ref  = ref_crc(cfgs[c]->bitlen, cfgs[c]->poly, init, buf, len);
            size_t split  = (len == 0) ? 0 : (xorshift32(&rng) % (len + 1));
            uint32_t mid  = (uint32_t)vsf_crc(cfgs[c], init, buf, (uint_fast32_t)split);
            uint32_t chnk = (uint32_t)vsf_crc(cfgs[c], mid, buf + split, (uint_fast32_t)(len - split));
            if (full != ref || chnk != ref) {
                printf("FAIL rand %s t=%d len=%zu split=%zu: full=0x%08X chnk=0x%08X ref=0x%08X\n",
                       names[c], t, len, split, full, chnk, ref);
                fails++;
                if (fails > 20) {
                    break;
                }
            }
            steps++;
        }
    }

    printf("CRC_DIFF steps=%d fails=%d VERDICT=%s\n", steps, fails, fails == 0 ? "PASS" : "FAIL");
    return fails == 0 ? 0 : 1;
}
