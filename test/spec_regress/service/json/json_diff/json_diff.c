#include <ctype.h>
#include <sys/wait.h>
#include <unistd.h>
#include <setjmp.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

jmp_buf vsf_json_diff_jmp;
int vsf_json_diff_jmp_armed = 0;

// must be defined before JSON_SOURCE pulls vsf_service_cfg.h, whose
// #ifndef default maps VSF_SERVICE_ASSERT to a fail-stop assert
#define VSF_SERVICE_ASSERT(expr)                                                \
    do {                                                                        \
        if (!(expr)) {                                                          \
            if (vsf_json_diff_jmp_armed) {                                      \
                longjmp(vsf_json_diff_jmp, 1);                                  \
            } else {                                                            \
                abort();                                                        \
            }                                                                   \
        }                                                                       \
    } while (0)

#include JSON_SOURCE

#define COUNT(a)                ((int)(sizeof(a) / sizeof((a)[0])))
#define PAD_ZEROS               2048
#define OUT_BUF_SIZE            1024
#define RANDOM_COUNT            100000
#define RANDOM_LMAX             10
#define FIND_MAX_PRINT          8

typedef enum c_outcome_t {
    OC_ACCEPT,
    OC_REJECT,
    OC_JMP,
} c_outcome_t;

typedef struct phase_stat_t {
    int inputs;
    int bug;                // ref-accept vs C mismatch, or roundtrip mismatch
    int permissive;         // ref-reject vs C-accept
    int cjmp;               // C hit VSF_SERVICE_ASSERT (truncated-input family)
    int both_reject;
    int unknown;            // any signature outside the known-divergence set
    int printed;
    int cls_content;
    int cls_count;
    int cls_span;
    int cls_esc;
    int cls_rt;
    int cls_size;
    int cls_pref;
    int cls_num;
} phase_stat_t;

static phase_stat_t st_a, st_b, st_c, st_d, st_rand;

static uint64_t rng_state = 0x20261201ULL;

static uint64_t rng_next(void)
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 7;
    rng_state ^= rng_state << 17;
    return rng_state;
}

// pad input into a zeroed buffer: the C parser may consume past the NUL on
// truncated input; padding keeps those reads in-allocation and deterministic
// (bytes read are '\0'), the assert fires once curlen reaches OUT_BUF bounds
static const char *pad_input(const char *s, char *buf, int bufsize)
{
    memset(buf, 0, bufsize);
    strcpy(buf, s);
    return buf;
}

// ============================ reference implementation =====================

// strict unescape: accept iff s is a well-formed JSON string literal over
// the generated alphabet; returns 0 and fills out/outlen on accept
static int ref_unescape(const char *s, char *out, int *outlen)
{
    int n = 0;

    if (*s++ != '"') {
        return -1;
    }
    while (*s != '"') {
        char ch = *s++;
        if (ch == '\0') {
            return -1;      // unterminated
        }
        if (ch == '\\') {
            ch = *s++;
            switch (ch) {
            case '"':   ch = '"';   break;
            case '\\':  ch = '\\';  break;
            case '/':   ch = '/';   break;
            case 'b':   ch = '\b';  break;
            case 'f':   ch = '\f';  break;
            case 'n':   ch = '\n';  break;
            case 'r':   ch = '\r';  break;
            case 't':   ch = '\t';  break;
            default:    return -1;  // invalid escape
            }
        }
        out[n++] = ch;
    }
    if (s[1] != '\0') {
        return -1;          // trailing garbage after closing quote
    }
    out[n] = '\0';
    *outlen = n;
    return 0;
}

// C-faithful serialization (tracks the vsf_json.c escape table)
static int ref_escape_c(const char *value, char *out)
{
    int n = 0;
    out[n++] = '"';
    for (const char *q = value; *q != '\0'; q++) {
        switch (*q) {
        case '"':   out[n++] = '\\'; out[n++] = '"';    break;
        case '\\':  out[n++] = '\\'; out[n++] = '\\';   break;
        case '/':   out[n++] = '\\'; out[n++] = '/';    break;
        case '\b':  out[n++] = '\\'; out[n++] = 'b';    break;
        case '\f':  out[n++] = '\\'; out[n++] = 'f';    break;
        case '\n':  out[n++] = '\\'; out[n++] = 'n';    break;
        case '\r':  out[n++] = '\\'; out[n++] = 'r';    break;
        case '\t':  out[n++] = '\\'; out[n++] = 't';    break;
        default:    out[n++] = *q;                      break;
        }
    }
    out[n++] = '"';
    out[n] = '\0';
    return n;
}

