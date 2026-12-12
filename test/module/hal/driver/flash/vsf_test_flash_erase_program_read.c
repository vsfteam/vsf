/*****************************************************************************
 *   Copyright(C)2009-2024 by VSF Team                                       *
 *                                                                           *
 *  Licensed under the Apache License, Version 2.0 (the "License");          *
 *  you may not use this file except in compliance with the License.         *
 *  You may obtain a copy of the License at                                  *
 *                                                                           *
 *     http://www.apache.org/licenses/LICENSE-2.0                            *
 *                                                                           *
 *  Unless required by applicable law or agreed to in writing, software      *
 *  distributed under the License is distributed on an "AS IS" BASIS,        *
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. *
 *  See the License for the specific language governing permissions and      *
 *  limitations under the License.                                           *
 *                                                                           *
 *****************************************************************************/

/*============================ INCLUDES ======================================*/

#include "vsf_test_flash_erase_program_read.h"

#include <string.h>

/*============================ EMBEDDED SUITE ==============================*/

#if VSF_TEST_FLASH_ERASE_PROGRAM_READ_ENABLE == ENABLED

static const vsf_test_flash_erase_program_read_params_t __vsf_test_flash_epr_params[VSF_TEST_FLASH_ERASE_PROGRAM_READ_CASE_COUNT] = {
    VSF_TEST_FLASH_ERASE_PROGRAM_READ_PARAMS_INIT,
};

const vsf_test_suite_t vsf_test_flash_erase_program_read = {
    .name          = "flash_erase_program_read",
    .tags          = "hal,flash,l1",
    .cap_req       = "hal.flash",
    .exec_mode     = VSF_TEST_EXEC_SYNC,
    .case_count    = VSF_TEST_FLASH_ERASE_PROGRAM_READ_CASE_COUNT,
    .params_stride = sizeof(vsf_test_flash_erase_program_read_params_t),
    .timeout_ms    = VSF_TEST_FLASH_ERASE_PROGRAM_READ_SUITE_TIMEOUT_MS,
    .params_table  = __vsf_test_flash_epr_params,
    .run_fn        = vsf_test_flash_erase_program_read_run,
    .needs_ready   = 0u,
};
VSF_TEST_SUITE_REGISTER(vsf_test_flash_erase_program_read);

#endif

/*============================ LOCAL VARIABLES ===============================*/

#if VSF_TEST_FLASH_ERASE_PROGRAM_READ_ENABLE == ENABLED

static vsf_test_flash_erase_program_read_data_t __vsf_test_flash_epr_data;

/*============================ IMPLEMENTATION ================================*/

