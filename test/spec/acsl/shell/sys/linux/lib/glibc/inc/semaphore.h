#ifndef __ACSL_SEMAPHORE_H__
#define __ACSL_SEMAPHORE_H__

#include <stddef.h>
#include <stdint.h>
#include <unistd.h>

typedef enum vsf_sync_reason_t {
    VSF_SYNC_PENDING = 0,
    VSF_SYNC_GET     = 1,
    VSF_SYNC_TIMEOUT = 2,
    VSF_SYNC_CANCEL  = 3,
} vsf_sync_reason_t;

typedef struct vsf_sync_t {
    union {
        struct {
            uint16_t cur;
        } bits;
        uint16_t cur_value;
    } cur_union;
} vsf_sync_t;

typedef vsf_sync_t sem_t;
#define SEM_FAILED ((sem_t *)0)

/*@ ghost extern int acsl_pend_rc; */
/*@ ghost extern vsf_sync_reason_t acsl_sync_reason; */

/*@ requires \valid(sem);
    assigns sem->cur_union.bits.cur;
    ensures sem->cur_union.bits.cur == (uint16_t)value;
*/
extern void vsf_eda_sem_init(sem_t *sem, unsigned int value);

/*@ requires \valid(sem);
    assigns sem->cur_union.bits.cur;
*/
extern void vsf_eda_sem_post(sem_t *sem);

/*@ requires \valid(sem);
    assigns sem->cur_union.bits.cur;
*/
extern void vsf_eda_sync_cancel(sem_t *sem);

/*@ requires \valid(sem);
    assigns \nothing;
    ensures \result == acsl_pend_rc;
*/
extern int vsf_eda_sem_pend(sem_t *sem, vsf_timeout_tick_t timeout);

/*@ assigns \nothing;
    ensures \result == 1u;
*/
extern vsf_evt_t vsf_thread_wait(void);

/*@ requires \valid(sem);
    assigns \nothing;
    ensures \result == acsl_sync_reason;
*/
extern vsf_sync_reason_t vsf_eda_sync_get_reason(vsf_sync_t *sem, vsf_evt_t evt);

/*@ assigns \nothing; */
extern vsf_protect_t vsf_protect_sched(void);

/*@ assigns \nothing; */
extern void vsf_unprotect_sched(vsf_protect_t orig);

#endif
