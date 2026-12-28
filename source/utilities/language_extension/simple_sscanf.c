/*****************************************************************************
 *   Copyright(C)2009-2022 by VSF Team                                       *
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

#include "../vsf_utilities_cfg.h"

#if VSF_USE_SIMPLE_SSCANF == ENABLED

#include "../compiler/compiler.h"

/*============================ MACROS ========================================*/
/*============================ MACROFIED FUNCTIONS ===========================*/
/*============================ TYPES =========================================*/
/*============================ PROTOTYPES ====================================*/
/*============================ LOCAL VARIABLES ===============================*/
/*============================ GLOBAL VARIABLES ==============================*/
/*============================ IMPLEMENTATION ================================*/

static char * __skip_space(char *str, size_t *size)
{
    while (*size && isspace((unsigned char)*str)) {
        str++;
        (*size)--;
    }
    return str;
}

static bool __is_in_seq(char ch, const char *seq, int seq_len)
{
    for (int i = 0; i < seq_len; i++) {
        if (ch == seq[i]) {
            return true;
        }
    }
    return false;
}

int vsnscanf(const char *str, size_t size, const char *format, va_list ap)
{
    union {
        char integer_buf[64];
        char seq_buf[256];
    } buf;
    const char *str_start = str;
    char ch, *ptr;
    char *strtmp;
    int result = 0;

    while (*format != '\0') {
        ch = *format++;
        if (isspace((unsigned char)ch)) {
            str = __skip_space((char *)str, &size);
            continue;
        }
        if (ch == '%') {
            int width = 0;
            int len_mod = 0;
            union {
                struct {
                    unsigned is_signed      : 1;
                    unsigned no_assign      : 1;
                };
                unsigned all;
            } flags;
            int radix;

            bool seqnot;
            int seqlen;

            flags.all = 0;
            if ('*' == *format) {
                flags.no_assign = 1;
                format++;
            }
            while ((*format >= '0') && (*format <= '9')) {
                width = width * 10 + (*format++ - '0');
            }
            if ('h' == *format) {
                format++;
                if ('h' == *format) {
                    len_mod = -2;
                    format++;
                } else {
                    len_mod = -1;
                }
            } else if ('l' == *format) {
                format++;
                if ('l' == *format) {
                    len_mod = 2;
                    format++;
                } else {
                    len_mod = 1;
                }
            }

            if (*format == '\0') {
                goto end;
            }
            ch = *format++;
            switch (ch) {
            case '%':
                str = __skip_space((char *)str, &size);
                if (!size || (*str == '\0')) {
                    if (!result) { result = -1; }
                    goto end;
                }
                if (*str != '%') {
                    goto end;
                }
                str++;
                size--;
                break;
            case '[':
                seqlen = 0;
                seqnot = (*format == '^');
                if (seqnot) { format++; }

                while (true) {
                    if (seqlen >= (int)dimof(buf.seq_buf)) {
                        return -1;
                    }
                    buf.seq_buf[seqlen] = *format++;
                    if (!buf.seq_buf[seqlen]) {
                        return -1;
                    } else if ((buf.seq_buf[seqlen] == ']') && (seqlen > 0)) {
                        break;
                    } else if (buf.seq_buf[seqlen] == '-') {
                        char last = *format++;
                        if (!seqlen || !last) { return -1; }
                        if (    ((unsigned char)last < (unsigned char)buf.seq_buf[seqlen - 1])
                            ||  (seqlen + (int)((unsigned char)last - (unsigned char)buf.seq_buf[seqlen - 1]) >= (int)dimof(buf.seq_buf))) {
                            return -1;
                        }
                        while ((unsigned char)last > (unsigned char)buf.seq_buf[seqlen - 1]) {
                            buf.seq_buf[seqlen] = buf.seq_buf[seqlen - 1] + 1;
                            seqlen++;
                        }
                        continue;
                    }
                    seqlen++;
                }

                if (!size || (*str == '\0')) {
                    if (!result) { result = -1; }
                    goto end;
                }
                ptr = flags.no_assign ? NULL : va_arg(ap, char *);
                {
                    int rem = (width > 0) ? width : -1;
                    int copied = 0;
                    while ( size && (*str != '\0')
                        &&  (   (seqnot && !__is_in_seq(*str, buf.seq_buf, seqlen))
                            ||  (!seqnot && __is_in_seq(*str, buf.seq_buf, seqlen)))
                        &&  ((rem < 0) || (rem-- > 0))) {
                        if (ptr != NULL) {
                            *ptr++ = *str;
                        }
                        str++;
                        size--;
                        copied++;
                    }
                    if (!copied) {
                        goto end;
                    }
                    if (ptr != NULL) {
                        *ptr = '\0';
                    }
                    if (!flags.no_assign) {
                        result++;
                    }
                }
                break;
            case 'u':
                flags.is_signed = 0;
                radix = 10;
                goto parse_integer;
            case 'i':
                flags.is_signed = 1;
                radix = 0;
                goto parse_integer;
            case 'd':
                flags.is_signed = 1;
                radix = 10;
                goto parse_integer;
            case 'o':
                flags.is_signed = 0;
                radix = 8;
                goto parse_integer;
            case 'x':
            case 'X':
                flags.is_signed = 0;
                radix = 16;
                goto parse_integer;

            parse_integer:
                str = __skip_space((char *)str, &size);
                if (!size || (*str == '\0')) {
                    if (!result) { result = -1; }
                    goto end;
                }
                if ((width > 0) || (size != (size_t)-1)) {
                    size_t limit = size;
                    if ((width > 0) && ((size_t)width < limit)) {
                        limit = (size_t)width;
                    }
                    if (limit >= sizeof(buf.integer_buf)) {
                        limit = sizeof(buf.integer_buf) - 1;
                    }
                    size_t copy_len = 0;
                    while ((copy_len < limit) && (str[copy_len] != '\0')) {
                        buf.integer_buf[copy_len] = str[copy_len];
                        copy_len++;
                    }
                    buf.integer_buf[copy_len] = '\0';
                    ptr = buf.integer_buf;
                } else {
                    ptr = (char *)str;
                }
                if ((radix == 0) || (radix == 16)) {
                    const char *chk = ptr;
                    if ((*chk == '+') || (*chk == '-')) {
                        chk++;
                    }
                    if ((chk[0] == '0') && ((chk[1] == 'x') || (chk[1] == 'X'))
                        && !isxdigit((unsigned char)chk[2])) {
                        goto end;
                    }
                }
                if (flags.is_signed) {
                    long long val = strtoll(ptr, &strtmp, radix);
                    if (strtmp == ptr) {
                        goto end;
                    }
                    if (!flags.no_assign) {
                        if (len_mod == -2) {
                            *va_arg(ap, signed char *) = (signed char)val;
                        } else if (len_mod == -1) {
                            *va_arg(ap, short *) = (short)val;
                        } else if (len_mod == 0) {
                            *va_arg(ap, int *) = (int)val;
                        } else if (len_mod == 1) {
                            *va_arg(ap, long *) = (long)val;
                        } else {
                            *va_arg(ap, long long *) = val;
                        }
                        result++;
                    }
                } else {
                    unsigned long long val = strtoull(ptr, &strtmp, radix);
                    if (strtmp == ptr) {
                        goto end;
                    }
                    if (!flags.no_assign) {
                        if (len_mod == -2) {
                            *va_arg(ap, unsigned char *) = (unsigned char)val;
                        } else if (len_mod == -1) {
                            *va_arg(ap, unsigned short *) = (unsigned short)val;
                        } else if (len_mod == 0) {
                            *va_arg(ap, unsigned int *) = (unsigned int)val;
                        } else if (len_mod == 1) {
                            *va_arg(ap, unsigned long *) = (unsigned long)val;
                        } else {
                            *va_arg(ap, unsigned long long *) = val;
                        }
                        result++;
                    }
                }
                {
                    size_t cur_size = (size_t)(strtmp - ptr);
                    size -= cur_size;
                    str += cur_size;
                }
                break;
            case 'f':
                str = __skip_space((char *)str, &size);
                if (!size || (*str == '\0')) {
                    if (!result) { result = -1; }
                    goto end;
                }
                if ((width > 0) || (size != (size_t)-1)) {
                    size_t limit = size;
                    if ((width > 0) && ((size_t)width < limit)) {
                        limit = (size_t)width;
                    }
                    if (limit >= sizeof(buf.integer_buf)) {
                        limit = sizeof(buf.integer_buf) - 1;
                    }
                    size_t copy_len = 0;
                    while ((copy_len < limit) && (str[copy_len] != '\0')) {
                        buf.integer_buf[copy_len] = str[copy_len];
                        copy_len++;
                    }
                    buf.integer_buf[copy_len] = '\0';
                    ptr = buf.integer_buf;
                } else {
                    ptr = (char *)str;
                }
                if (len_mod >= 1) {
                    double val = strtod(ptr, &strtmp);
                    if (strtmp == ptr) {
                        goto end;
                    }
                    if (!flags.no_assign) {
                        *va_arg(ap, double *) = val;
                        result++;
                    }
                } else {
                    float val = strtof(ptr, &strtmp);
                    if (strtmp == ptr) {
                        goto end;
                    }
                    if (!flags.no_assign) {
                        *va_arg(ap, float *) = val;
                        result++;
                    }
                }
                {
                    size_t cur_size = (size_t)(strtmp - ptr);
                    size -= cur_size;
                    str += cur_size;
                }
                break;
            case 'c': {
                    int count = (width > 0) ? width : 1;
                    size_t avail = 0;
                    while ((avail < (size_t)count) && (avail < size) && (str[avail] != '\0')) {
                        avail++;
                    }
                    if (avail < (size_t)count) {
                        if (!result) { result = -1; }
                        goto end;
                    }
                    ptr = flags.no_assign ? NULL : va_arg(ap, char *);
                    for (int i = 0; i < count; i++) {
                        if (ptr != NULL) {
                            *ptr++ = *str;
                        }
                        str++;
                        size--;
                    }
                    if (!flags.no_assign) {
                        result++;
                    }
                }
                break;
            case 's': {
                    str = __skip_space((char *)str, &size);
                    if (!size || (*str == '\0')) {
                        if (!result) { result = -1; }
                        goto end;
                    }
                    ptr = flags.no_assign ? NULL : va_arg(ap, char *);
                    int rem = (width > 0) ? width : -1;
                    int copied = 0;
                    while (size && (*str != '\0') && !isspace((unsigned char)*str) && ((rem < 0) || (rem-- > 0))) {
                        if (ptr != NULL) {
                            *ptr++ = *str;
                        }
                        str++;
                        size--;
                        copied++;
                    }
                    if (!copied) {
                        goto end;
                    }
                    if (ptr != NULL) {
                        *ptr = '\0';
                    }
                    if (!flags.no_assign) {
                        result++;
                    }
                }
                break;
            case 'n':
                if (!flags.no_assign) {
                    ptrdiff_t consumed = str - str_start;
                    if (len_mod == -2) {
                        *va_arg(ap, signed char *) = (signed char)consumed;
                    } else if (len_mod == -1) {
                        *va_arg(ap, short *) = (short)consumed;
                    } else if (len_mod == 0) {
                        *va_arg(ap, int *) = (int)consumed;
                    } else if (len_mod == 1) {
                        *va_arg(ap, long *) = (long)consumed;
                    } else {
                        *va_arg(ap, long long *) = (long long)consumed;
                    }
                }
                break;
            default:
                goto end;
            }
        } else {
            if (!size || (*str == '\0')) {
                if (!result) { result = -1; }
                goto end;
            }
            if (*str != ch) {
                goto end;
            }
            str++;
            size--;
        }
    }
end:
    return result;
}

int vsscanf(const char *str, const char *format, va_list ap)
{
    return vsnscanf(str, (size_t)-1, format, ap);
}

int snscanf(const char *str, size_t size, const char *format, ...)
{
    int result;
    va_list ap;
    va_start(ap, format);
        result = vsnscanf(str, size, format, ap);
    va_end(ap);
    return result;
}

int sscanf(const char *str, const char *format, ...)
{
    int result;
    va_list ap;
    va_start(ap, format);
        result = vsscanf(str, format, ap);
    va_end(ap);
    return result;
}

#endif      // VSF_USE_SIMPLE_SSCANF

/* EOF */
