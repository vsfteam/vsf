#include "kernel/vsf_kernel.h"
#include "kernel/vsf_os.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern vsf_err_t vsf_kernel_start(void);
extern void vsf_kernel_init(const vsf_kernel_cfg_t *cfg);
extern vsf_evtq_t *__vsf_set_cur_evtq(vsf_evtq_t *queue);
extern void vsf_systimer_on_tick(void);

enum { WAITER = 0, DRIVER = 0, KERNEL = 1, PRIORITIES = 2, STORAGE = 8, EVENT_NODES = 32 };
enum { SEND, RECV, SEND_EX, RECV_EX, CANCEL, SEND_THEN_RECV };
enum { COMMAND = VSF_EVT_USER + 10 };
static vsf_evtq_t evtqs[PRIORITIES];
static vsf_evt_node_t nodes[EVENT_NODES];
static vsf_evt_node_t *free_node;
static bool runnable[PRIORITIES];
static vsf_eda_t driver;
static vsf_teda_t waiter;
static unsigned irq_depth, sched_depth, fail_alloc, expected_kernel_asserts;
static uint64_t clock_tick;
static vsf_eda_queue_t queue;
static void *storage[STORAGE], *oracle[STORAGE], *received;
static unsigned head, size, capacity, expected_size, deferred;
static unsigned enqueues, dequeues, rejected_enqueues, rejected_dequeues;
static unsigned isr_send_notify_fails, isr_recv_notify_fails;
static bool reject_enqueue, reject_dequeue, waiter_sends;
static unsigned char payloads[256];
static void *sent;
static unsigned command;
static vsf_timeout_tick_t deadline;
static vsf_eda_t *target;
static vsf_err_t result;
static vsf_sync_reason_t reason;
static unsigned completions;
static uint32_t random_state, seed;
static unsigned iteration;

#define CHECK(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "FAIL %s:%d: %s seed=%u step=%u command=%u\n", \
                __FILE__, __LINE__, #expr, seed, iteration, command); \
        exit(1); \
    } \
} while (0)

void eda_queue_diff_kernel_assert(int expr, const char *file, int line)
{
    if (expr) {
        return;
    }
    if (expected_kernel_asserts != 0) {
        --expected_kernel_asserts;
        return;
    }
    fprintf(stderr, "ASSERT %s:%d seed=%u step=%u command=%u\n",
            file, line, seed, iteration, command);
    exit(1);
}

vsf_gint_state_t vsf_disable_interrupt(void)
{
    return (vsf_gint_state_t)irq_depth++;
}

vsf_gint_state_t vsf_set_interrupt(vsf_gint_state_t level)
{
    CHECK(irq_depth == (unsigned)level + 1);
    return (vsf_gint_state_t)(irq_depth = (unsigned)level);
}

vsf_sched_lock_status_t vsf_forced_sched_lock(void)
{
    return (vsf_sched_lock_status_t)sched_depth++;
}

void vsf_forced_sched_unlock(vsf_sched_lock_status_t level)
{
    CHECK(sched_depth == (unsigned)level + 1);
    sched_depth = (unsigned)level;
}

vsf_systimer_tick_t vsf_systimer_get(void)
{
    return clock_tick;
}

bool vsf_systimer_is_due(vsf_systimer_tick_t due)
{
    return clock_tick >= due;
}

vsf_err_t vsf_systimer_init(void)
{
    return VSF_ERR_NONE;
}

vsf_evtq_t *__vsf_os_evtq_get(vsf_prio_t priority)
{
    CHECK((unsigned)priority < PRIORITIES);
    return &evtqs[priority];
}

vsf_prio_t __vsf_os_evtq_get_priority(vsf_evtq_t *evtq)
{
    return (vsf_prio_t)(evtq - evtqs);
}

