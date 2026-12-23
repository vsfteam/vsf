#ifndef __ACSL_LINUX_SLAB_H__
#define __ACSL_LINUX_SLAB_H__

#include <stddef.h>
#include <stdint.h>

enum {
    GFP_KERNEL = 0,
    ENXIO      = 6,
    ENOMEM     = 12,
    EINVAL     = 22
};

/*@ ghost extern unsigned int acsl_live_allocs; */
/*@ ghost extern unsigned int acsl_kfree_calls; */
/*@ ghost extern void *acsl_last_freed; */
/*@ ghost extern int acsl_kmalloc_ok; */
extern uint8_t acsl_dma_pool[64];

/*@ requires acsl_live_allocs < 1000u;
    assigns acsl_live_allocs;
    ensures acsl_kmalloc_ok != 0 ==> (\result == (void *)acsl_dma_pool && acsl_live_allocs == \old(acsl_live_allocs) + 1u);
    ensures acsl_kmalloc_ok == 0 ==> (\result == \null && acsl_live_allocs == \old(acsl_live_allocs));
*/
extern void *kmalloc(size_t size, int flags);

/*@ requires acsl_live_allocs < 1000u;
    assigns acsl_live_allocs;
    ensures acsl_kmalloc_ok != 0 ==> (\result == (void *)acsl_dma_pool && acsl_live_allocs == \old(acsl_live_allocs) + 1u);
    ensures acsl_kmalloc_ok == 0 ==> (\result == \null && acsl_live_allocs == \old(acsl_live_allocs));
*/
extern void *kzalloc(size_t size, int flags);

/*@ requires acsl_kfree_calls < 1000u;
    assigns acsl_kfree_calls, acsl_last_freed, acsl_live_allocs;
    ensures acsl_kfree_calls == \old(acsl_kfree_calls) + 1u;
    ensures acsl_last_freed == p;
    ensures (p != \null && \old(acsl_live_allocs) > 0u) ==> acsl_live_allocs == \old(acsl_live_allocs) - 1u;
    ensures (p == \null || \old(acsl_live_allocs) == 0u) ==> acsl_live_allocs == \old(acsl_live_allocs);
*/
extern void kfree(const void *p);

#endif
