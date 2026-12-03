#ifndef __VSF_GLIBC_SHIM_H__
#define __VSF_GLIBC_SHIM_H__

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdarg.h>
#include <limits.h>
#include <ctype.h>
#include <string.h>
#include "utilities/vsf_utilities.h"

#define malloc                  vsf_u_malloc
#define realloc                 vsf_u_realloc
#define calloc                  vsf_u_calloc
#define free                    vsf_u_free
#define aligned_alloc           vsf_u_aligned_alloc
#define memalign                vsf_u_memalign
#define posix_memalign          vsf_u_posix_memalign
#define malloc_usable_size      vsf_u_malloc_usable_size
#define exit                    vsf_u_exit
#define atexit                  vsf_u_atexit
#define _Exit                   vsf_u__Exit
#define system                  vsf_u_system
#define abort                   vsf_u_abort
#define realpath                vsf_u_realpath
#define mktemps                 vsf_u_mktemps
#define mktemp                  vsf_u_mktemp
#define mkostemps               vsf_u_mkostemps
#define mkostemp                vsf_u_mkostemp
#define mkstemps                vsf_u_mkstemps
#define mkstemp                 vsf_u_mkstemp
#define mkdtemp                 vsf_u_mkdtemp
#define abs                     vsf_u_abs
#define labs                    vsf_u_labs
#define llabs                   vsf_u_llabs
#define imaxabs                 vsf_u_imaxabs
#define getloadavg              vsf_u_getloadavg
#define strtol                  vsf_u_strtol
#define strtoll                 vsf_u_strtoll
#define strtoul                 vsf_u_strtoul
#define strtoull                vsf_u_strtoull
#define strtod                  vsf_u_strtod
#define strtof                  vsf_u_strtof
#define atoi                    vsf_u_atoi
#define atol                    vsf_u_atol
#define atoll                   vsf_u_atoll
#define atof                    vsf_u_atof
#define itoa                    vsf_u_itoa

#define FILE                    vsf_u_FILE
#define fopen                   vsf_u_fopen
#define fdopen                  vsf_u_fdopen
#define freopen                 vsf_u_freopen
#define fclose                  vsf_u_fclose
#define fileno                  vsf_u_fileno
#define fseek                   vsf_u_fseek
#define fseeko                  vsf_u_fseeko
#define fseeko64                vsf_u_fseeko64
#define ftell                   vsf_u_ftell
#define ftello                  vsf_u_ftello
#define ftello64                vsf_u_ftello64
#define rewind                  vsf_u_rewind
#define fgetpos                 vsf_u_fgetpos
#define fsetpos                 vsf_u_fsetpos
#define fgetpos64               vsf_u_fgetpos64
#define fsetpos64               vsf_u_fsetpos64
#define fread                   vsf_u_fread
#define fwrite                  vsf_u_fwrite
#define fflush                  vsf_u_fflush
#define fgetc                   vsf_u_fgetc
#define getc                    vsf_u_getc
#define getchar                 vsf_u_getchar
#define ungetc                  vsf_u_ungetc
#define fgets                   vsf_u_fgets
#define gets                    vsf_u_gets
#define fputc                   vsf_u_fputc
#define putc                    vsf_u_putc
#define putchar                 vsf_u_putchar
#define fputs                   vsf_u_fputs
#define puts                    vsf_u_puts
#define fprintf                 vsf_u_fprintf
#define fiprintf                vsf_u_fiprintf
#define printf                  vsf_u_printf
#define vfprintf                vsf_u_vfprintf
#define vprintf                 vsf_u_vprintf
#define dprintf                 vsf_u_dprintf
#define vdprintf                vsf_u_vdprintf
#define asprintf                vsf_u_asprintf
#define vasprintf               vsf_u_vasprintf
#define fscanf                  vsf_u_fscanf
#define scanf                   vsf_u_scanf
#define vfscanf                 vsf_u_vfscanf
#define vscanf                  vsf_u_vscanf
#define feof                    vsf_u_feof
#define ferror                  vsf_u_ferror
#define clearerr                vsf_u_clearerr
#define perror                  vsf_u_perror
#define popen                   vsf_u_popen
#define pclose                  vsf_u_pclose
#define tmpfile                 vsf_u_tmpfile
#define tmpnam                  vsf_u_tmpnam
#define rename                  vsf_u_rename
#define renameat                vsf_u_renameat
#define remove                  vsf_u_remove
#define getline                 vsf_u_getline
#define setbuf                  vsf_u_setbuf
#define setvbuf                 vsf_u_setvbuf
#define setbuffer               vsf_u_setbuffer
#define setlinebuf              vsf_u_setlinebuf
#define fmemopen                vsf_u_fmemopen
#define open_memstream          vsf_u_open_memstream