// reference set_string serialization (correct escape table: \f -> 'f')
static int ref_escape(const char *value, char *out)
{
    int n = 0;
    out[n++] = '"';
    for (const char *p = value; *p != '\0'; p++) {
        switch (*p) {
        case '"':   out[n++] = '\\'; out[n++] = '"';    break;
        case '\\':  out[n++] = '\\'; out[n++] = '\\';   break;
        case '/':   out[n++] = '\\'; out[n++] = '/';    break;
        case '\b':  out[n++] = '\\'; out[n++] = 'b';    break;
        case '\f':  out[n++] = '\\'; out[n++] = 'f';    break;
        case '\n':  out[n++] = '\\'; out[n++] = 'n';    break;
        case '\r':  out[n++] = '\\'; out[n++] = 'r';    break;
        case '\t':  out[n++] = '\\'; out[n++] = 't';    break;
        default:    out[n++] = *p;                      break;
        }
    }
    out[n++] = '"';
    out[n] = '\0';
    return n;
}

// simulate vsf_json_set_string against a size-limited buffer sink:
// write order is leading quote, then one unit (1-2 bytes) per value char,
// then trailing quote; each vsf_json_write_str of len bytes needs len+1
// remaining (NUL slot); returns bytes written before the first failing
// write (-1 if the full serialization fits)
static int ref_sink_prefix(const char *ser, int bufsize)
{
    int pos = 0;            // bytes copied so far
    int size = bufsize;     // remaining, includes one NUL slot
    int serlen = (int)strlen(ser);

    // leading quote
    if (size < 2) {
        return pos;
    }
    size -= 1;
    pos += 1;
    // value units between the quotes
    for (int i = 1; i < serlen - 1; i++) {
        int len = 1;
        if (ser[i] == '\\') {
            len = 2;
            i++;
        }
        if (size < len + 1) {
            return pos;
        }
        size -= len;
        pos += len;
    }
    // trailing quote
    if (size < 2) {
        return pos;
    }
    size -= 1;
    pos += 1;
    return -1;              // full serialization fits
}

// strict JSON number over generated alphabet: ^[01]+(\.[01]+)?$
static int ref_number(const char *s, double *value)
{
    int i = 0, digits = 0;
    while (isdigit((int)s[i])) {
        i++;
        digits++;
    }
    if (digits == 0) {
        return -1;
    }
    if (s[i] == '.') {
        i++;
        int frac = 0;
        while (isdigit((int)s[i])) {
            i++;
            frac++;
        }
        if (frac == 0) {
            return -1;
        }
    }
    if (s[i] != '\0') {
        return -1;
    }
    *value = strtod(s, NULL);
    return 0;
}

// strict recursive-descent validator over the generated alphabet subset
typedef struct cur_t {
    const char *p;
} cur_t;

static void rv_ws(cur_t *c)
{
    while (isspace((int)*c->p)) {
        c->p++;
    }
}

static int rv_string(cur_t *c)
{
    if (*c->p != '"') {
        return -1;
    }
    c->p++;
    while (*c->p != '"') {
        char ch = *c->p++;
        if (ch == '\0') {
            return -1;
        }
        if (ch == '\\') {
            ch = *c->p++;
            if ((ch != '"') && (ch != '\\') && (ch != '/') && (ch != 'b')
                    && (ch != 'f') && (ch != 'n') && (ch != 'r') && (ch != 't')) {
                return -1;
            }
        }
    }
    c->p++;
    return 0;
}

static int rv_number(cur_t *c)
{
    const char *s = c->p;
    int digits = 0;
    while (isdigit((int)*c->p)) {
        c->p++;
        digits++;
    }
    if (digits == 0) {
        return -1;
    }
    if (*c->p == '.') {
        c->p++;
        int frac = 0;
        while (isdigit((int)*c->p)) {
            c->p++;
            frac++;
        }
        if (frac == 0) {
            return -1;
        }
    }
    return (c->p == s) ? -1 : 0;
}

