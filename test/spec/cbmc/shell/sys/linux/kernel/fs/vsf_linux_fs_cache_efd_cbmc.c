/* @cbmc-json {"name": "vsf_linux_fs_cache_efd", "group": "shell", "cfg": "linux", "unwind": 4, "lower_plooc": true, "extra_args": ["-Isource/shell/sys/linux/include", "-Isource/shell/sys/linux/include/simple_libc", "-std=gnu11"], "sources": ["source/utilities/template/vsf_list.c", "source/utilities/template/vsf_bitmap.c"], "mutants": [{"name": "revert_eventfd_sem", "file": "source/shell/sys/linux/kernel/fs/vsf_linux_fs.c", "find": "    if (priv->efd_flags & EFD_SEMAPHORE) {\n        counter = 1;\n        priv->counter--;\n    }", "replace": "    if (priv->flags & EFD_SEMAPHORE) {\n        priv->counter--;\n    }"}, {"name": "revert_fs_write_cache_sync", "file": "source/shell/sys/linux/kernel/fs/vsf_linux_fs.c", "find": "#if VSF_LINUX_CFG_FS_CACHE_SIZE > 0\n    if (priv->cache_size > 0) {\n        if (priv->cache_offset < priv->cache_size) {\n            if (VSF_ERR_NONE != vk_file_seek(file, priv->cache_pos + priv->cache_offset, VSF_FILE_SEEK_SET)) {\n                return -1;\n            }\n        }\n        priv->cache_size = 0;\n        priv->cache_offset = 0;\n    }\n#endif\n\n    while (count > 0) {", "replace": "    while (count > 0) {"}]} */
#include "vsf_linux_fs_cbmc_common.h"

int main(void)
{
    __reset_env();
    uint8_t init_cnt = __nondet_u8();
    __CPROVER_assume(init_cnt >= 2u && init_cnt <= 4u);
    int efd = eventfd((int)init_cnt, EFD_SEMAPHORE | EFD_NONBLOCK | EFD_CLOEXEC);
    __CPROVER_assert(efd >= 0, "eventfd created");
    vsf_linux_fd_t *sfd = vsf_linux_fd_get(efd);
    __CPROVER_assert((sfd->fd_flags & FD_CLOEXEC) != 0, "EFD_CLOEXEC sets fd_flags");
    __CPROVER_assert((sfd->priv->flags & O_NONBLOCK) != 0, "EFD_NONBLOCK sets O_NONBLOCK");
    __CPROVER_assert(vsf_linux_fd_get_status(sfd->priv, POLLIN) == POLLIN, "count>0 sets POLLIN");

    eventfd_t val = 0;
    __CPROVER_assert(eventfd_read(efd, &val) == 0 && val == 1u, "EFD_SEMAPHORE returns 1");
    __CPROVER_assert(vsf_linux_fd_get_status(sfd->priv, POLLIN) == POLLIN, "POLLIN preserved while counter>0");

    uint8_t csz = __nondet_u8();
    uint8_t coff = __nondet_u8();
    uint8_t cpos = __nondet_u8();
    __CPROVER_assume(csz > 0u && csz <= 8u && coff < csz && cpos <= 16u);

    __s_mock_file.attr = VSF_FILE_ATTR_READ | VSF_FILE_ATTR_WRITE;
    __s_mock_file.size = 32u;
    int fd = vsf_linux_open(-1, "/f", O_RDWR | O_APPEND, 0666);
    __CPROVER_assert(fd >= 0, "open O_APPEND ok");
    __CPROVER_assert(__s_mock_file.pos == 32u, "O_APPEND keeps seek-to-end pos");

    vsf_linux_fs_priv_t *fpriv = (vsf_linux_fs_priv_t *)vsf_linux_fd_get(fd)->priv;
    fpriv->cache_size = csz;
    fpriv->cache_offset = coff;
    fpriv->cache_pos = cpos;
    uint8_t wb = 0x55u;
    __s_seek_calls = 0;
    __CPROVER_assert(write(fd, &wb, 1u) == 1, "write syncs cache");
    __CPROVER_assert(__s_seek_calls == 1u && __s_last_seek_pos == (uint64_t)(cpos + coff), "seek to logical pos");
    __CPROVER_assert(fpriv->cache_size == 0u && fpriv->cache_offset == 0u, "write clears cache");

    fpriv->cache_size = csz;
    fpriv->cache_offset = coff;
    fpriv->cache_pos = cpos;
    __s_seek_calls = 0;
    __CPROVER_assert(ftruncate(fd, 12) == 0, "ftruncate syncs cache");
    __CPROVER_assert(__s_seek_calls == 1u && __s_last_seek_pos == (uint64_t)(cpos + coff), "ftruncate seeks logical pos");
    __CPROVER_assert(fpriv->cache_size == 0u && fpriv->cache_offset == 0u, "ftruncate clears cache");

    vsf_linux_fs_priv_t null_priv = { 0 };
    vsf_linux_fd_t null_sfd = { .priv = &null_priv.use_as__vsf_linux_fd_priv_t };
    __CPROVER_assert(__vsf_linux_fs_close(&null_sfd) == 0, "fs_close tolerates NULL file");
    return 0;
}
