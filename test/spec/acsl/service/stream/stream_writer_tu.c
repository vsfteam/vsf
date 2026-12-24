#include "vsf_acsl_stream_cfg.h"
#include "hal/arch/vsf_arch.h"

#define __VSF_STREAM_WRITER_CLASS_IMPLEMENT
#include "service/stream/vsf_stream_base.h"
#include "service/stream/vsf_stream_writer.h"

#undef class_internal
#define class_internal(__src, __des, __type)                                    \
    __type *(__des) = (__type *)(__src)

bool acsl_tx_has_pbuf;
vsf_pbuf_t acsl_tx_pbuf;

#include "service/stream/vsf_stream_writer.c"
