#ifndef __VSF_LINUX_CRYPTO_COMPLETION_H__
#define __VSF_LINUX_CRYPTO_COMPLETION_H__

struct completion {
    int done;
};

static inline void init_completion(struct completion *x)
{
    x->done = 0;
}

static inline void reinit_completion(struct completion *x)
{
    x->done = 0;
}

static inline void wait_for_completion(struct completion *x)
{
    (void)x;
}

static inline void complete(struct completion *x)
{
    x->done = 1;
}

#endif