static int rv_value(cur_t *c)
{
    if (*c->p == '"') {
        return rv_string(c);
    }
    if ((*c->p == '0') || (*c->p == '1') || (*c->p == '.')) {
        return rv_number(c);
    }
    if (*c->p == '{') {
        c->p++;
        rv_ws(c);
        if (*c->p == '}') {
            c->p++;
            return 0;
        }
        while (1) {
            rv_ws(c);
            if (rv_string(c) != 0) {
                return -1;
            }
            rv_ws(c);
            if (*c->p != ':') {
                return -1;
            }
            c->p++;
            rv_ws(c);
            if (rv_value(c) != 0) {
                return -1;
            }
            rv_ws(c);
            if (*c->p == ',') {
                c->p++;
                continue;
            }
            break;
        }
        if (*c->p != '}') {
            return -1;
        }
        c->p++;
        return 0;
    }
    if (*c->p == '[') {
        c->p++;
        rv_ws(c);
        if (*c->p == ']') {
            c->p++;
            return 0;
        }
        while (1) {
            rv_ws(c);
            if (rv_value(c) != 0) {
                return -1;
            }
            rv_ws(c);
            if (*c->p == ',') {
                c->p++;
                continue;
            }
            break;
        }
        if (*c->p != ']') {
            return -1;
        }
        c->p++;
        return 0;
    }
    return -1;
}

static int ref_valid(const char *s)
{
    cur_t c = { .p = s };
    if (rv_value(&c) != 0) {
        return -1;
    }
    rv_ws(&c);
    return (*c.p == '\0') ? 0 : -1;
}

// strict top-level member split for a ref-valid object/array literal;
// returns member count (>=0), member start pointers via mptr[], -1 on reject
static int ref_split(const char *s, const char *mptr[], int mlen[], int mmax)
{
    cur_t c = { .p = s };
    char close;
    int nmem = 0;

    if (*c.p == '{') {
        close = '}';
    } else if (*c.p == '[') {
        close = ']';
    } else {
        return -1;
    }
    c.p++;
    rv_ws(&c);
    if (*c.p == close) {
        return 0;
    }
    while (1) {
        if (nmem >= mmax) {
            return -1;
        }
        const char *mstart = c.p;
        if (rv_value(&c) != 0) {
            return -1;
        }
        mptr[nmem] = mstart;
        mlen[nmem] = (int)(c.p - mstart);
        nmem++;
        rv_ws(&c);
        if (*c.p == ',') {
            c.p++;
            rv_ws(&c);
            continue;
        }
        break;
    }
    if (*c.p != close) {
        return -1;
    }
    c.p++;
    rv_ws(&c);
    if (*c.p != '\0') {
        return -1;
    }
    return nmem;
}

// ============================ helpers ======================================

static void print_finding(phase_stat_t *st, const char *phase, const char *cls,
        const char *input, const char *detail)
{
    if (st->printed < FIND_MAX_PRINT) {
        printf("FINDING %s %s input=[%s] %s\n", phase, cls, input, detail);
        st->printed++;
    }
}

static void report(const char *phase, phase_stat_t *st)
{
    printf("PHASE %-6s inputs=%d bug=%d permissive=%d cjmp=%d both_reject=%d"
            " unknown=%d\n", phase, st->inputs, st->bug, st->permissive,
            st->cjmp, st->both_reject, st->unknown);
}

// ============================ phase A: get_string diff =====================

static void phase_a(void)
{
    static const char alpha[] = { '"', '\\', 'a', 'n', 'b', 'f' };
    char padded[PAD_ZEROS + 16];
    char out[OUT_BUF_SIZE];
    char refout[OUT_BUF_SIZE];
    char in[16];
    int alen = COUNT(alpha);
    uint32_t total = 1;

    for (int l = 1; l <= 6; l++) {
        total *= (uint32_t)alen;
        for (uint32_t v = 0; v < total; v++) {
            uint32_t x = v;
            int li = 0;
            in[li++] = '"';
            for (int k = 0; k < l; k++) {
                in[li++] = alpha[x % alen];
                x /= alen;
            }
            in[li++] = '"';
            in[li] = '\0';

            int reflen = 0;
            int refok = ref_unescape(in, refout, &reflen) == 0;

            pad_input(in, padded, sizeof(padded));
            vsf_json_diff_jmp_armed = 1;
            c_outcome_t oc;
            int cret;
            if (setjmp(vsf_json_diff_jmp)) {
                oc = OC_JMP;
                cret = -1;
            } else {
                cret = vsf_json_get_string(padded, out, OUT_BUF_SIZE);
                oc = (cret < 0) ? OC_REJECT : OC_ACCEPT;
            }
            vsf_json_diff_jmp_armed = 0;

            st_a.inputs++;
            if ((oc == OC_ACCEPT) && refok) {
                int clen = cret - 1;
                out[clen < 0 ? 0 : clen] = '\0';
                if ((clen != reflen) || (0 != strcmp(out, refout))) {
                    st_a.bug++;
                    st_a.cls_content++;
                    print_finding(&st_a, "A", "D1-content", in, "content/len mismatch vs ref");
                }
            } else if ((oc == OC_ACCEPT) && !refok) {
                st_a.permissive++;
                print_finding(&st_a, "A", "D2-permissive", in, "ref rejects, C accepts");
            } else if (oc == OC_JMP) {
                st_a.cjmp++;
                print_finding(&st_a, "A", "D3-trunc-assert", in, "C asserts (unterminated string consumes past NUL)");
            } else if ((oc == OC_REJECT) && refok) {
                st_a.bug++;
                st_a.unknown++;
                print_finding(&st_a, "A", "D4-refaccept-creject", in, "ref accepts, C rejects");
            } else {
                st_a.both_reject++;
            }
        }
    }
}

