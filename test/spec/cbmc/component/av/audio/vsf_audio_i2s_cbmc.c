/* @cbmc cfg=av unwind=4 lower_plooc=true extra_args=-std=gnu11 */
/* Direct-link CBMC proof for real VSF component/av/audio/vsf_audio.h and
 * component/av/audio/driver/i2s/vsf_audio_i2s.c:
 * proves (1) VSF_AUDIO_HZ_TO_SAMPLE_RATE(VSF_AUDIO_SAMPLE_RATE_TO_HZ(r)) == r
 * round-trip identity with zero overflow for all uint16_t r, and
 * (2) for all symbolic uint16_t sample_rate (> 0) and hw_sample_rate (0 fallback
 * and non-zero), both capture (vsf_i2s_rx_init) and playback (vsf_i2s_tx_init)
 * pass data_sample_rate == (uint32_t)sample_rate * 100u and
 * hw_sample_rate == (uint32_t)(hw != 0 ? hw : sample_rate) * 100u with zero overflow. */

#define __VSF_SIMPLE_STREAM_CLASS_INHERIT__
#define __VSF_AUDIO_CLASS_IMPLEMENT
#define __VSF_AUDIO_I2S_CLASS_INHERIT__
#define __VSF_EDA_CLASS_INHERIT__

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "service/vsf_service_cfg.h"
#include "utilities/vsf_utilities.h"

/* CBMC flattens unions into byte-extract/byte-update SAT bitvectors when a
 * struct contains both a pointer array union and function pointers. Provide an
 * ABI-identical vsf_stream_t layout without the unused terminal[2] union alias. */
#define __VSF_SIMPLE_STREAM_H__
typedef struct vsf_stream_t vsf_stream_t;
typedef struct vsf_stream_terminal_t vsf_stream_terminal_t;
typedef struct vsf_stream_op_t vsf_stream_op_t;
typedef enum vsf_stream_evt_t {
    VSF_STREAM_ON_CONNECT,
    VSF_STREAM_ON_DISCONNECT,
    VSF_STREAM_ON_IN,
    VSF_STREAM_ON_RX = VSF_STREAM_ON_IN,
    VSF_STREAM_ON_OUT,
    VSF_STREAM_ON_TX = VSF_STREAM_ON_OUT,
} vsf_stream_evt_t;
struct vsf_stream_op_t {
    void (*init)(vsf_stream_t *stream);
    void (*fini)(vsf_stream_t *stream);
    uint_fast32_t (*write)(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size);
    uint_fast32_t (*read)(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size);
    uint_fast32_t (*get_buff_length)(vsf_stream_t *stream);
    uint_fast32_t (*get_data_length)(vsf_stream_t *stream);
    uint_fast32_t (*get_avail_length)(vsf_stream_t *stream);
    uint_fast32_t (*get_wbuf)(vsf_stream_t *stream, uint8_t **ptr);
    uint_fast32_t (*get_rbuf)(vsf_stream_t *stream, uint8_t **ptr);
};
struct vsf_stream_terminal_t {
    void *param;
    void (*evthandler)(vsf_stream_t *stream, void *param, vsf_stream_evt_t evt);
    uint32_t threshold;
    bool ready;
    bool data_notified;
};
struct vsf_stream_t {
    vsf_stream_op_t const *op;
    vsf_stream_terminal_t tx;
    vsf_stream_terminal_t rx;
};
typedef struct vsf_stream_adapter_t {
    vsf_stream_t *stream_tx;
    vsf_stream_t *stream_rx;
    uint32_t threshold_tx;
    uint32_t threshold_rx;
    uint_fast32_t (*on_data)(struct vsf_stream_adapter_t *adapter, uint_fast32_t tx_data_size, uint_fast32_t rx_free_size);
} vsf_stream_adapter_t;
#define VSF_STREAM_ADAPTER_INIT(__STREAM_TX, __STREAM_RX, __THRESHOLD_TX, __THRESHOLD_RX) \
    .stream_tx = (vsf_stream_t *)(__STREAM_TX), .stream_rx = (vsf_stream_t *)(__STREAM_RX), \
    .threshold_tx = (__THRESHOLD_TX), .threshold_rx = (__THRESHOLD_RX),