vsf_err_t __vsf_os_evtq_set_priority(vsf_evtq_t *evtq, vsf_prio_t priority)
{
    (void)evtq;
    (void)priority;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_os_evtq_init(vsf_evtq_t *evtq)
{
    (void)evtq;
    return VSF_ERR_NONE;
}

vsf_err_t __vsf_os_evtq_activate(vsf_evtq_t *evtq)
{
    runnable[evtq - evtqs] = true;
    return VSF_ERR_NONE;
}

vsf_evt_node_t *__vsf_os_alloc_evt_node(void)
{
    if (fail_alloc != 0) {
        --fail_alloc;
        return NULL;
    }
    vsf_evt_node_t *node = free_node;
    CHECK(node != NULL);
    free_node = node->use_as__vsf_slist_node_t.next;
    return node;
}

void __vsf_os_free_evt_node(vsf_evt_node_t *node)
{
    node->use_as__vsf_slist_node_t.next = free_node;
    free_node = node;
}

static void pump(unsigned priority)
{
    unsigned budget = 64;
    while (runnable[priority]) {
        CHECK(budget-- != 0);
        runnable[priority] = false;
        vsf_evtq_t *old = __vsf_set_cur_evtq(&evtqs[priority]);
        vsf_evtq_poll(&evtqs[priority]);
        __vsf_set_cur_evtq(old);
        CHECK(irq_depth == 0 && sched_depth == 0);
    }
}

static void advance(void)
{
    clock_tick += 10;
    vsf_systimer_on_tick();
    pump(KERNEL);
    pump(WAITER);
}

static bool enqueue(vsf_eda_queue_t *instance, void *node)
{
    CHECK(instance == &queue && irq_depth != 0);
    CHECK(vsf_eda_queue_get_cnt(instance) == size);
    if (reject_enqueue) {
        ++rejected_enqueues;
        return false;
    }
    CHECK(size < STORAGE);
    storage[(head + size) % STORAGE] = node;
    ++size;
    ++enqueues;
    return true;
}

static bool dequeue(vsf_eda_queue_t *instance, void **node)
{
    CHECK(instance == &queue && irq_depth != 0);
    CHECK(size > 0 && vsf_eda_queue_get_cnt(instance) == size);
    if (reject_dequeue) {
        ++rejected_dequeues;
        return false;
    }
    *node = storage[head];
    head = (head + 1) % STORAGE;
    --size;
    ++dequeues;
    return true;
}

static void run_command(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt != COMMAND) {
        return;
    }
    switch (command) {
    case SEND: result = vsf_eda_queue_send(&queue, sent, deadline); break;
    case RECV: result = vsf_eda_queue_recv(&queue, &received, deadline); break;
    case SEND_EX: result = vsf_eda_queue_send_ex(&queue, sent, deadline, target); break;
    case RECV_EX: result = vsf_eda_queue_recv_ex(&queue, &received, deadline, target); break;
    case CANCEL: vsf_eda_queue_cancel(&queue); break;
    case SEND_THEN_RECV:
        CHECK(vsf_eda_queue_send(&queue, sent, 0) == VSF_ERR_NONE);
        result = vsf_eda_queue_recv(&queue, &received, 0);
        break;
    default: CHECK(false);
    }
}

static void waiter_event(vsf_eda_t *eda, vsf_evt_t evt)
{
    (void)eda;
    if (evt == VSF_EVT_SYNC || evt == VSF_EVT_SYNC_CANCEL || evt == VSF_EVT_TIMER) {
        reason = waiter_sends ? vsf_eda_queue_send_get_reason(&queue, evt, sent)
                              : vsf_eda_queue_recv_get_reason(&queue, evt, &received);
        ++completions;
    }
}

static vsf_err_t call(unsigned operation, vsf_timeout_tick_t timeout)
{
    command = operation;
    deadline = timeout;
    target = timeout == 0 ? NULL : &waiter.use_as__vsf_eda_t;
    CHECK(vsf_eda_post_evt(&driver, COMMAND) == VSF_ERR_NONE);
    pump(DRIVER);
    return result;
}

static void init(unsigned limit)
{
    CHECK(size == 0 && expected_size == 0 && deferred == 0);
    capacity = limit;
    queue.op = (vsf_eda_queue_op_t){ enqueue, dequeue };
    CHECK(vsf_eda_queue_init(&queue, limit) == VSF_ERR_NONE);
    CHECK(vsf_eda_queue_get_cnt(&queue) == 0);
    completions = 0;
    reason = VSF_SYNC_FAIL;
}