#define open                    vsf_u_open
#define close                   vsf_u_close
#define read                    vsf_u_read
#define write                   vsf_u_write
#define lseek                   vsf_u_lseek
#define lseek64                 vsf_u_lseek64
#define isatty                  vsf_u_isatty
#define pipe                    vsf_u_pipe
#define mkdir                   vsf_u_mkdir
#define unlink                  vsf_u_unlink
#define rmdir                   vsf_u_rmdir
#define waitpid                 vsf_u_waitpid
#define posix_spawn             vsf_u_posix_spawn
#define vsnprintf               vsf_u_vsnprintf

#define EOF                     (-1)
#define STDIN_FILENO            0
#define STDOUT_FILENO           1
#define STDERR_FILENO           2
#define SEEK_SET                0
#define SEEK_CUR                1
#define SEEK_END                2
#ifndef PATH_MAX
#define PATH_MAX                256
#endif
#define VSF_FILE_ATTR_DIRECTORY (1 << 0)

#define O_RDONLY                0x0000
#define O_WRONLY                0x0001
#define O_RDWR                  0x0002
#define O_CREAT                 0x0040
#define O_TRUNC                 0x0200
#define O_APPEND                0x0400
#define O_NONBLOCK              0x0800
#define O_NOCTTY                0x0100
#define ECHO                    0x0008

typedef intptr_t ssize_t;
typedef int64_t off_t;
typedef int64_t off64_t;
typedef int64_t fpos_t;
typedef int pid_t;
typedef uint32_t vsf_protect_t;
typedef struct vsf_u_FILE vsf_u_FILE;

typedef struct vsf_liunx_heap_node_t {
    vsf_dlist_node_t node;
    void *ptr;
    size_t size;
} vsf_liunx_heap_node_t;

typedef struct vsf_linux_process_ctx_t {
    void (*entry)(void);
} vsf_linux_process_ctx_t;
typedef void (*vsf_linux_main_entry_t)(void);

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

typedef struct vsf_linux_term_priv_t {
    vsf_linux_fd_priv_t base;
    struct {
        int c_lflag;
    } termios;
    bool line_start;
} vsf_linux_term_priv_t;

struct vsf_linux_fd_t {
    int fd;
    const vsf_linux_fd_op_t *op;
    vsf_linux_fd_priv_t *priv;
    int unget_buff;
    struct {
        pid_t pid;
    } binding;
};

typedef struct vk_file_t {
    int attr;
} vk_file_t;

#define __malloc_ex(__proc, __sz)           ____malloc_ex((__proc), (__sz), __FILE__, __FUNCTION__, __LINE__)
#define __realloc_ex(__proc, __p, __sz)     ____realloc_ex((__proc), (__p), (__sz), __FILE__, __FUNCTION__, __LINE__)
#define __calloc_ex(__proc, __n, __sz)      ____calloc_ex((__proc), (__n), (__sz), __FILE__, __FUNCTION__, __LINE__)

