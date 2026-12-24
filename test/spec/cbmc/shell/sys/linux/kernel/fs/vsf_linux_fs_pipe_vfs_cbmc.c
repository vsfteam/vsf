/* @cbmc-json {"name": "vsf_linux_fs_pipe_vfs", "group": "shell", "cfg": "linux", "unwind": 3, "lower_plooc": true, "extra_args": ["-Isource/shell/sys/linux/include", "-Isource/shell/sys/linux/include/simple_libc", "-std=gnu11"], "sources": ["source/utilities/template/vsf_list.c", "source/utilities/template/vsf_bitmap.c"], "mutants": [{"name": "revert_pipe_stream_zero_init", "file": "source/shell/sys/linux/kernel/fs/vsf_linux_fs.c", "find": "        memset(queue_stream, 0, sizeof(vsf_queue_stream_t));", "replace": "        (void)0;"}, {"name": "revert_stream_eof_drain", "file": "source/shell/sys/linux/kernel/fs/vsf_linux_fs.c", "find": "    return !vsf_stream_is_tx_connected(priv->stream_rx) && !vsf_stream_get_data_size(priv->stream_rx);", "replace": "    return !vsf_stream_is_tx_connected(priv->stream_rx);"}, {"name": "revert_meminfo_pos_cnt", "file": "source/shell/sys/linux/kernel/fs/vfs/vsf_linux_vfs.c", "find": "    ctx->pos += cnt;", "replace": "    ctx->pos += cur_size;"}]} */
#define VSF_LINUX_CBMC_SMALL_DIRENT
#include "vsf_linux_fs_cbmc_common.h"

int main(void)
{
    __reset_env();
    vsf_linux_pipe_priv_t *pipe_priv = __cbmc_alloc(sizeof(vsf_linux_pipe_priv_t), true);
    __s_poison_alloc = true;
    __CPROVER_assert(__vsf_linux_rx_pipe_init(pipe_priv, NULL) == 0, "rx_pipe_init succeeds");
    __s_poison_alloc = false;
    __CPROVER_assert(pipe_priv->stream_rx->rx.data_notified == false, "queue_stream zero-initialized");

    vsf_linux_fd_t sfd_rx = { .op = &vsf_linux_pipe_fdop, .priv = &pipe_priv->use_as__vsf_linux_fd_priv_t };
    __CPROVER_assert(vsf_linux_pipe_fdop.fn_eof == __vsf_linux_stream_eof, "pipe fn_eof is stream_eof");
    __s_stream_tx_conn = false;
    __s_stream_data_sz = 3u;
    __CPROVER_assert(__vsf_linux_stream_eof(&sfd_rx) == 0, "eof false while buffered data remains");
    __s_stream_data_sz = 0u;
    __CPROVER_assert(__vsf_linux_stream_eof(&sfd_rx) != 0, "eof true when tx closed and empty");
    __CPROVER_assert(__vsf_linux_proc_meminfo_fdop.fn_close == __vsf_linux_fs_close, "proc meminfo has close");

    uint8_t rbuf[16];
    __s_mock_file.pos = 5u;
    __vsf_linux_proc_meminfo_ctx_t mctx = { .file = &__s_mock_file.use_as__vk_file_t, .buf = rbuf, .count = 2u, .pos = 0u };
    __vsf_linux_proc_meminfo_show_value(&mctx, "MemTotal: %d\n", 100u);
    __CPROVER_assert(mctx.pos == 10u, "meminfo show_value advances ctx->pos by full cnt");
    return 0;
}