// ============================ phase B: enumerate diff ======================

static void phase_b(void)
{
    static const char alpha[] = { '{', '}', '[', ']', ':', ',', '"', 'a' };
    char padded[PAD_ZEROS + 16];
    char in[16];
    const char *refm[8];
    int refmlen[8];
    const char *cptr[8];
    int alen = COUNT(alpha);
    uint32_t total = 1;

    // C vsf_json_enumerate_next NULL-derefs on ref-invalid inputs where the
    // walk ends at string end after a top-level close (e.g. "[[]"); probing
    // those would crash the harness, so C is only invoked on ref-valid
    // containers and the crash class is verified separately in probe_d8()
    for (int l = 1; l <= 6; l++) {
        total *= (uint32_t)alen;
        for (uint32_t v = 0; v < total; v++) {
            uint32_t x = v;
            int li = 0;
            for (int k = 0; k < l; k++) {
                in[li++] = alpha[x % alen];
                x /= alen;
            }
            in[li] = '\0';

            int refn = ref_split(in, refm, refmlen, COUNT(refm));
            st_b.inputs++;
            if (refn < 0) {
                st_b.both_reject++;
                continue;
            }

            pad_input(in, padded, sizeof(padded));
            vsf_json_diff_jmp_armed = 1;
            c_outcome_t oc = OC_ACCEPT;
            int cnum = 0;
            if (setjmp(vsf_json_diff_jmp)) {
                oc = OC_JMP;
            } else {
                vsf_json_enumerator_t e;
                if (VSF_JSON_TYPE_INVALID == vsf_json_enumerate_start(&e, padded)) {
                    oc = OC_REJECT;
                } else {
                    while ((cptr[cnum] = vsf_json_enumerate_next(&e)) != NULL) {
                        cnum++;
                        if (cnum >= COUNT(cptr)) {
                            break;
                        }
                    }
                }
            }
            vsf_json_diff_jmp_armed = 0;

            if (oc == OC_JMP) {
                st_b.cjmp++;
                print_finding(&st_b, "B", "D3-assert", in, "C asserts in enumerate");
            } else if (oc == OC_REJECT) {
                st_b.bug++;
                st_b.unknown++;
                print_finding(&st_b, "B", "D4-refaccept-creject", in, "ref-valid container, C enumerate rejects");
            } else if (cnum != refn) {
                st_b.bug++;
                st_b.cls_count++;
                print_finding(&st_b, "B", "D1-count", in, "member count mismatch vs ref");
            } else {
                for (int k = 0; k < refn; k++) {
                    int rlen = refmlen[k];
                    const char *cend = (k + 1 < cnum)
                            ? cptr[k + 1]
                            : (padded + strlen(in) - 1);   // exclude close bracket
                    int clen = (int)(cend - cptr[k]);
                    while ((clen > 0) && (cptr[k][clen - 1] == ' ')) {
                        clen--;
                    }
                    if ((clen != rlen) || (0 != strncmp(cptr[k], refm[k], rlen))) {
                        st_b.bug++;
                        st_b.cls_span++;
                        print_finding(&st_b, "B", "D1-span", in, "member span mismatch vs ref");
                        break;
                    }
                }
            }
        }
    }
}

