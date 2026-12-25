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

/* Weak bswap_{16,32,64} fallbacks for big-endian host test targets that do not
 * link source/hal/arch/vsf_arch_abstraction.c. */

/*============================ INCLUDES ======================================*/

#include <stdint.h>

/*============================ MACROS ========================================*/

#if defined(__GNUC__) || defined(__clang__)
#   define __VSF_TEST_BE_WEAK __attribute__((weak))
#else
#   define __VSF_TEST_BE_WEAK
#endif

/*============================ IMPLEMENTATION ================================*/

__VSF_TEST_BE_WEAK uint_fast16_t bswap_16(uint_fast16_t value16)
{
#if defined(__GNUC__) || defined(__clang__)
    return (uint_fast16_t)__builtin_bswap16((uint16_t)value16);
#else
    uint16_t v = (uint16_t)value16;
    return (uint_fast16_t)(((v & 0x00FFu) << 8) | ((v & 0xFF00u) >> 8));
#endif
}

__VSF_TEST_BE_WEAK uint_fast32_t bswap_32(uint_fast32_t value32)
{
#if defined(__GNUC__) || defined(__clang__)
    return (uint_fast32_t)__builtin_bswap32((uint32_t)value32);
#else
    uint32_t v = (uint32_t)value32;
    return (uint_fast32_t)(
        ((v & 0x000000FFu) << 24) |
        ((v & 0x0000FF00u) << 8)  |
        ((v & 0x00FF0000u) >> 8)  |
        ((v & 0xFF000000u) >> 24));
#endif
}

#ifdef UINT64_MAX
__VSF_TEST_BE_WEAK uint_fast64_t bswap_64(uint_fast64_t value64)
{
#if defined(__GNUC__) || defined(__clang__)
    return (uint_fast64_t)__builtin_bswap64((uint64_t)value64);
#else
    uint64_t v = (uint64_t)value64;
    return ((uint_fast64_t)bswap_32((uint_fast32_t)v) << 32) |
           (uint_fast64_t)bswap_32((uint_fast32_t)(v >> 32));
#endif
}
#endif
