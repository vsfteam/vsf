#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "component/crypto/hash/crc/vsf_crc.h"

int main(int argc, char **argv)
{
    if (argc != 2) {
        return EXIT_FAILURE;
    }

    const char *hex = argv[1];
    size_t hex_size = strlen(hex);
    size_t size = hex_size / 2;
    uint8_t data[256];
    if (hex_size % 2 != 0 || size > sizeof(data)) {
        return EXIT_FAILURE;
    }

    for (size_t i = 0; i < size; i++) {
        const char digits[] = { hex[2 * i], hex[2 * i + 1], '\0' };
        char *end;
        unsigned long byte = strtoul(digits, &end, 16);
        if (end != &digits[2]) {
            return EXIT_FAILURE;
        }
        data[i] = (uint8_t)byte;
    }

    const vsf_crc_t crc32_mpeg2 = {
        .bitlen = VSF_CRC_BITLEN32,
        .poly = 0x04C11DB7,
    };
    const vsf_crc_t *const algorithms[] = {
        &vsf_crc8_ccitt, &vsf_crc16_ccitt, &vsf_crc16_ibm, &crc32_mpeg2,
    };
    const uint_fast32_t seeds[] = { 0, 0, 0, UINT32_MAX };
    size_t split = size / 2;

    for (size_t i = 0; i < sizeof(algorithms) / sizeof(algorithms[0]); i++) {
        const vsf_crc_t *crc = algorithms[i];
        uint_fast32_t full = vsf_crc(crc, seeds[i], data, size);
        uint_fast32_t partial = vsf_crc(crc, seeds[i], data, split);
        uint_fast32_t continued = vsf_crc(crc, partial, data + split, size - split);
        printf("%08" PRIxFAST32 " %08" PRIxFAST32 "\n", full, continued);
    }

    return EXIT_SUCCESS;
}