// fork-isolated probe of the enumerate_next NULL-deref class
static void probe_d8(int *crashed, int *ok)
{
    // "{a:" is excluded: vsf_json_enumerate_next loops forever returning the
    // NUL position there (hang class), so the probe only uses crash cases
    static const char *cases[] = { "[[]", "[[a]", "[a," };
    for (int i = 0; i < (int)COUNT(cases); i++) {
        pid_t pid = fork();
        if (pid == 0) {
            char padded[PAD_ZEROS + 16];
            pad_input(cases[i], padded, sizeof(padded));
            vsf_json_enumerator_t e;
            vsf_json_enumerate_start(&e, padded);
            while (vsf_json_enumerate_next(&e) != NULL) {
            }
            _exit(0);
        }
        int wstatus = 0;
        waitpid(pid, &wstatus, 0);
        if (WIFSIGNALED(wstatus)) {
            (*crashed)++;
        } else {
            (*ok)++;
        }
    }
}

// ============================ phase C: generate round-trip + buffer full ===

static void phase_c(void)
{
    static const char alpha[] = { 'a', '"', '\\', '\n', '\b', '\f', '\t', '/' };
    char value[8];
    char ser[64];
    char cser[64];
    char cbuf[64];
    char reparsed[64];
    int reflen;
    int alen = COUNT(alpha);
    uint32_t total = 1;

    for (int l = 0; l <= 3; l++) {
        total *= (uint32_t)alen;
        for (uint32_t v = 0; v < total; v++) {
            uint32_t x = v;
            for (int k = 0; k < l; k++) {
                value[k] = alpha[x % alen];
                x /= alen;
            }
            value[l] = '\0';

            ref_escape(value, ser);
            ref_escape_c(value, cser);

            // full buffer: serialize then re-parse, must recover the value
            memset(cbuf, 0xCC, sizeof(cbuf));
            vsf_json_constructor_t c;
            vsf_mem_t mem = { .buffer = (uint8_t *)cbuf, .size = (uint32_t)sizeof(cbuf) };
            vsf_json_constructor_init(&c, &mem, vsf_json_constructor_buffer_write_str);
            int ret = vsf_json_set_string(&c, NULL, value);
            int serlen = (int)strlen(ser);
            if ((ret == 0) && (mem.size != (uint32_t)(sizeof(cbuf) - serlen))) {
                st_c.bug++;
                st_c.cls_size++;
                print_finding(&st_c, "C", "D5-size", value, "buffer accounting mismatch");
            }
            if (ret == 0) {
                if (0 != strcmp(cbuf, ser)) {
                    st_c.bug++;
                    st_c.cls_esc++;
                    print_finding(&st_c, "C", "D5-escape", value, "C serialization != ref serialization");
                }
                if ((ref_unescape(cbuf, reparsed, &reflen) != 0)
                        || ((int)strlen(reparsed) != l)
                        || (0 != memcmp(reparsed, value, l))) {
                    st_c.bug++;
                    st_c.cls_rt++;
                    print_finding(&st_c, "C", "D5-roundtrip", value, "generate->parse does not recover value");
                }
            } else {
                st_c.bug++;
                st_c.unknown++;
                print_finding(&st_c, "C", "D6-fullbuf-fail", value, "set_string failed with ample buffer");
            }

            // tight buffers 1..12: compare ret sign and prefix against ref
            for (int k = 1; k <= 12; k++) {
                char small[16];
                memset(small, 0, sizeof(small));
                vsf_mem_t smem = { .buffer = (uint8_t *)small, .size = (uint32_t)k };
                vsf_json_constructor_init(&c, &smem, vsf_json_constructor_buffer_write_str);
                int sret = vsf_json_set_string(&c, NULL, value);
                int want_prefix = ref_sink_prefix(cser, k);
                st_c.inputs++;
                if (sret < 0) {
                    int got = (int)strlen(small);
                    if (want_prefix < 0) {
                        st_c.bug++;
                        st_c.unknown++;
                        print_finding(&st_c, "C", "D7-tight-fail", value, "C fails where full ser fits");
                    } else if (got != want_prefix) {
                        st_c.bug++;
                        st_c.cls_pref++;
                        print_finding(&st_c, "C", "D7-prefix", value, "failed-write prefix mismatch");
                    } else if (0 != memcmp(small, cser, got)) {
                        st_c.bug++;
                        st_c.cls_pref++;
                        print_finding(&st_c, "C", "D7-prefix-bytes", value, "failed-write prefix bytes mismatch");
                    }
                } else {
                    if (want_prefix >= 0) {
                        st_c.bug++;
                        print_finding(&st_c, "C", "D7-tight-ok", value, "C succeeds where ref expects failure");
                    }
                }
            }
        }
    }
}

