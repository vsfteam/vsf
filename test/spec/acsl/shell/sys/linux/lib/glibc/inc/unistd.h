#ifndef __ACSL_UNISTD_H__
#define __ACSL_UNISTD_H__
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

typedef uint32_t mode_t;
typedef int64_t vsf_systimer_tick_t;
typedef int64_t vsf_timeout_tick_t;
typedef uint32_t vsf_protect_t;
typedef uint32_t vsf_evt_t;

struct timespec {
    long tv_sec;
    long tv_nsec;
};
#define CLOCK_MONOTONIC 1

/*@ ghost extern long acsl_now_sec; */
/*@ ghost extern long acsl_now_nsec; */
/*@ requires \valid(tp);
    assigns *tp;
    ensures tp->tv_sec == acsl_now_sec;
    ensures tp->tv_nsec == acsl_now_nsec;
    ensures \result == 0;
*/
extern int clock_gettime(int clk_id, struct timespec *tp);

/*@ assigns \nothing;
    ensures \result == us;
*/
extern vsf_systimer_tick_t vsf_systimer_us_to_tick(vsf_systimer_tick_t us);

#endif