static void boot(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    for (unsigned index = 0; index < EVENT_NODES; ++index) {
        __vsf_os_free_evt_node(&nodes[index]);
    }
    for (unsigned priority = 0; priority < PRIORITIES; ++priority) {
        vsf_evtq_init(&evtqs[priority]);
    }
    const vsf_kernel_cfg_t cfg = { PRIORITIES, PRIORITIES };
    vsf_kernel_init(&cfg);
    CHECK(vsf_kernel_start() == VSF_ERR_NONE);
    pump(KERNEL);
    vsf_eda_cfg_t eda_cfg = { 0 };
    eda_cfg.priority = DRIVER;
    eda_cfg.fn.evthandler = run_command;
    CHECK(vsf_eda_start(&driver, &eda_cfg) == VSF_ERR_NONE);
    eda_cfg.priority = WAITER;
    eda_cfg.fn.evthandler = waiter_event;
    CHECK(vsf_teda_start(&waiter, &eda_cfg) == VSF_ERR_NONE);
    pump(DRIVER);
    pump(WAITER);
}

static void state_matches(void)
{
    CHECK(size == expected_size && vsf_eda_queue_get_cnt(&queue) == expected_size);
    CHECK(deferred <= expected_size);
    for (unsigned index = 0; index < expected_size; ++index) {
        CHECK(storage[(head + index) % STORAGE] == oracle[index]);
    }
}

static void try_send(void *node, bool isr, bool use_ex)
{
    unsigned before = enqueues;
    sent = node;
    vsf_err_t actual = isr ? vsf_eda_queue_send_isr(&queue, node)
                          : call(use_ex ? SEND_EX : SEND, 0);
    if (expected_size == capacity) {
        CHECK(actual == VSF_ERR_NOT_READY && enqueues == before);
    } else {
        CHECK(actual == VSF_ERR_NONE && enqueues == before + 1);
        oracle[expected_size++] = node;
        deferred += isr;
    }
    state_matches();
}

static void take_expected(void)
{
    CHECK(expected_size > deferred && received == oracle[0]);
    --expected_size;
    memmove(oracle, oracle + 1, expected_size * sizeof(oracle[0]));
}

static void try_recv(bool isr, bool use_ex)
{
    unsigned before = dequeues;
    received = NULL;
    vsf_err_t actual = isr ? vsf_eda_queue_recv_isr(&queue, &received)
                          : call(use_ex ? RECV_EX : RECV, 0);
    if (expected_size == deferred) {
        CHECK(actual == VSF_ERR_NOT_READY && received == NULL && dequeues == before);
    } else {
        CHECK(actual == VSF_ERR_NONE && dequeues == before + 1);
        take_expected();
    }
    state_matches();
}

static void try_send_isr_alloc_fail(void *node)
{
    unsigned before = enqueues;
    sent = node;
    if (expected_size < capacity) {
        fail_alloc = 1;
        expected_kernel_asserts = 1;
    }
    vsf_err_t actual = vsf_eda_queue_send_isr(&queue, node);
    if (expected_size == capacity) {
        CHECK(actual == VSF_ERR_NOT_READY && enqueues == before);
    } else {
        CHECK(actual == VSF_ERR_NOT_ENOUGH_RESOURCES && enqueues == before);
        CHECK(fail_alloc == 0 && expected_kernel_asserts == 0);
        ++isr_send_notify_fails;
    }
    state_matches();
}

static void try_recv_isr_alloc_fail(void)
{
    unsigned before = dequeues;
    received = NULL;
    if (expected_size > deferred) {
        fail_alloc = 1;
        expected_kernel_asserts = 1;
    }
    vsf_err_t actual = vsf_eda_queue_recv_isr(&queue, &received);
    if (expected_size == deferred) {
        CHECK(actual == VSF_ERR_NOT_READY && received == NULL && dequeues == before);
    } else {
        CHECK(actual == VSF_ERR_NOT_ENOUGH_RESOURCES && received == NULL && dequeues == before);
        CHECK(fail_alloc == 0 && expected_kernel_asserts == 0);
        ++isr_recv_notify_fails;
    }
    state_matches();
}

static void publish(void)
{
    pump(KERNEL);
    deferred = 0;
    state_matches();
}

static void finish(vsf_sync_reason_t expected)
{
    pump(WAITER);
    CHECK(completions == 1 && reason == expected);
    advance();
    CHECK(completions == 1 && reason == expected);
    completions = 0;
}