// ============================ phase D: number diff =========================

static void phase_d(void)
{
    static const char alpha[] = { '0', '1', '.', 'a' };
    char in[8];
    int alen = COUNT(alpha);
    uint32_t total = 1;

    for (int l = 1; l <= 4; l++) {
        total *= (uint32_t)alen;
        for (uint32_t v = 0; v < total; v++) {
            uint32_t x = v;
            for (int k = 0; k < l; k++) {
                in[k] = alpha[x % alen];
                x /= alen;
            }
            in[l] = '\0';

            double refv = 0.0;
            int refok = ref_number(in, &refv) == 0;

            double cv = -1.0;
            vsf_json_diff_jmp_armed = 1;
            c_outcome_t oc;
            if (setjmp(vsf_json_diff_jmp)) {
                oc = OC_JMP;
            } else {
                int cret = vsf_json_get_number(in, &cv);
                oc = (cret < 0) ? OC_REJECT : OC_ACCEPT;
            }
            vsf_json_diff_jmp_armed = 0;

            st_d.inputs++;
            if (oc == OC_JMP) {
                st_d.cjmp++;
            } else if (refok && (oc == OC_REJECT)) {
                st_d.bug++;
                st_d.unknown++;
                print_finding(&st_d, "D", "D4-refaccept-creject", in, "ref-valid number, C rejects");
            } else if (refok) {
                if (cv != refv) {
                    st_d.bug++;
                    st_d.cls_num++;
                    print_finding(&st_d, "D", "D1-value", in, "number value mismatch vs ref");
                }
            } else if (oc == OC_ACCEPT) {
                st_d.permissive++;
            } else {
                st_d.both_reject++;
            }
        }
    }
}

// ============================ random phase =================================

static void phase_rand(void)
{
    static const char alpha[] = { '{', '}', '[', ']', ':', ',', '"', '\\',
            'a', 'n', 'b', 'f', '0', '1', '.' };
    char padded[PAD_ZEROS + 16];
    char in[RANDOM_LMAX + 2];
    char out[OUT_BUF_SIZE];
    char refout[OUT_BUF_SIZE];
    int alen = COUNT(alpha);

    for (int i = 0; i < RANDOM_COUNT; i++) {
        int l = 1 + (int)(rng_next() % RANDOM_LMAX);
        for (int k = 0; k < l; k++) {
            in[k] = alpha[rng_next() % alen];
        }
        in[l] = '\0';

        int refok = -1;
        int reflen = 0;
        if (in[0] == '"') {
            refok = ref_unescape(in, refout, &reflen);
        }

        pad_input(in, padded, sizeof(padded));
        vsf_json_diff_jmp_armed = 1;
        c_outcome_t oc;
        int cret;
        if (setjmp(vsf_json_diff_jmp)) {
            oc = OC_JMP;
            cret = -1;
        } else {
            cret = vsf_json_get_string(padded, out, OUT_BUF_SIZE);
            oc = (cret < 0) ? OC_REJECT : OC_ACCEPT;
        }
        vsf_json_diff_jmp_armed = 0;

        st_rand.inputs++;
        if (oc == OC_JMP) {
            st_rand.cjmp++;
        } else if (refok >= 0) {
            if ((oc == OC_ACCEPT) && (refok == 0)) {
                int clen = cret - 1;
                out[clen < 0 ? 0 : clen] = '\0';
                if ((clen != reflen) || (0 != strcmp(out, refout))) {
                    st_rand.bug++;
                    print_finding(&st_rand, "R", "D1-content", in, "string content mismatch vs ref");
                }
            } else if ((oc == OC_ACCEPT) && (refok != 0)) {
                st_rand.permissive++;
            } else if ((oc == OC_REJECT) && (refok == 0)) {
                st_rand.bug++;
                st_rand.unknown++;
                print_finding(&st_rand, "R", "D4-refaccept-creject", in, "ref accepts, C rejects");
            } else {
                st_rand.both_reject++;
            }
        }
    }
}

// ============================ ASan targeted cases ==========================

typedef struct cb_len_rec_t {
    int calls;
    int last_len;
    int max_len;
    int oob_len;
    int read_bytes;
    volatile unsigned char acc;
} cb_len_rec_t;

