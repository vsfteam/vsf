#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "vsf_glibc_api.h"

#define MAX_HEAP_BLOCKS         64
#define MAX_MOCK_FDS            32
#define MOCK_FILE_CAP           512

int vsf_u_errno = 0;

static int g_fails = 0;
static int g_assert_hits = 0;
static vsf_linux_process_t g_cur_proc;

void vsf_test_assert_fail(const char *expr, const char *file, int line)
{
    g_assert_hits++;
    printf("ASSERT_HIT [%s:%d]: %s\n", file, line, expr);
}

static void check(const char *tag, bool cond)
{
    if (!cond) {
        printf("FAIL [%s]\n", tag);
        g_fails++;
    }
}

typedef struct {
    bool in_use;
    void *ptr;
    size_t alloc_size;
} heap_blk_t;

static heap_blk_t g_heap[MAX_HEAP_BLOCKS];
static int g_heap_live = 0;
static bool g_inject_oom = false;

static size_t round_up_64(size_t sz)
{
    if (sz == 0) {
        return 64;
    }
    return ((sz + 63u) / 64u) * 64u;
}

uint32_t vsf_protect_sched(void) { return 0; }
void vsf_unprotect_sched(uint32_t orig) { (void)orig; }

vsf_linux_process_t *vsf_linux_get_cur_process(void) { return &g_cur_proc; }
vsf_linux_process_t *vsf_linux_get_real_process(vsf_linux_process_t *p) { return p ? p : &g_cur_proc; }
bool vsf_linux_is_inited(void) { return true; }
void vsf_linux_exit_process(int status, bool force) { (void)status; (void)force; abort(); }
vsf_linux_process_t *vsf_linux_create_process(int s, int h, int pr) { (void)s; (void)h; (void)pr; return NULL; }
void vsf_linux_delete_process(vsf_linux_process_t *p) { (void)p; }
void vsf_linux_start_process(vsf_linux_process_t *p) { (void)p; }
void __vsf_linux_process_parse_arg(vsf_linux_process_t *p, char *cmd, char *const argv[]) { (void)p; (void)cmd; (void)argv; }
int vsf_linux_generate_path(char *out, int len, char *dir, char *in) { (void)out; (void)len; (void)dir; (void)in; return -1; }
uint64_t vsf_systimer_get_tick(void) { return 123456789ULL; }
uint64_t bswap_64(uint64_t v) { return __builtin_bswap64(v); }
void vk_file_rename(vk_file_t *o, const char *op, vk_file_t *n, const char *np) { (void)o; (void)op; (void)n; (void)np; }
intptr_t vsf_eda_get_return_value(void) { return 0; }
int __vsf_linux_get_exe(char *p, int l, char *c, void (**e)(void), bool u) { (void)p; (void)l; (void)c; (void)e; (void)u; return -1; }
int __vsf_linux_fd_create_ex(vsf_linux_process_t *p, vsf_linux_fd_t **s, const vsf_linux_fd_op_t *op, int d, vsf_linux_fd_priv_t *pr) { (void)p; (void)s; (void)op; (void)d; (void)pr; return -1; }
int __vsf_linux_fs_rename(const char *o, const char *n) { (void)o; (void)n; return -1; }
vk_file_t *__vsf_linux_get_fs_ex(vsf_linux_process_t *p, int fd) { (void)p; (void)fd; return NULL; }

void *vsf_linux_process_heap_malloc(vsf_linux_process_t *p, size_t size)
{
    (void)p;
    if (g_inject_oom) {
        g_inject_oom = false;
        return NULL;
    }
    size_t actual = round_up_64(size);
    for (int i = 0; i < MAX_HEAP_BLOCKS; i++) {
        if (!g_heap[i].in_use) {
            void *mem = calloc(1, actual);
            if (mem == NULL) {
                return NULL;
            }
            g_heap[i].in_use = true;
            g_heap[i].ptr = mem;
            g_heap[i].alloc_size = actual;
            g_heap_live++;
            return mem;
        }
    }
    return NULL;
}

void vsf_linux_process_heap_free(vsf_linux_process_t *p, void *ptr)
{
    (void)p;
    if (ptr == NULL) {
        return;
    }
    for (int i = 0; i < MAX_HEAP_BLOCKS; i++) {
        if (g_heap[i].in_use && g_heap[i].ptr == ptr) {
            free(g_heap[i].ptr);
            g_heap[i].ptr = NULL;
            g_heap[i].in_use = false;
            g_heap[i].alloc_size = 0;
            g_heap_live--;
            return;
        }
    }
    check("heap_free_unknown_ptr", false);
}

