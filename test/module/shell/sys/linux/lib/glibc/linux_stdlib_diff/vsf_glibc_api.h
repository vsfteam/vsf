#ifndef __VSF_GLIBC_API_H__
#define __VSF_GLIBC_API_H__

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdarg.h>

typedef struct vsf_u_FILE vsf_u_FILE;

typedef struct vsf_dlist_node_t {
    struct vsf_dlist_node_t *next;
    struct vsf_dlist_node_t *prev;
} vsf_dlist_node_t;

typedef struct vsf_dlist_t {
    vsf_dlist_node_t *head;
    vsf_dlist_node_t *tail;
} vsf_dlist_t;

typedef struct vsf_linux_process_ctx_t {
    void (*entry)(void);
} vsf_linux_process_ctx_t;

typedef struct vsf_linux_process_t {
    struct {
        vsf_dlist_t list;
        size_t usage;
        size_t max_usage;
        int balance;
    } heap_monitor;
    void (*fn_atexit[8])(void);
    int fn_atexit_num;
    struct vsf_linux_process_t *shell_process;
    vsf_linux_process_ctx_t ctx;
} vsf_linux_process_t;

typedef struct vsf_linux_fd_t vsf_linux_fd_t;
typedef struct vsf_linux_fd_op_t {
    int (*fn_eof)(vsf_linux_fd_t *sfd);
} vsf_linux_fd_op_t;
typedef struct vsf_linux_fd_priv_t {
    int flags;
} vsf_linux_fd_priv_t;
struct vsf_linux_fd_t {
    int fd;
    const vsf_linux_fd_op_t *op;
    vsf_linux_fd_priv_t *priv;
    int unget_buff;
    struct {
        int pid;
    } binding;
};

typedef struct vk_file_t {
    int attr;
} vk_file_t;

extern int vsf_u_errno;

extern void *vsf_u_malloc(size_t size);
extern void *vsf_u_realloc(void *p, size_t size);
extern void *vsf_u_calloc(size_t n, size_t size);
extern void vsf_u_free(void *p);
extern size_t vsf_u_malloc_usable_size(void *p);

extern long vsf_u_strtol(const char *str, char **endptr, int base);
extern long long vsf_u_strtoll(const char *str, char **endptr, int base);
extern unsigned long vsf_u_strtoul(const char *str, char **endptr, int base);
extern unsigned long long vsf_u_strtoull(const char *str, char **endptr, int base);
extern double vsf_u_strtod(const char *str, char **endptr);

extern vsf_u_FILE *vsf_u_fopen(const char *filename, const char *mode);
extern int vsf_u_fclose(vsf_u_FILE *f);
extern int vsf_u_fseek(vsf_u_FILE *f, long offset, int fromwhere);
extern long vsf_u_ftell(vsf_u_FILE *f);
extern void vsf_u_rewind(vsf_u_FILE *f);
extern size_t vsf_u_fread(void *ptr, size_t size, size_t nmemb, vsf_u_FILE *f);
extern size_t vsf_u_fwrite(const void *ptr, size_t size, size_t nmemb, vsf_u_FILE *f);
extern int vsf_u_fgetc(vsf_u_FILE *f);
extern int vsf_u_ungetc(int ch, vsf_u_FILE *f);
extern char *vsf_u_fgets(char *str, int n, vsf_u_FILE *f);

#endif