static int cb_record_len(void *param, char *str, int len)
{
    cb_len_rec_t *rec = (cb_len_rec_t *)param;
    rec->calls++;
    rec->last_len = len;
    if (len > rec->max_len) {
        rec->max_len = len;
    }
    if ((len < 0) || (len >= 64)) {
        rec->oob_len = 1;
    }
    if (rec->read_bytes && (len > 0)) {
        for (int i = 0; i < len; i++) {
            rec->acc ^= (unsigned char)str[i];
        }
    }
    return len;
}

static int check_numfmt_public_cb(int read_bytes)
{
    static const double normal_vals[] = { 0.0, 1.5, -42.25 };
    static const double huge_vals[] = { 1e100, -1e100, 1e300 };
    int fail = 0;

    for (int i = 0; i < (int)COUNT(normal_vals); i++) {
        cb_len_rec_t rec = { .read_bytes = read_bytes };
        vsf_json_constructor_t dc;
        vsf_json_constructor_init(&dc, &rec, cb_record_len);
        int ret = vsf_json_set_double(&dc, NULL, normal_vals[i]);
        if ((ret != 0) || !dc.result || (rec.calls != 1) || rec.oob_len || (rec.last_len <= 0)) {
            printf("NUMFMT_NORMAL_FAIL idx=%d ret=%d result=%d calls=%d last_len=%d oob=%d\n",
                    i, ret, dc.result ? 1 : 0, rec.calls, rec.last_len, rec.oob_len);
            fail = 1;
        }
    }

    for (int i = 0; i < (int)COUNT(huge_vals); i++) {
        cb_len_rec_t rec = { .read_bytes = read_bytes };
        vsf_json_constructor_t dc;
        vsf_json_constructor_init(&dc, &rec, cb_record_len);
        int ret = vsf_json_set_double(&dc, NULL, huge_vals[i]);
        printf("ASAN_SET_DOUBLE idx=%d ret=%d result=%d calls=%d last_len=%d oob=%d\n",
                i, ret, dc.result ? 1 : 0, rec.calls, rec.last_len, rec.oob_len);
        if ((ret >= 0) || dc.result || (rec.calls != 0) || rec.oob_len) {
            fail = 1;
        }
    }

    {
        cb_len_rec_t rec = { .read_bytes = read_bytes };
        vsf_json_constructor_t ic;
        vsf_json_constructor_init(&ic, &rec, cb_record_len);
        int ret = vsf_json_set_integer(&ic, NULL, -2147483647 - 1);
        if ((ret != 0) || !ic.result || (rec.calls != 1) || rec.oob_len || (rec.last_len <= 0)) {
            printf("NUMFMT_INT_FAIL ret=%d result=%d calls=%d last_len=%d oob=%d\n",
                    ret, ic.result ? 1 : 0, rec.calls, rec.last_len, rec.oob_len);
            fail = 1;
        }
    }

    return fail;
}

static int phase_asan(int first_only)
{
    int numfmt_fail = check_numfmt_public_cb(1);
    if (first_only) {
        printf("ASAN_SET_DOUBLE_VERDICT %s\n", numfmt_fail ? "FAIL" : "PASS");
        return numfmt_fail ? 1 : 0;
    }

    // exact-size allocations: any read past the NUL is a heap-buffer-overflow
    char *in1 = (char *)malloc(3);      // "\"a": unterminated string
    in1[0] = '"'; in1[1] = 'a'; in1[2] = '\0';
    char out[16];
    vsf_json_get_string(in1, out, sizeof(out));
    free(in1);

    char *in2 = (char *)malloc(6);      // "\"a\\\"b\"": escaped quote truncation
    memcpy(in2, "\"a\\\"b\"", 6);
    int r = vsf_json_get_string(in2, out, sizeof(out));
    printf("ASAN_CASE2 ret=%d content=[%s]\n", r, out);
    free(in2);

    printf("ASAN_PASS no sanitizer report\n");
    return numfmt_fail ? 1 : 0;
}


// ============================ debug mode ===================================

