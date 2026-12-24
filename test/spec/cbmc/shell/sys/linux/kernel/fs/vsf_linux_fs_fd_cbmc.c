/* @cbmc-json {"name": "vsf_linux_fs_fd", "group": "shell", "cfg": "linux", "unwind": 4, "lower_plooc": true, "extra_args": ["-Isource/shell/sys/linux/include", "-Isource/shell/sys/linux/include/simple_libc", "-std=gnu11"], "sources": ["source/utilities/template/vsf_list.c", "source/utilities/template/vsf_bitmap.c"], "mutants": [{"name": "revert_dup2_self_check", "file": "source/shell/sys/linux/kernel/fs/vsf_linux_fs.c", "find": "    if (oldfd == newfd) {\n        return newfd;\n    }", "replace": "    if (0) {\n        return newfd;\n    }"}, {"name": "revert_f_dupfd_nonclobber", "file": "source/shell/sys/linux/kernel/fs/vsf_linux_fs.c", "find": "    case F_DUPFD:\n        return __vsf_linux_fd_create_ex(NULL, NULL, sfd->op, (int)arg, sfd->priv);", "replace": "    case F_DUPFD:\n        return dup2(fd, (int)arg);"}, {"name": "revert_f_setfd_overwrite", "file": "source/shell/sys/linux/kernel/fs/vsf_linux_fs.c", "find": "            sfd->fd_flags = tmp_arg;", "replace": "            sfd->fd_flags |= tmp_arg;"}, {"name": "revert_dup3_cloexec_flag", "file": "source/shell/sys/linux/kernel/fs/vsf_linux_fs.c", "find": "        fcntl(newfd, F_SETFD, (flags & O_CLOEXEC) ? FD_CLOEXEC : 0);", "replace": "        fcntl(newfd, F_SETFD, flags);"}]} */
#include "vsf_linux_fs_cbmc_common.h"

int main(void)
{
    __reset_env();
    int fd1 = eventfd(0, EFD_CLOEXEC);
    int fd2 = eventfd(0, 0);
    __CPROVER_assert(fd1 == 0 && fd2 == 1, "initial eventfd slots");

    vsf_linux_fd_t *sfd1 = vsf_linux_fd_get(fd1);
    vsf_linux_fd_priv_t *priv1 = sfd1->priv;
    __CPROVER_assert(priv1->ref == 1, "initial ref == 1");
    __CPROVER_assert(dup2(fd1, fd1) == fd1, "dup2 self returns fd1");
    __CPROVER_assert(priv1->ref == 1, "dup2 self preserves ref");
    __CPROVER_assert(dup2(fd1, VSF_LINUX_CFG_FD_BITMAP_SIZE) == -1 && __s_errno == EBADF, "dup2 range EBADF");

    __CPROVER_assert(dup2(fd1, fd2) == fd2, "dup2 overwrites fd2");
    __CPROVER_assert(priv1->ref == 2, "dup2 increments ref");
    __CPROVER_assert((fcntl(fd2, F_GETFD, 0) & FD_CLOEXEC) == 0, "dup2 clears FD_CLOEXEC");

    int fd3 = fcntl(fd1, F_DUPFD, fd2);
    __CPROVER_assert(fd3 > fd2, "F_DUPFD does not clobber occupied target");
    __CPROVER_assert(priv1->ref == 3, "F_DUPFD increments ref");

    __CPROVER_assert(fcntl(fd1, F_SETFD, 0) == 0 && fcntl(fd1, F_GETFD, 0) == 0, "F_SETFD clears flags");
    __CPROVER_assert(dup3(fd1, fd1, 0) == -1 && __s_errno == EINVAL, "dup3 self EINVAL");
    __CPROVER_assert(dup3(fd1, fd2, O_SYNC) == -1 && __s_errno == EINVAL, "dup3 bad flags EINVAL");
    __CPROVER_assert(dup3(fd1, fd2, O_CLOEXEC) == fd2, "dup3 succeeds");
    __CPROVER_assert((fcntl(fd2, F_GETFD, 0) & FD_CLOEXEC) == FD_CLOEXEC, "dup3 applies FD_CLOEXEC");
    __CPROVER_assert(__vsf_linux_fd_create_ex(NULL, NULL, sfd1->op, VSF_LINUX_CFG_FD_BITMAP_SIZE, priv1) == -1, "fd_min OOB");
    __CPROVER_assert(priv1->ref == 3, "failed fd_create_ex preserves ref");
    return 0;
}