size_t vsf_linux_process_heap_size(vsf_linux_process_t *p, void *ptr)
{
    (void)p;
    for (int i = 0; i < MAX_HEAP_BLOCKS; i++) {
        if (g_heap[i].in_use && g_heap[i].ptr == ptr) {
            return g_heap[i].alloc_size;
        }
    }
    return 0;
}

void *vsf_u_memalign(size_t alignment, size_t size)
{
    (void)alignment;
    return vsf_u_malloc(size);
}

typedef struct {
    bool in_use;
    vsf_linux_fd_t sfd;
    vsf_linux_fd_priv_t priv;
    uint8_t data[MOCK_FILE_CAP];
    size_t len;
    size_t pos;
    int flags;
} mock_fd_t;

static mock_fd_t g_mfds[MAX_MOCK_FDS];
static int g_open_mfd_count = 0;

static int mock_fd_eof(vsf_linux_fd_t *sfd)
{
    mock_fd_t *mf = &g_mfds[sfd->fd];
    return mf->pos >= mf->len ? 1 : 0;
}

static const vsf_linux_fd_op_t g_mock_fd_op = {
    .fn_eof = mock_fd_eof,
};

vsf_linux_fd_t *vsf_linux_fd_get(int fd)
{
    if (fd < 0 || fd >= MAX_MOCK_FDS || !g_mfds[fd].in_use) {
        return NULL;
    }
    return &g_mfds[fd].sfd;
}

int vsf_u_open(const char *path, int flags, ...)
{
    (void)path;
    for (int i = 3; i < MAX_MOCK_FDS; i++) {
        if (!g_mfds[i].in_use) {
            memset(&g_mfds[i], 0, sizeof(g_mfds[i]));
            g_mfds[i].in_use = true;
            g_mfds[i].sfd.fd = i;
            g_mfds[i].sfd.op = &g_mock_fd_op;
            g_mfds[i].sfd.priv = &g_mfds[i].priv;
            g_mfds[i].sfd.unget_buff = EOF;
            g_mfds[i].flags = flags;
            g_open_mfd_count++;
            return i;
        }
    }
    return -1;
}

int vsf_u_close(int fd)
{
    if (fd < 0 || fd >= MAX_MOCK_FDS || !g_mfds[fd].in_use) {
        return -1;
    }
    g_mfds[fd].in_use = false;
    g_mfds[fd].sfd.fd = -1;
    g_open_mfd_count--;
    return 0;
}

intptr_t vsf_u_read(int fd, void *buf, size_t count)
{
    if (fd < 0 || fd >= MAX_MOCK_FDS || !g_mfds[fd].in_use) {
        return -1;
    }
    mock_fd_t *mf = &g_mfds[fd];
    if (mf->pos >= mf->len) {
        return 0;
    }
    size_t avail = mf->len - mf->pos;
    size_t n = count < avail ? count : avail;
    memcpy(buf, mf->data + mf->pos, n);
    mf->pos += n;
    return (intptr_t)n;
}

intptr_t vsf_u_write(int fd, const void *buf, size_t count)
{
    if (fd < 0 || fd >= MAX_MOCK_FDS || !g_mfds[fd].in_use) {
        return -1;
    }
    mock_fd_t *mf = &g_mfds[fd];
    if (mf->pos >= MOCK_FILE_CAP) {
        return 0;
    }
    size_t avail = MOCK_FILE_CAP - mf->pos;
    size_t n = count < avail ? count : avail;
    memcpy(mf->data + mf->pos, buf, n);
    mf->pos += n;
    if (mf->pos > mf->len) {
        mf->len = mf->pos;
    }
    return (intptr_t)n;
}

int64_t vsf_u_lseek64(int fd, int64_t offset, int whence)
{
    if (fd < 0 || fd >= MAX_MOCK_FDS || !g_mfds[fd].in_use) {
        return -1;
    }
    mock_fd_t *mf = &g_mfds[fd];
    int64_t base = 0;
    if (whence == SEEK_SET) {
        base = 0;
    } else if (whence == SEEK_CUR) {
        base = (int64_t)mf->pos;
    } else if (whence == SEEK_END) {
        base = (int64_t)mf->len;
    } else {
        return -1;
    }
    int64_t target = base + offset;
    if (target < 0 || target > (int64_t)MOCK_FILE_CAP) {
        return -1;
    }
    mf->pos = (size_t)target;
    return target;
}

