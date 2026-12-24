/* @cbmc-json {"name": "vsf_linux_fs_epoll_to", "group": "shell", "cfg": "linux", "unwind": 2, "lower_plooc": true, "extra_args": ["-Isource/shell/sys/linux/include", "-Isource/shell/sys/linux/include/simple_libc", "-std=gnu11"], "sources": ["source/utilities/template/vsf_list.c", "source/utilities/template/vsf_bitmap.c"], "mutants": [{"name": "revert_epoll_timeout_clear", "file": "source/shell/sys/linux/kernel/fs/vsf_linux_fs.c", "find": "            if (epoll_priv->trigger == &trig) {\n                epoll_priv->trigger = NULL;\n            }", "replace": "            (void)orig;"}]} */
#include "vsf_linux_fs_cbmc_common.h"

static void __cb0(vsf_linux_fd_priv_t *p, void *param, short ev, vsf_protect_t orig) { (void)p; (void)param; (void)ev; __s_cb0_hits++; vsf_unprotect_sched(orig); }
static void __cb1(vsf_linux_fd_priv_t *p, void *param, short ev, vsf_protect_t orig) { (void)p; (void)param; (void)ev; __s_cb1_hits++; vsf_unprotect_sched(orig); }

int main(void)
{
    __reset_env();
    int e1 = eventfd(1, EFD_NONBLOCK);
    int ep = epoll_create1(EPOLL_CLOEXEC);
    struct epoll_event out[1] = { 0 };

    __s_trig_pend_ret = -1;
    __CPROVER_assert(epoll_wait(ep, out, 1, 5) == 0, "epoll timeout returns 0");
    typedef struct { implement(vsf_linux_fd_priv_t) vsf_dlist_t a; vsf_dlist_t b; vsf_linux_trigger_t *trigger; } ep_priv_t;
    __CPROVER_assert(((ep_priv_t *)vsf_linux_fd_get(ep)->priv)->trigger == NULL, "timeout clears trigger");

    vsf_linux_fd_priv_t *p = vsf_linux_fd_get(e1)->priv;
    p->events_callback[0].pendind_events = POLLIN; p->events_callback[0].cb = __cb0;
    vsf_linux_fd_priv_callback_t *c1 = vsf_linux_fd_claim_calback(p);
    c1->pendind_events = POLLIN; c1->cb = __cb1;
    vsf_linux_fd_set_events(p, POLLIN, 0);
    __CPROVER_assert(__s_cb0_hits == 1u && __s_cb1_hits == 1u, "set_events notifies both callbacks");
    return 0;
}