extern vsf_err_t vsf_stream_init(vsf_stream_t *stream);
extern uint_fast32_t vsf_stream_write(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size);
extern uint_fast32_t vsf_stream_read(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size);
extern uint_fast32_t vsf_stream_get_buff_size(vsf_stream_t *stream);
extern uint_fast32_t vsf_stream_get_data_size(vsf_stream_t *stream);
extern uint_fast32_t vsf_stream_get_free_size(vsf_stream_t *stream);
extern uint_fast32_t vsf_stream_get_wbuf(vsf_stream_t *stream, uint8_t **ptr);
extern uint_fast32_t vsf_stream_get_rbuf(vsf_stream_t *stream, uint8_t **ptr);
extern void vsf_stream_connect_rx(vsf_stream_t *stream);
extern void vsf_stream_connect_tx(vsf_stream_t *stream);
extern void vsf_stream_disconnect_rx(vsf_stream_t *stream);
extern void vsf_stream_disconnect_tx(vsf_stream_t *stream);

#include "hal/vsf_hal.h"
#include "service/vsf_service.h"
#include "component/av/vsf_av.h"
#include "component/av/audio/driver/i2s/vsf_audio_i2s.h"

static vk_audio_i2s_dev_t *__g_cbmc_peda_dev = NULL;

#undef vsf_container_of
#define vsf_container_of(__ptr, __type, __member)                               \
    ((__type *)((uint8_t *)(__ptr) - vsf_offset_of(__type, __member)))