int64_t vsf_u_lseek(int fd, int64_t offset, int whence)
{
    return vsf_u_lseek64(fd, offset, whence);
}

int vsf_u_isatty(int fd) { (void)fd; return 0; }
int vsf_u_pipe(int fds[2]) { (void)fds; return -1; }
int vsf_u_mkdir(const char *p, int m) { (void)p; (void)m; return -1; }
int vsf_u_unlink(const char *p) { (void)p; return -1; }
int vsf_u_rmdir(const char *p) { (void)p; return -1; }
int vsf_u_waitpid(int pid, int *s, int o) { (void)pid; (void)s; (void)o; return -1; }
int vsf_u_posix_spawn(int *pid, const char *p, void *fa, void *ap, char *const av[], char *const ev[])
{
    (void)pid; (void)p; (void)fa; (void)ap; (void)av; (void)ev;
    return -1;
}
int vsf_u_vsnprintf(char *str, size_t size, const char *format, va_list ap)
{
    return vsnprintf(str, size, format, ap);
}

static void test_realloc_and_usable_size(void)
{
    memset(&g_cur_proc, 0, sizeof(g_cur_proc));
    check("usable_null", vsf_u_malloc_usable_size(NULL) == 0);

    uint8_t *p = (uint8_t *)vsf_u_malloc(10);
    check("malloc_10", p != NULL);
    size_t usable = vsf_u_malloc_usable_size(p);
    check("usable_gt_req", usable > 10);
    check("heap_mon_alloc", g_cur_proc.heap_monitor.balance == 1 && g_cur_proc.heap_monitor.usage == 10);

    for (size_t i = 0; i < usable; i++) {
        p[i] = (uint8_t)(0xA0u + (i & 0x3Fu));
    }

    uint8_t *p2 = (uint8_t *)vsf_u_realloc(p, usable + 64);
    check("realloc_grow_move", p2 != NULL);
    bool slack_ok = true;
    for (size_t i = 0; i < usable; i++) {
        if (p2[i] != (uint8_t)(0xA0u + (i & 0x3Fu))) {
            slack_ok = false;
            break;
        }
    }
    check("realloc_preserves_usable_slack", slack_ok);
    check("heap_mon_after_move", g_cur_proc.heap_monitor.balance == 1 && g_cur_proc.heap_monitor.usage == usable + 64);

    uint8_t *p3 = (uint8_t *)vsf_u_realloc(p2, 16);
    check("realloc_shrink_inplace", p3 == p2);
    check("heap_mon_after_shrink", g_cur_proc.heap_monitor.balance == 1 && g_cur_proc.heap_monitor.usage == 16);

    g_inject_oom = true;
    void *oom_res = vsf_u_realloc(p3, 1024);
    check("realloc_oom_returns_null", oom_res == NULL);
    check("realloc_oom_preserves_old", g_heap_live == 1 && g_cur_proc.heap_monitor.balance == 1);
    vsf_u_free(p3);

    void *z = vsf_u_realloc(NULL, 32);
    check("realloc_null_alloc", z != NULL && g_heap_live == 1);
    check("realloc_zero_free", vsf_u_realloc(z, 0) == NULL && g_heap_live == 0);
    check("heap_clean", g_cur_proc.heap_monitor.balance == 0 && g_cur_proc.heap_monitor.usage == 0);
}

