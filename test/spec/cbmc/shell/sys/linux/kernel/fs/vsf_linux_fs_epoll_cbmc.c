/* @cbmc-json {"name": "vsf_linux_fs_epoll", "group": "shell", "cfg": "linux", "unwind": 3, "lower_plooc": true, "extra_args": ["-Isource/shell/sys/linux/include", "-Isource/shell/sys/linux/include/simple_libc", "-std=gnu11"], "sources": ["source/utilities/template/vsf_list.c", "source/utilities/template/vsf_bitmap.c"], "mutants": [{"name": "revert_epoll_events_slot", "file": "source/shell/sys/linux/kernel/fs/vsf_linux_fs.c", "find": "            events[ret].events = events_triggered;\n            events[ret].data = node->data;", "replace": "            events->events = events_triggered;\n            events->data = node->data;"}]} */
#include "vsf_linux_fs_cbmc_common.h"

int main(void)
{
    __reset_env();
    int e1 = eventfd(1, EFD_NONBLOCK);
    int e2 = eventfd(1, EFD_NONBLOCK);
    int ep = epoll_create1(EPOLL_CLOEXEC);
    struct epoll_event ev1 = { .events = EPOLLIN, .data.fd = e1 };
    struct epoll_event ev2 = { .events = EPOLLIN, .data.fd = e2 };
    __CPROVER_assert(epoll_ctl(ep, EPOLL_CTL_ADD, e1, &ev1) == 0, "epoll add e1");
    __CPROVER_assert(epoll_ctl(ep, EPOLL_CTL_ADD, e2, &ev2) == 0, "epoll add e2");

    struct epoll_event out[2] = { 0 };
    __CPROVER_assert(epoll_wait(ep, out, 2, 0) == 2, "epoll_wait returns 2");
    __CPROVER_assert(out[0].events == EPOLLIN && out[1].events == EPOLLIN && out[0].data.fd != out[1].data.fd, "epoll_wait populates events[ret]");
    return 0;
}