static void directed(void)
{
    init(1);
    try_recv(false, false);
    waiter_sends = false;
    CHECK(call(RECV_EX, 2) == VSF_ERR_NOT_READY);
    try_send(payloads, true, false);
    try_send(payloads + 1, true, false);
    try_recv(true, false);
    CHECK(!runnable[WAITER]);
    publish();
    finish(VSF_SYNC_GET);
    take_expected();
    state_matches();
    CHECK(call(RECV_EX, 2) == VSF_ERR_NOT_READY);
    advance();
    finish(VSF_SYNC_TIMEOUT);
    CHECK(call(RECV_EX, -1) == VSF_ERR_NOT_READY);
    call(CANCEL, 0);
    finish(VSF_SYNC_CANCEL);
    try_send(payloads + 2, false, false);
    waiter_sends = true;
    sent = payloads + 3;
    CHECK(call(SEND_EX, 2) == VSF_ERR_NOT_READY);
    advance();
    finish(VSF_SYNC_TIMEOUT);
    CHECK(call(SEND_EX, -1) == VSF_ERR_NOT_READY);
    call(CANCEL, 0);
    finish(VSF_SYNC_CANCEL);
    try_recv(false, false);
    puts("PASS directed: full/empty, explicit EDA, ISR publish/wake, timeout/cancel TX and RX");
}

static uint32_t draw(void)
{
    random_state ^= random_state << 13;
    random_state ^= random_state >> 17;
    random_state ^= random_state << 5;
    return random_state;
}

static void random_diff(void)
{
    const uint32_t seeds[] = { 1, 0xeda12345, 0x5950, 0x9e3779b9 };
    unsigned ops[5] = { 0 };
    for (unsigned batch = 0; batch < sizeof(seeds) / sizeof(seeds[0]); ++batch) {
        seed = random_state = seeds[batch];
        for (unsigned limit = 1; limit <= STORAGE; limit *= 2) {
            init(limit);
            for (iteration = 0; iteration < 10000; ++iteration) {
                uint32_t bits = draw();
                unsigned operation = bits % 5;
                ++ops[operation];
                switch (operation) {
                case 0: try_send(payloads + (bits >> 24), false, bits & 256); break;
                case 1:
                    if ((bits & 0x3e00) == 0) {
                        try_send_isr_alloc_fail(payloads + (bits >> 24));
                    } else {
                        try_send(payloads + (bits >> 24), true, bits & 256);
                    }
                    break;
                case 2: try_recv(false, bits & 256); break;
                case 3:
                    if ((bits & 0x3e00) == 0) {
                        try_recv_isr_alloc_fail();
                    } else {
                        try_recv(true, bits & 256);
                        publish();
                    }
                    break;
                case 4: publish(); break;
                default: CHECK(false);
                }
            }
            publish();
            while (expected_size != 0) {
                try_recv(false, false);
            }
        }
        printf("PASS random seed=%u operations=40000 capacities=1,2,4,8\n", seed);
    }
    CHECK(isr_send_notify_fails > 0 && isr_recv_notify_fails > 0);
    printf("PASS differential task-send=%u isr-send=%u task-recv=%u isr-recv=%u publish=%u enqueue=%u dequeue=%u isr-send-notify-fail=%u isr-recv-notify-fail=%u\n",
           ops[0], ops[1], ops[2], ops[3], ops[4], enqueues, dequeues,
           isr_send_notify_fails, isr_recv_notify_fails);
}