static void test_strtol_strtod_diff(void)
{
    const char *pos_cases[] = { "0", "42", "   12345abc", "0x1aF", "0777", "+999", "9223372036854775807" };
    for (size_t i = 0; i < sizeof(pos_cases) / sizeof(pos_cases[0]); i++) {
        char *e_ref = NULL, *e_vsf = NULL;
        errno = 0;
        long r_ref = strtol(pos_cases[i], &e_ref, 0);
        vsf_u_errno = 0;
        long r_vsf = vsf_u_strtol(pos_cases[i], &e_vsf, 0);
        check("strtol_pos_val", r_vsf == r_ref);
        check("strtol_pos_endptr", (e_vsf - pos_cases[i]) == (e_ref - pos_cases[i]));
    }

    const char *ovf_str = "9223372036854775808";
    char *e_ref = NULL, *e_vsf = NULL;
    errno = 0;
    long r_ref = strtol(ovf_str, &e_ref, 10);
    int err_ref = errno;
    vsf_u_errno = 0;
    long r_vsf = vsf_u_strtol(ovf_str, &e_vsf, 10);
    check("strtol_ovf_ref", r_ref == LONG_MAX && err_ref == ERANGE && *e_ref == '\0');
    check("strtol_ovf_fixed", r_vsf == LONG_MAX && vsf_u_errno == ERANGE && *e_vsf == '\0');

    vsf_u_errno = 0;
    long r_min = vsf_u_strtol("-9223372036854775808", &e_vsf, 10);
    check("strtol_long_min_fixed", r_min == LONG_MIN && vsf_u_errno == 0 && *e_vsf == '\0');

    const char *uovf_str = "18446744073709551616";
    vsf_u_errno = 0;
    unsigned long long u_vsf = vsf_u_strtoull(uovf_str, &e_vsf, 10);
    check("strtoull_ovf_fixed", u_vsf == ULLONG_MAX && vsf_u_errno == ERANGE && *e_vsf == '\0');

    const char *dbl_cases[] = { "0", "3.14159", "-42.5", "1.5e2", "2.5e-2", "100E+3" };
    for (size_t i = 0; i < sizeof(dbl_cases) / sizeof(dbl_cases[0]); i++) {
        char *de_ref = NULL, *de_vsf = NULL;
        double d_ref = strtod(dbl_cases[i], &de_ref);
        double d_vsf = vsf_u_strtod(dbl_cases[i], &de_vsf);
        check("strtod_val", fabs(d_vsf - d_ref) <= 1e-12 * (1.0 + fabs(d_ref)));
        check("strtod_endptr", (de_vsf - dbl_cases[i]) == (de_ref - dbl_cases[i]));
    }

    const char *dot_str = ".5";
    vsf_u_errno = 0;
    double d_dot = vsf_u_strtod(dot_str, &e_vsf);
    check("strtod_leading_dot_fixed", fabs(d_dot - 0.5) <= 1e-12 && vsf_u_errno == 0 && *e_vsf == '\0');

    const char *exp_str = "1e+x";
    char *exp_ref = NULL, *exp_vsf = NULL;
    double d_exp_ref = strtod(exp_str, &exp_ref);
    double d_exp_vsf = vsf_u_strtod(exp_str, &exp_vsf);
    check("strtod_bad_exp_ref", d_exp_ref == 1.0 && *exp_ref == 'e');
    check("strtod_bad_exp_fixed", d_exp_vsf == 1.0 && *exp_vsf == 'e');

    const char *long_frac = "0.00000000000000000001";
    double lf_ref = strtod(long_frac, NULL);
    double lf_vsf = vsf_u_strtod(long_frac, NULL);
    check("strtod_long_frac_fixed", fabs(lf_vsf - lf_ref) <= 1e-30);

    vsf_u_errno = 0;
    e_vsf = NULL;
    double d_scaled = vsf_u_strtod("0.1e309", &e_vsf);
    check("strtod_0p1e309_no_erange", vsf_u_errno == 0 && isfinite(d_scaled) && fabs(d_scaled - 1e308) <= 1e296 && *e_vsf == '\0');

    vsf_u_errno = 0;
    e_vsf = NULL;
    double d_ovf = vsf_u_strtod("1e309", &e_vsf);
    check("strtod_1e309_erange", vsf_u_errno == ERANGE && isinf(d_ovf) && *e_vsf == '\0');

    vsf_u_errno = 0;
    e_vsf = NULL;
    double d_zero_bigexp = vsf_u_strtod("0.0e999", &e_vsf);
    check("strtod_0e999_no_erange", vsf_u_errno == 0 && d_zero_bigexp == 0.0 && *e_vsf == '\0');

    vsf_u_errno = 0;
    e_vsf = NULL;
    double d_uf = vsf_u_strtod("1e-400", &e_vsf);
    check("strtod_1e_neg400_erange", vsf_u_errno == ERANGE && d_uf == 0.0 && *e_vsf == '\0');
}