void vsf_test_flash_erase_program_read_run(vsf_test_ctx_t *ctx, uint16_t case_idx, const void *inst, const char *kv)
{
    VSF_UNUSED_PARAM(kv);

    const vsf_test_flash_erase_program_read_params_t *p = (const vsf_test_flash_erase_program_read_params_t *)ctx->params;
    const vsf_test_inst_t *test_inst = (const vsf_test_inst_t *)inst;
    VSF_TEST_ASSERT(p != NULL);
    VSF_TEST_ASSERT(test_inst != NULL);
    VSF_TEST_ASSERT(test_inst->handle != NULL);
    vsf_flash_t *flash = (vsf_flash_t *)test_inst->handle;
    uint32_t offset = p->offset;
    uint32_t size = p->size;

    VSF_TEST_TRACE_INFO("flash_erase_program_read:start (case=%u)" VSF_TRACE_CFG_LINEEND,
                        (unsigned)case_idx);

    if (size == 0) {
        VSF_TEST_TRACE_ERROR("flash_erase_program_read:invalid size=%u" VSF_TRACE_CFG_LINEEND,
                             (unsigned)size);
    }
    VSF_TEST_ASSERT(size > 0);
    VSF_TEST_ASSERT(size <= sizeof(__vsf_test_flash_epr_data.write_buf));

    vsf_flash_capability_t cap = vsf_flash_capability(flash);
    if (cap.erase_sector_size == 0) {
        VSF_TEST_TRACE_ERROR("flash_erase_program_read:erase_sector_size is 0 (value=%u)" VSF_TRACE_CFG_LINEEND,
                             (unsigned)cap.erase_sector_size);
    }
    VSF_TEST_ASSERT(cap.erase_sector_size > 0);
    if (cap.write_sector_size == 0) {
        VSF_TEST_TRACE_ERROR("flash_erase_program_read:write_sector_size is 0 (value=%u)" VSF_TRACE_CFG_LINEEND,
                             (unsigned)cap.write_sector_size);
    }
    VSF_TEST_ASSERT(cap.write_sector_size > 0);

    /* Align offset and size to sector boundaries. */
    uint32_t erase_offset = offset & ~(cap.erase_sector_size - 1);
    uint32_t erase_end    = (offset + size + cap.erase_sector_size - 1)
                          & ~(cap.erase_sector_size - 1);
    uint32_t erase_size   = erase_end - erase_offset;
    if (erase_size == 0) {
        erase_size = cap.erase_sector_size;
    }

    /* Init flash. */
    VSF_TEST_TRACE_DEBUG("flash_erase_program_read:init" VSF_TRACE_CFG_LINEEND);
    vsf_err_t err = vsf_flash_init(flash, &(vsf_flash_cfg_t){
        .isr = {
            .handler_fn = NULL,
            .target_ptr = NULL,
            .prio       = VSF_TEST_FLASH_ERASE_PROGRAM_READ_PRIO,
        },
    });
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("flash_erase_program_read:vsf_flash_init failed (err=%d)" VSF_TRACE_CFG_LINEEND, (int)err);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);
    while (fsm_rt_cpl != vsf_flash_enable(flash)) {
    }

    /* Prepare test pattern. */
    VSF_TEST_TRACE_DEBUG("flash_erase_program_read:prepare pattern offset=%lu size=%lu"
                         VSF_TRACE_CFG_LINEEND,
                         (unsigned long)offset, (unsigned long)size);
    for (uint32_t i = 0; i < size; i++) {
        __vsf_test_flash_epr_data.write_buf[i] = (uint8_t)(VSF_TEST_FLASH_ERASE_PROGRAM_READ_PATTERN_BYTE + i);
    }

    /* Phase 1: Erase target region. */
    VSF_TEST_TRACE_DEBUG("flash_erase_program_read:erase offset=%lu size=%lu"
                         VSF_TRACE_CFG_LINEEND,
                         (unsigned long)erase_offset, (unsigned long)erase_size);
    err = vsf_flash_erase_multi_sector(flash, erase_offset, erase_size);
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("flash_erase_program_read:vsf_flash_erase_multi_sector failed (err=%d) (offset=%lu size=%lu)"
                             VSF_TRACE_CFG_LINEEND, (int)err, (unsigned long)erase_offset, (unsigned long)erase_size);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);

    /* Phase 2: Read back to verify erase (should be all 0xFF). */
    VSF_TEST_TRACE_DEBUG("flash_erase_program_read:read-back verify erase offset=%lu size=%lu"
                         VSF_TRACE_CFG_LINEEND,
                         (unsigned long)offset, (unsigned long)size);
    err = vsf_flash_read_multi_sector(flash, offset, __vsf_test_flash_epr_data.read_buf, size);
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("flash_erase_program_read:vsf_flash_read_multi_sector failed (err=%d) (offset=%lu size=%lu)"
                             VSF_TRACE_CFG_LINEEND, (int)err, (unsigned long)offset, (unsigned long)size);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);
    for (uint32_t i = 0; i < size; i++) {
        if (__vsf_test_flash_epr_data.read_buf[i] != VSF_TEST_FLASH_ERASE_EXPECTED_VALUE) {
            VSF_TEST_TRACE_ERROR("flash_erase_program_read:erase verify mismatch at offset=%lu (expected=0xFF actual=0x%02x)"
                                 VSF_TRACE_CFG_LINEEND,
                                 (unsigned long)i,
                                 __vsf_test_flash_epr_data.read_buf[i]);
        }
        VSF_TEST_ASSERT(__vsf_test_flash_epr_data.read_buf[i] == 0xFF);
    }

    /* Phase 3: Program test pattern. */
    VSF_TEST_TRACE_DEBUG("flash_erase_program_read:program offset=%lu size=%lu"
                         VSF_TRACE_CFG_LINEEND,
                         (unsigned long)offset, (unsigned long)size);
    err = vsf_flash_write_multi_sector(flash, offset, __vsf_test_flash_epr_data.write_buf, size);
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("flash_erase_program_read:vsf_flash_write_multi_sector failed (err=%d) (offset=%lu size=%lu)"
                             VSF_TRACE_CFG_LINEEND, (int)err, (unsigned long)offset, (unsigned long)size);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);

    /* Phase 4: Read back and verify. */
    VSF_TEST_TRACE_DEBUG("flash_erase_program_read:read-back verify data offset=%lu size=%lu"
                         VSF_TRACE_CFG_LINEEND,
                         (unsigned long)offset, (unsigned long)size);
    err = vsf_flash_read_multi_sector(flash, offset, __vsf_test_flash_epr_data.read_buf, size);
    if (err != VSF_ERR_NONE) {
        VSF_TEST_TRACE_ERROR("flash_erase_program_read:vsf_flash_read_multi_sector failed (err=%d) (offset=%lu size=%lu)"
                             VSF_TRACE_CFG_LINEEND, (int)err, (unsigned long)offset, (unsigned long)size);
    }
    VSF_TEST_ASSERT_ERR_NONE(err);
    for (uint32_t i = 0; i < size; i++) {
        if (__vsf_test_flash_epr_data.read_buf[i] != __vsf_test_flash_epr_data.write_buf[i]) {
            VSF_TEST_TRACE_ERROR("flash_erase_program_read:data mismatch at offset=%lu (expected=0x%02x actual=0x%02x)"
                                 VSF_TRACE_CFG_LINEEND,
                                 (unsigned long)i,
                                 __vsf_test_flash_epr_data.write_buf[i],
                                 __vsf_test_flash_epr_data.read_buf[i]);
        }
        VSF_TEST_ASSERT(__vsf_test_flash_epr_data.read_buf[i] == __vsf_test_flash_epr_data.write_buf[i]);
    }

    VSF_TEST_TRACE_INFO("flash_erase_program_read:pass offset=%lu size=%lu" VSF_TRACE_CFG_LINEEND,
                        (unsigned long)offset, (unsigned long)size);

    while (fsm_rt_cpl != vsf_flash_disable(flash)) {
    }
    vsf_flash_fini(flash);
}

#endif /* VSF_TEST_FLASH_ERASE_PROGRAM_READ_ENABLE == ENABLED */

/* EOF */