static void witnesses(const char *name)
{
    init(1);
    if (strcmp(name, "enqueue-false") == 0) {
        reject_enqueue = true;
        sent = payloads;
        vsf_err_t actual = call(SEND, 0);
        CHECK(actual == VSF_ERR_NOT_READY && size == 0 && rejected_enqueues == 1);
        CHECK(vsf_eda_queue_get_cnt(&queue) == 0);
        puts("PASS enqueue-false: NOT_READY, physical=0, count=0");
    } else if (strcmp(name, "dequeue-false") == 0) {
        try_send(payloads, false, false);
        reject_dequeue = true;
        received = NULL;
        vsf_err_t actual = call(RECV, 0);
        CHECK(actual == VSF_ERR_NOT_READY && size == 1 && received == NULL && rejected_dequeues == 1);
        CHECK(vsf_eda_queue_get_cnt(&queue) == 1);
        puts("PASS dequeue-false: NOT_READY, output unchanged, physical=1, count=1");
    } else if (strcmp(name, "rx-stolen") == 0) {
        CHECK(call(RECV_EX, 2) == VSF_ERR_NOT_READY);
        sent = payloads;
        received = NULL;
        CHECK(call(SEND_THEN_RECV, 0) == VSF_ERR_NONE && received == payloads);
        pump(WAITER);
        CHECK(completions == 1 && reason == VSF_SYNC_PENDING);
        advance();
        try_send(payloads + 1, false, false);
        pump(WAITER);
        call(CANCEL, 0);
        pump(WAITER);
        CHECK(completions == 1 && reason == VSF_SYNC_PENDING);
        puts("REPRO rx-stolen: PENDING, no later timer, wake or cancel");
    } else if (strcmp(name, "tx-wake") == 0) {
        try_send(payloads, false, false);
        waiter_sends = true;
        sent = payloads + 1;
        CHECK(call(SEND_EX, 2) == VSF_ERR_NOT_READY);
        received = NULL;
        CHECK(call(RECV, 0) == VSF_ERR_NONE && received == payloads);
        pump(WAITER);
        CHECK(completions == 1 && reason == VSF_SYNC_GET && size == 1);
        CHECK(vsf_eda_queue_get_cnt(&queue) == 1 && storage[head] == payloads + 1 && sched_depth == 0);
        puts("PASS tx-wake: full -> pend sender -> receive -> wake -> sched_depth=0");
    } else if (strcmp(name, "capacity") == 0) {
        const uint_fast16_t wide = (uint_fast16_t)UINT16_MAX + 1;
        CHECK(wide > UINT16_MAX);
        CHECK(vsf_eda_queue_init(&queue, wide) == VSF_ERR_NONE);
        sent = payloads;
        CHECK(call(SEND, 0) == VSF_ERR_NOT_READY && size == 0);
        puts("REPRO capacity: init(65536) => NONE, first enqueue => NOT_READY");
    } else if (strcmp(name, "isr-notify-fail") == 0) {
        waiter_sends = false;
        CHECK(call(RECV_EX, 2) == VSF_ERR_NOT_READY);
        try_send_isr_alloc_fail(payloads);
        CHECK(!runnable[KERNEL] && !runnable[WAITER]);
        try_send(payloads + 1, true, false);
        publish();
        finish(VSF_SYNC_GET);
        take_expected();
        state_matches();

        init(2);
        try_send(payloads + 2, true, false);
        try_send_isr_alloc_fail(payloads + 3);
        publish();
        try_recv(false, false);
        CHECK(received == payloads + 2 && size == 0 && vsf_eda_queue_get_cnt(&queue) == 0);

        init(1);
        try_send(payloads + 4, false, false);
        waiter_sends = true;
        sent = payloads + 5;
        CHECK(call(SEND_EX, 2) == VSF_ERR_NOT_READY);
        try_recv_isr_alloc_fail();
        CHECK(!runnable[KERNEL] && !runnable[WAITER]);
        try_recv(true, false);
        CHECK(received == payloads + 4);
        publish();
        finish(VSF_SYNC_GET);
        oracle[expected_size++] = payloads + 5;
        state_matches();
        try_recv(false, false);
        CHECK(received == payloads + 5);

        init(1);
        waiter_sends = false;
        CHECK(call(RECV_EX, -1) == VSF_ERR_NOT_READY);
        reject_enqueue = true;
        CHECK(vsf_eda_queue_send_isr(&queue, payloads + 6) == VSF_ERR_NOT_READY);
        reject_enqueue = false;
        publish();
        CHECK(!runnable[WAITER] && size == 0 && vsf_eda_queue_get_cnt(&queue) == 0);
        call(CANCEL, 0);
        finish(VSF_SYNC_CANCEL);

        try_send(payloads + 7, false, false);
        waiter_sends = true;
        sent = payloads + 8;
        CHECK(call(SEND_EX, -1) == VSF_ERR_NOT_READY);
        reject_dequeue = true;
        received = NULL;
        CHECK(vsf_eda_queue_recv_isr(&queue, &received) == VSF_ERR_NOT_READY && received == NULL);
        reject_dequeue = false;
        publish();
        CHECK(!runnable[WAITER] && size == 1 && vsf_eda_queue_get_cnt(&queue) == 1);
        call(CANCEL, 0);
        finish(VSF_SYNC_CANCEL);
        try_recv(false, false);
        puts("PASS isr-notify-fail: send_isr/recv_isr alloc-fail rollback, publish-record match, reject op safe");
    } else {
        CHECK(false);
    }
}

int main(int argc, char **argv)
{
    boot();
    if (argc == 1) {
        directed();
        random_diff();
    } else {
        CHECK(argc == 2);
        witnesses(argv[1]);
    }
    return 0;
}