#undef __implement_vsf_peda1
#define __implement_vsf_peda1(__name)                                           \
    void vsf_peda_func(__name)(struct vsf_peda_local(__name) *vsf_plocal,       \
                               vsf_evt_t evt)                                   \
    {                                                                           \
        vsf_peda_param(__name) *vsf_pthis =                                     \
            (vsf_peda_param(__name) *)&__g_cbmc_peda_dev->use_as__vk_audio_dev_t;\
        VSF_UNUSED_PARAM(vsf_pthis);                                            \
        VSF_KERNEL_ASSERT(NULL != vsf_pthis || NULL != vsf_plocal);

#include "component/av/audio/driver/i2s/vsf_audio_i2s.c"

typedef struct {
    bool returned;
    uintptr_t return_val;
    struct vsf_peda_local(__vk_audio_i2s_init) init_local;
    vsf_eda_t cur_eda;
} cbmc_peda_env_t;

typedef struct {
    bool inited;
    bool tx_inited;
    bool tx_started;
    bool rx_inited;
    bool rx_started;
    uint32_t tx_init_cnt;
    uint32_t rx_init_cnt;
    vsf_i2s_cfg_t tx_cfg;
    vsf_i2s_cfg_t rx_cfg;
} cbmc_i2s_hw_t;

static cbmc_peda_env_t __g_peda;
static cbmc_i2s_hw_t __g_i2s_hw;
static uint8_t __g_stream_buf[4];
static uint32_t __g_stream_data_size;
static uint32_t __g_stream_buff_size;

static void __cbmc_env_reset(void)
{
    __g_peda.returned = false;
    __g_peda.return_val = 0u;
    __g_cbmc_peda_dev = NULL;
    __g_i2s_hw.inited = false;
    __g_i2s_hw.tx_inited = false;
    __g_i2s_hw.tx_started = false;
    __g_i2s_hw.rx_inited = false;
    __g_i2s_hw.rx_started = false;
    __g_i2s_hw.tx_init_cnt = 0u;
    __g_i2s_hw.rx_init_cnt = 0u;
    __g_stream_data_size = 0u;
    __g_stream_buff_size = sizeof(__g_stream_buf);
}

vsf_eda_t *vsf_eda_get_cur(void)
{
    return &__g_peda.cur_eda;
}

bool __vsf_eda_return(uintptr_t return_value)
{
    __g_peda.returned = true;
    __g_peda.return_val = return_value;
    return true;
}

static void __cbmc_audio_i2s_setup(vk_audio_i2s_dev_t *dev)
{
    dev->__stream[0].stream_index = 0u;
    dev->__stream[0].dir_in1out0 = 0u;
    dev->__stream[0].format.value = 0u;
    dev->__stream[0].drv = &vk_audio_i2s_stream_drv_playback;
    dev->__stream[0].dev = &dev->use_as__vk_audio_dev_t;
    dev->__stream[1].stream_index = 1u;
    dev->__stream[1].dir_in1out0 = 1u;
    dev->__stream[1].format.value = 0u;
    dev->__stream[1].drv = &vk_audio_i2s_stream_drv_capture;
    dev->__stream[1].dev = &dev->use_as__vk_audio_dev_t;
    dev->stream_num = 2u;
    dev->stream = dev->__stream;
}

vsf_err_t vk_audio_init(vk_audio_dev_t *pthis)
{
    vsf_err_t err = VSF_ERR_NONE;
    __CPROVER_assert((pthis != NULL) && (pthis->drv != NULL) && (pthis->drv->init != NULL), "vk_audio_init valid");
    __g_peda.returned = false;
    __g_peda.return_val = 0u;
    __g_cbmc_peda_dev = (vk_audio_i2s_dev_t *)pthis;
    vsf_peda_func(__vk_audio_i2s_init)(&__g_peda.init_local, VSF_EVT_INIT);
    if (__g_peda.returned) {
        err = (vsf_err_t)__g_peda.return_val;
    }
    return err;
}

vsf_err_t vk_audio_start(vk_audio_dev_t *pthis, uint_fast8_t stream_idx,
                         vsf_stream_t *stream, vk_audio_format_t *format)
{
    vk_audio_i2s_dev_t *idev = (vk_audio_i2s_dev_t *)pthis;
    __CPROVER_assert((pthis != NULL) && (stream != NULL) && (format != NULL), "vk_audio_start valid");
    __CPROVER_assert(stream_idx < pthis->stream_num, "vk_audio_start idx in bounds");
    vk_audio_stream_t *audio_stream = &idev->__stream[stream_idx];
    audio_stream->stream = stream;
    audio_stream->format = *format;

    __g_peda.returned = false;
    __g_peda.return_val = 0u;
    __g_cbmc_peda_dev = idev;
    if (audio_stream->dir_in1out0) {
        struct vsf_peda_local(__vk_audio_i2s_capture_start) local = {
            .audio_stream = audio_stream,
        };
        vsf_peda_func(__vk_audio_i2s_capture_start)(&local, VSF_EVT_INIT);
    } else {
        struct vsf_peda_local(__vk_audio_i2s_playback_start) local = {
            .audio_stream = audio_stream,
        };
        vsf_peda_func(__vk_audio_i2s_playback_start)(&local, VSF_EVT_INIT);
    }
    return __g_peda.returned ? (vsf_err_t)__g_peda.return_val : VSF_ERR_NONE;
}

vsf_err_t vk_audio_stop(vk_audio_dev_t *pthis, uint_fast8_t stream_idx)
{
    vk_audio_i2s_dev_t *idev = (vk_audio_i2s_dev_t *)pthis;
    __CPROVER_assert((pthis != NULL) && (stream_idx < pthis->stream_num), "vk_audio_stop valid");
    vk_audio_stream_t *audio_stream = &idev->__stream[stream_idx];
    __g_peda.returned = false;
    __g_peda.return_val = 0u;
    __g_cbmc_peda_dev = idev;
    if (audio_stream->dir_in1out0) {
        struct vsf_peda_local(__vk_audio_i2s_capture_stop) local = {
            .audio_stream = audio_stream,
        };
        vsf_peda_func(__vk_audio_i2s_capture_stop)(&local, VSF_EVT_INIT);
    } else {
        struct vsf_peda_local(__vk_audio_i2s_playback_stop) local = {
            .audio_stream = audio_stream,
        };
        vsf_peda_func(__vk_audio_i2s_playback_stop)(&local, VSF_EVT_INIT);
    }
    return __g_peda.returned ? (vsf_err_t)__g_peda.return_val : VSF_ERR_NONE;
}

vsf_err_t vsf_stream_init(vsf_stream_t *stream)
{
    stream->tx.evthandler = NULL;
    stream->tx.param = NULL;
    stream->tx.ready = false;
    stream->tx.data_notified = false;
    stream->rx.evthandler = NULL;
    stream->rx.param = NULL;
    stream->rx.ready = false;
    stream->rx.data_notified = false;
    return VSF_ERR_NONE;
}

void vsf_stream_connect_tx(vsf_stream_t *stream)
{
    stream->tx.ready = true;
    if (stream->rx.ready && (stream->tx.evthandler != NULL)) {
        __vk_audio_i2s_stream_evthandler(stream, stream->tx.param, VSF_STREAM_ON_CONNECT);
    }
}

void vsf_stream_connect_rx(vsf_stream_t *stream)
{
    stream->rx.ready = true;
    if (stream->tx.ready && (stream->rx.evthandler != NULL)) {
        __vk_audio_i2s_stream_evthandler(stream, stream->rx.param, VSF_STREAM_ON_CONNECT);
    }
}

void vsf_stream_disconnect_tx(vsf_stream_t *stream)
{
    if (stream->rx.ready && (stream->rx.evthandler != NULL)) {
        __vk_audio_i2s_stream_evthandler(stream, stream->rx.param, VSF_STREAM_ON_DISCONNECT);
    }
    stream->tx.ready = false;
}

void vsf_stream_disconnect_rx(vsf_stream_t *stream)
{
    if (stream->tx.ready && (stream->tx.evthandler != NULL)) {
        __vk_audio_i2s_stream_evthandler(stream, stream->tx.param, VSF_STREAM_ON_DISCONNECT);
    }
    stream->rx.ready = false;
}

uint_fast32_t vsf_stream_get_buff_size(vsf_stream_t *stream)
{
    (void)stream;
    return __g_stream_buff_size;
}

uint_fast32_t vsf_stream_get_data_size(vsf_stream_t *stream)
{
    (void)stream;
    return __g_stream_data_size;
}

uint_fast32_t vsf_stream_get_free_size(vsf_stream_t *stream)
{
    (void)stream;
    return __g_stream_buff_size - __g_stream_data_size;
}

uint_fast32_t vsf_stream_get_wbuf(vsf_stream_t *stream, uint8_t **ptr)
{
    (void)stream;
    if (ptr != NULL) {
        *ptr = __g_stream_buf;
    }
    return __g_stream_buff_size - __g_stream_data_size;
}

uint_fast32_t vsf_stream_get_rbuf(vsf_stream_t *stream, uint8_t **ptr)
{
    (void)stream;
    if (ptr != NULL) {
        *ptr = __g_stream_buf;
    }
    return __g_stream_data_size;
}

uint_fast32_t vsf_stream_read(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size)
{
    (void)stream;
    (void)buf;
    uint_fast32_t n = (size < __g_stream_data_size) ? size : __g_stream_data_size;
    __g_stream_data_size -= (uint32_t)n;
    return n;
}

uint_fast32_t vsf_stream_write(vsf_stream_t *stream, uint8_t *buf, uint_fast32_t size)
{
    (void)buf;
    uint32_t avail = __g_stream_buff_size - __g_stream_data_size;
    uint32_t n = (size < avail) ? (uint32_t)size : avail;
    __g_stream_data_size += n;
    if (stream->rx.ready && (stream->rx.evthandler != NULL)) {
        __vk_audio_i2s_stream_evthandler(stream, stream->rx.param, VSF_STREAM_ON_IN);
    }
    return n;
}

vsf_err_t vsf_i2s_init(vsf_i2s_t *i2s_ptr, vsf_i2s_cfg_t *cfg_ptr)
{
    __CPROVER_assert(i2s_ptr != NULL, "vsf_i2s_init non-null");
    (void)cfg_ptr;
    __g_i2s_hw.inited = true;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_i2s_tx_init(vsf_i2s_t *i2s_ptr, vsf_i2s_cfg_t *cfg_ptr)
{
    __CPROVER_assert((i2s_ptr != NULL) && (cfg_ptr != NULL), "vsf_i2s_tx_init non-null");
    __g_i2s_hw.tx_cfg = *cfg_ptr;
    __g_i2s_hw.tx_inited = true;
    __g_i2s_hw.tx_init_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_i2s_tx_start(vsf_i2s_t *i2s_ptr)
{
    __CPROVER_assert((i2s_ptr != NULL) && __g_i2s_hw.tx_inited, "vsf_i2s_tx_start after init");
    __g_i2s_hw.tx_started = true;
    return VSF_ERR_NONE;
}

void vsf_i2s_tx_fini(vsf_i2s_t *i2s_ptr)
{
    __CPROVER_assert(i2s_ptr != NULL, "vsf_i2s_tx_fini non-null");
    __g_i2s_hw.tx_started = false;
    __g_i2s_hw.tx_inited = false;
}

vsf_err_t vsf_i2s_rx_init(vsf_i2s_t *i2s_ptr, vsf_i2s_cfg_t *cfg_ptr)
{
    __CPROVER_assert((i2s_ptr != NULL) && (cfg_ptr != NULL), "vsf_i2s_rx_init non-null");
    __g_i2s_hw.rx_cfg = *cfg_ptr;
    __g_i2s_hw.rx_inited = true;
    __g_i2s_hw.rx_init_cnt++;
    return VSF_ERR_NONE;
}

vsf_err_t vsf_i2s_rx_start(vsf_i2s_t *i2s_ptr)
{
    __CPROVER_assert((i2s_ptr != NULL) && __g_i2s_hw.rx_inited, "vsf_i2s_rx_start after init");
    __g_i2s_hw.rx_started = true;
    return VSF_ERR_NONE;
}

void vsf_i2s_rx_fini(vsf_i2s_t *i2s_ptr)
{
    __CPROVER_assert(i2s_ptr != NULL, "vsf_i2s_rx_fini non-null");
    __g_i2s_hw.rx_started = false;
    __g_i2s_hw.rx_inited = false;
}

static uint16_t __nondet_u16(void)
{
    uint16_t v;
    __CPROVER_havoc_object(&v);
    return v;
}

static void __verify_macro_roundtrip(void)
{
    uint16_t r = __nondet_u16();
    uint32_t hz = VSF_AUDIO_SAMPLE_RATE_TO_HZ(r);
    uint64_t expected_hz = (uint64_t)r * 100ULL;

    __CPROVER_assert((uint64_t)hz == expected_hz, "TO_HZ matches 64-bit product with zero overflow");
    __CPROVER_assert(hz / VSF_AUDIO_SAMPLE_RATE_UNIT_HZ == (uint32_t)r, "TO_HZ divisible without wrap");
    __CPROVER_assert(VSF_AUDIO_HZ_TO_SAMPLE_RATE(hz) == r, "HZ_TO_SAMPLE_RATE(TO_HZ(r)) == r");
}

static void __verify_capture_sample_rate(void)
{
    __cbmc_env_reset();

    uint16_t sample_rate = __nondet_u16();
    uint16_t hw_sample_rate = __nondet_u16();
    __CPROVER_assume(sample_rate > 0u);

    vsf_i2s_t hw_i2s = { .id = 1u };
    vk_audio_i2s_dev_t idev = {
        .drv = &vk_audio_i2s_drv,
        .i2s = &hw_i2s,
        .i2s_mode = VSF_I2S_MODE_MASTER | VSF_I2S_STANDARD_PHILIPS,
    };
    __cbmc_audio_i2s_setup(&idev);
    __CPROVER_assert(vk_audio_init(&idev.use_as__vk_audio_dev_t) == VSF_ERR_NONE, "capture vk_audio_init");
    __CPROVER_assert(__g_i2s_hw.inited && (idev.use_as__vk_audio_dev_t.stream_num == 2u), "capture audio i2s inited");

    vsf_stream_t cstream = { 0 };
    vsf_stream_init(&cstream);
    vsf_stream_connect_rx(&cstream);

    vk_audio_format_t cfmt = {
        .datatype.value = VSF_AUDIO_DATA_TYPE_LES16,
        .channel_num = 2u,
        .sample_rate = sample_rate,
    };
    idev.capture.hw_sample_rate = hw_sample_rate;

    __CPROVER_assert(vk_audio_start(&idev.use_as__vk_audio_dev_t, 1u, &cstream, &cfmt) == VSF_ERR_NONE,
                     "capture vk_audio_start");
    __CPROVER_assert(__g_i2s_hw.rx_inited && __g_i2s_hw.rx_started && (__g_i2s_hw.rx_init_cnt == 1u),
                     "capture reached vsf_i2s_rx_init");

    uint16_t expected_hw = (hw_sample_rate != 0u) ? hw_sample_rate : sample_rate;
    uint32_t expected_data_hz = (uint32_t)sample_rate * 100u;
    uint32_t expected_hw_hz = (uint32_t)expected_hw * 100u;
    __CPROVER_assert((uint64_t)__g_i2s_hw.rx_cfg.data_sample_rate == (uint64_t)sample_rate * 100ULL,
                     "capture data_sample_rate no overflow");
    __CPROVER_assert((uint64_t)__g_i2s_hw.rx_cfg.hw_sample_rate == (uint64_t)expected_hw * 100ULL,
                     "capture hw_sample_rate no overflow");
    __CPROVER_assert(__g_i2s_hw.rx_cfg.data_sample_rate == expected_data_hz,
                     "capture data_sample_rate == sample_rate * 100u");
    __CPROVER_assert(__g_i2s_hw.rx_cfg.hw_sample_rate == expected_hw_hz,
                     "capture hw_sample_rate == (hw != 0 ? hw : sample_rate) * 100u");
    __CPROVER_assert(vk_audio_stop(&idev.use_as__vk_audio_dev_t, 1u) == VSF_ERR_NONE, "capture stop");
}

static void __verify_playback_sample_rate(void)
{
    __cbmc_env_reset();

    uint16_t sample_rate = __nondet_u16();
    uint16_t hw_sample_rate = __nondet_u16();
    __CPROVER_assume(sample_rate > 0u);

    vsf_i2s_t hw_i2s = { .id = 2u };
    vk_audio_i2s_dev_t idev = {
        .drv = &vk_audio_i2s_drv,
        .i2s = &hw_i2s,
        .i2s_mode = VSF_I2S_MODE_MASTER | VSF_I2S_STANDARD_PHILIPS,
    };
    __cbmc_audio_i2s_setup(&idev);
    __CPROVER_assert(vk_audio_init(&idev.use_as__vk_audio_dev_t) == VSF_ERR_NONE, "playback vk_audio_init");
    __CPROVER_assert(__g_i2s_hw.inited && (idev.use_as__vk_audio_dev_t.stream_num == 2u), "playback audio i2s inited");

    vsf_stream_t pstream = { 0 };
    vsf_stream_init(&pstream);
    vsf_stream_connect_tx(&pstream);

    vk_audio_format_t pfmt = {
        .datatype.value = VSF_AUDIO_DATA_TYPE_LES16,
        .channel_num = 2u,
        .sample_rate = sample_rate,
    };
    idev.playback.hw_sample_rate = hw_sample_rate;

    __CPROVER_assert(vk_audio_start(&idev.use_as__vk_audio_dev_t, 0u, &pstream, &pfmt) == VSF_ERR_NONE,
                     "playback vk_audio_start");
    uint8_t zeros[4] = { 0 };
    __CPROVER_assert(vsf_stream_write(&pstream, zeros, sizeof(zeros)) == (uint_fast32_t)sizeof(zeros),
                     "playback stream write fills buffer");
    __CPROVER_assert(__g_i2s_hw.tx_inited && __g_i2s_hw.tx_started && (__g_i2s_hw.tx_init_cnt == 1u),
                     "playback reached vsf_i2s_tx_init");

    uint16_t expected_hw = (hw_sample_rate != 0u) ? hw_sample_rate : sample_rate;
    uint32_t expected_data_hz = (uint32_t)sample_rate * 100u;
    uint32_t expected_hw_hz = (uint32_t)expected_hw * 100u;
    __CPROVER_assert((uint64_t)__g_i2s_hw.tx_cfg.data_sample_rate == (uint64_t)sample_rate * 100ULL,
                     "playback data_sample_rate no overflow");
    __CPROVER_assert((uint64_t)__g_i2s_hw.tx_cfg.hw_sample_rate == (uint64_t)expected_hw * 100ULL,
                     "playback hw_sample_rate no overflow");
    __CPROVER_assert(__g_i2s_hw.tx_cfg.data_sample_rate == expected_data_hz,
                     "playback data_sample_rate == sample_rate * 100u");
    __CPROVER_assert(__g_i2s_hw.tx_cfg.hw_sample_rate == expected_hw_hz,
                     "playback hw_sample_rate == (hw != 0 ? hw : sample_rate) * 100u");
    __CPROVER_assert(vk_audio_stop(&idev.use_as__vk_audio_dev_t, 0u) == VSF_ERR_NONE, "playback stop");
}

int main(void)
{
    __verify_macro_roundtrip();
    __verify_capture_sample_rate();
    __verify_playback_sample_rate();
    return 0;
}