extern void *____malloc_ex(vsf_linux_process_t *process, size_t size, const char *file, const char *func, int line);
extern void *____realloc_ex(vsf_linux_process_t *process, void *p, size_t size, const char *file, const char *func, int line);
extern void *____calloc_ex(vsf_linux_process_t *process, size_t n, size_t size, const char *file, const char *func, int line);
extern void __free_ex(vsf_linux_process_t *process, void *ptr);

extern vsf_protect_t vsf_protect_sched(void);
extern void vsf_unprotect_sched(vsf_protect_t orig);
extern vsf_linux_process_t *vsf_linux_get_cur_process(void);
extern vsf_linux_process_t *vsf_linux_get_real_process(vsf_linux_process_t *p);
extern bool vsf_linux_is_inited(void);
extern VSF_CAL_NO_RETURN void vsf_linux_exit_process(int status, bool force);
extern vsf_linux_process_t *vsf_linux_create_process(int stack_size, int heap_size, int prio);
extern void vsf_linux_delete_process(vsf_linux_process_t *p);
extern void vsf_linux_start_process(vsf_linux_process_t *p);
extern void __vsf_linux_process_parse_arg(vsf_linux_process_t *p, char *cmd, char *const argv[]);
extern int vsf_linux_generate_path(char *path_out, int path_out_len, char *dir, char *path_in);

extern void *vsf_linux_process_heap_malloc(vsf_linux_process_t *p, size_t size);
extern void vsf_linux_process_heap_free(vsf_linux_process_t *p, void *ptr);
extern size_t vsf_linux_process_heap_size(vsf_linux_process_t *p, void *ptr);
extern void *vsf_u_memalign(size_t alignment, size_t size);

extern vsf_linux_fd_t *vsf_linux_fd_get(int fd);
extern uint64_t vsf_systimer_get_tick(void);
extern uint64_t bswap_64(uint64_t v);
extern void vk_file_rename(vk_file_t *olddir, const char *oldpath, vk_file_t *newdir, const char *newpath);
extern intptr_t vsf_eda_get_return_value(void);

extern int vsf_u_open(const char *path, int flags, ...);
extern int vsf_u_close(int fd);
extern ssize_t vsf_u_read(int fd, void *buf, size_t count);
extern ssize_t vsf_u_write(int fd, const void *buf, size_t count);
extern off_t vsf_u_lseek(int fd, off_t offset, int whence);
extern off64_t vsf_u_lseek64(int fd, off64_t offset, int whence);
extern int vsf_u_isatty(int fd);
extern int vsf_u_pipe(int fds[2]);
extern int vsf_u_mkdir(const char *path, int mode);
extern int vsf_u_unlink(const char *path);
extern int vsf_u_rmdir(const char *path);
extern pid_t vsf_u_waitpid(pid_t pid, int *status, int options);
extern int vsf_u_posix_spawn(pid_t *pid, const char *path, void *fa, void *attrp, char *const argv[], char *const envp[]);
extern int vsf_u_vsnprintf(char *str, size_t size, const char *format, va_list ap);

extern vsf_u_FILE *__vsf_linux_stdin(void);
extern vsf_u_FILE *__vsf_linux_stdout(void);
extern vsf_u_FILE *__vsf_linux_stderr(void);
#define stdin  __vsf_linux_stdin()
#define stdout __vsf_linux_stdout()
#define stderr __vsf_linux_stderr()

extern int vsf_u_fprintf(vsf_u_FILE *f, const char *format, ...);
extern int vsf_u_printf(const char *format, ...);
extern size_t vsf_u_fread(void *ptr, size_t size, size_t nmemb, vsf_u_FILE *f);
extern size_t vsf_u_fwrite(const void *ptr, size_t size, size_t nmemb, vsf_u_FILE *f);
extern unsigned long long vsf_u_strtoull(const char *str, char **endptr, int base);
extern void *vsf_u_malloc(size_t size);
extern void *vsf_u_realloc(void *p, size_t size);
extern void vsf_u_free(void *p);

#endif