static void test_stdio_lifecycle_and_defects(void)
{
    vsf_u_FILE *f = vsf_u_fopen("/tmp/test.txt", "w+");
    check("fopen_ok", f != NULL);
    const char *content = "ABCDEF\n12345\n";
    size_t wlen = strlen(content);
    check("fwrite_ok", vsf_u_fwrite(content, 1, wlen, f) == wlen);
    vsf_u_rewind(f);
    check("ftell_after_rewind", vsf_u_ftell(f) == 0);

    check("fgetc_0", vsf_u_fgetc(f) == 'A');
    check("ungetc_ok", vsf_u_ungetc('Z', f) == 'Z');
    check("ungetc_second_fails", vsf_u_ungetc('Y', f) == EOF);

    long tell_with_unget = vsf_u_ftell(f);
    check("ftell_accounts_for_unget", tell_with_unget == 0);

    check("fseek_set_0", vsf_u_fseek(f, 0, SEEK_SET) == 0);
    int ch_after_seek = vsf_u_fgetc(f);
    check("fseek_clears_unget", ch_after_seek == 'A');

    int bad_seek_ret = vsf_u_fseek(f, -100, SEEK_SET);
    check("fseek_propagates_lseek_err", bad_seek_ret == -1);

    vsf_u_rewind(f);
    check("ungetc_before_fgets", vsf_u_ungetc('X', f) == 'X');
    char line[32] = { 0 };
    char *ls = vsf_u_fgets(line, sizeof(line), f);
    check("fgets_reads_unget", ls != NULL && strcmp(line, "XABCDEF\n") == 0);

    check("fclose_ok", vsf_u_fclose(f) == 0);
    check("fclose_null", vsf_u_fclose(NULL) == -1);
    check("mfd_clean", g_open_mfd_count == 0);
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

static void test_randomized_diff(void)
{
    uint32_t rng = 0xCAFEBABEu;
    uint8_t *blk = NULL;
    uint8_t ref_data[512];
    size_t ref_len = 0;
    size_t ref_usable = 0;

    for (int step = 0; step < 2000; step++) {
        uint32_t op = xorshift32(&rng) % 4u;
        if (op == 0 && blk == NULL) {
            size_t req = (size_t)((xorshift32(&rng) % 120u) + 1u);
            blk = (uint8_t *)vsf_u_malloc(req);
            check("fuzz_malloc", blk != NULL);
            ref_len = req;
            ref_usable = vsf_u_malloc_usable_size(blk);
            check("fuzz_usable_ge_req", ref_usable >= req);
            for (size_t i = 0; i < ref_usable; i++) {
                uint8_t b = (uint8_t)((step + i) & 0xFFu);
                blk[i] = b;
                ref_data[i] = b;
            }
        } else if (op == 1 && blk != NULL) {
            size_t new_req = (size_t)((xorshift32(&rng) % 240u) + 1u);
            uint8_t *nb = (uint8_t *)vsf_u_realloc(blk, new_req);
            check("fuzz_realloc", nb != NULL);
            size_t check_len = new_req < ref_usable ? new_req : ref_usable;
            if (new_req <= ref_usable) {
                check_len = new_req < ref_len ? new_req : ref_len;
            }
            check("fuzz_realloc_data", memcmp(nb, ref_data, check_len) == 0);
            blk = nb;
            ref_len = new_req;
            ref_usable = vsf_u_malloc_usable_size(blk);
            for (size_t i = check_len; i < ref_usable; i++) {
                uint8_t b = (uint8_t)((step * 7 + i) & 0xFFu);
                blk[i] = b;
                ref_data[i] = b;
            }
        } else if (op == 2 && blk != NULL) {
            check("fuzz_heap_mon_usage", g_cur_proc.heap_monitor.usage == ref_len && g_cur_proc.heap_monitor.balance == 1);
        } else if (op == 3 && blk != NULL) {
            vsf_u_free(blk);
            blk = NULL;
            ref_len = 0;
            ref_usable = 0;
            check("fuzz_free_clean", g_heap_live == 0 && g_cur_proc.heap_monitor.balance == 0 && g_cur_proc.heap_monitor.usage == 0);
        }
    }
    if (blk != NULL) {
        vsf_u_free(blk);
    }
    check("fuzz_final_clean", g_heap_live == 0 && g_cur_proc.heap_monitor.balance == 0 && g_cur_proc.heap_monitor.usage == 0);
}

int main(void)
{
    test_realloc_and_usable_size();
    test_strtol_strtod_diff();
    test_stdio_lifecycle_and_defects();
    test_randomized_diff();

    if (g_fails != 0 || g_assert_hits != 0) {
        printf("STDLIB_DIFF FAILED: fails=%d assert_hits=%d\n", g_fails, g_assert_hits);
        return 1;
    }
    printf("STDLIB_DIFF PASS (0 failures, 10 defect fixes verified)\n");
    return 0;
}