static void dbg_show(const char *in)
{
    char padded[PAD_ZEROS + 16];
    char out[64];
    char refout[64];
    const char *refm[8];
    const char *cptr[8];
    int reflen = 0;

    pad_input(in, padded, sizeof(padded));

    int refok = ref_unescape(in, refout, &reflen);
    vsf_json_diff_jmp_armed = 1;
    int cret;
    if (setjmp(vsf_json_diff_jmp)) {
        cret = -100;
    } else {
        cret = vsf_json_get_string(padded, out, 64);
    }
    vsf_json_diff_jmp_armed = 0;
    printf("DBG_STR in=[%s] ref=%d/%d=[%s] C=%d out=[%s]\n", in,
            refok, reflen, (refok == 0) ? refout : "-",
            cret, (cret > 0) ? out : "-");

    int refmlen[8];
    int refn = ref_split(in, refm, refmlen, 8);
    int cnum = 0;
    vsf_json_diff_jmp_armed = 1;
    if (setjmp(vsf_json_diff_jmp)) {
        printf("DBG_ENUM in=[%s] C=JMP\n", in);
    } else {
        vsf_json_enumerator_t e;
        if (VSF_JSON_TYPE_INVALID != vsf_json_enumerate_start(&e, padded)) {
            while ((cnum < 8) && ((cptr[cnum] = vsf_json_enumerate_next(&e)) != NULL)) {
                cnum++;
            }
        }
        printf("DBG_ENUM in=[%s] refn=%d", in, refn);
        for (int k = 0; k < refn; k++) {
            printf(" ref%d=[%.*s]", k, refmlen[k], refm[k]);
        }
        printf(" | C=%d", cnum);
        for (int k = 0; k < cnum; k++) {
            int end = (k + 1 < cnum) ? (int)(cptr[k + 1] - cptr[k])
                    : (int)(padded + strlen(in) - 1 - cptr[k]);
            printf(" c%d=[%.*s]", k, end, cptr[k]);
        }
        printf("\n");
    }
    vsf_json_diff_jmp_armed = 0;
}

static void dbg_mode(void)
{
    static const char *cases[] = {
        "[]", "[a,a]", "[{},{}]", "{a:1}", "{\"a\":1,\"b\":2}",
        "{{}}", "{\"\":[]}", "[1,2]", "{\":a\":1}",
        "[[]]", "[\"\"]",
        "\"a", "\"a\"", "\"a\\\"b\"", "\"\\\"",
        "[[]", "[[a]",
    };
    for (int i = 0; i < (int)COUNT(cases); i++) {
        dbg_show(cases[i]);
    }
}

// ============================ main =========================================

int main(int argc, char *argv[])
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if ((argc > 1) && (0 == strcmp(argv[1], "asan"))) {
        return phase_asan(0);
    }
    if ((argc > 1) && (0 == strcmp(argv[1], "asan2"))) {
        return phase_asan(1);
    }
    if ((argc > 1) && (0 == strcmp(argv[1], "dbg"))) {
        dbg_mode();
        return 0;
    }

    phase_a();
    phase_b();
    phase_c();
    phase_d();
    phase_rand();

    report("A-str", &st_a);
    report("B-enum", &st_b);
    report("C-gen", &st_c);
    report("D-num", &st_d);
    report("R-rand", &st_rand);

    int d8_crashed = 0, d8_ok = 0;
    probe_d8(&d8_crashed, &d8_ok);
    printf("PROBE D8-crash cases=3 crashed=%d survived=%d\n", d8_crashed, d8_ok);
    if (d8_crashed > 0) {
        printf("FINDING D8-enumerate-null input=[[[] min=[[]] *cur after skip_space NULL vsf_json.c:147-148\n");
    }

    int numfmt_fail = check_numfmt_public_cb(0);
    printf("PROBE numfmt_public_cb %s\n", numfmt_fail ? "FAIL" : "PASS");

    int unknown = st_a.unknown + st_b.unknown + st_c.unknown + st_d.unknown
            + st_rand.unknown;
    printf("CLASSES A-content=%d B-count=%d B-span=%d C-esc=%d C-rt=%d C-size=%d C-pref=%d D-num=%d\n",
            st_a.cls_content, st_b.cls_count, st_b.cls_span, st_c.cls_esc,
            st_c.cls_rt, st_c.cls_size, st_c.cls_pref, st_d.cls_num);
    printf("SUMMARY known_classes_found=%s unknown=%d\n",
            ((st_a.bug > 0) || (st_c.bug > 0)) ? "yes" : "no", unknown);
    printf("JSON_DIFF_DONE\n");
    int bugs = st_a.bug + st_b.bug + st_c.bug + st_d.bug + st_rand.bug;
    int fail = (unknown > 0) || (bugs > 0) || (d8_crashed > 0) || (numfmt_fail > 0);
    printf("VERDICT %s\n", fail ? "FAIL" : "PASS");
    return fail ? 1 : 0;
}
