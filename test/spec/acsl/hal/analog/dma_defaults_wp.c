#define VSF_ACSL_COUNT_ASSERTS 1

#include "hal/driver/driver.h"

typedef vsf_dma_t hal_proof_dma_t;
#define VSF_DMA_CFG_IMP_PREFIX hal_proof
#define VSF_DMA_CFG_IMP_UPCASE_PREFIX HAL_PROOF
#define VSF_DMA_CFG_IMP_EXTERN_OP DISABLED

/*@
    assigns \nothing;
    ensures irq_mask: \result.irq_mask == VSF_DMA_IRQ_ALL_BITS_MASK;
    ensures channel_count: \result.channel_count == 8;
    ensures irq_count: \result.irq_count == 8;
    ensures supported_modes: \result.supported_modes == VSF_DMA_MODE_ALL_BITS_MASK;
    ensures max_transfer_count: \result.max_transfer_count == 4294967295;
    ensures addr_alignment: \result.addr_alignment == 1;
    ensures support_scatter_gather: \result.support_scatter_gather == 0;
*/
vsf_dma_capability_t hal_proof_dma_capability(hal_proof_dma_t * dma_ptr);

/*@
    requires dma_ptr != \null;
    requires vsf_acsl_assert_count == 0;
    assigns vsf_acsl_assert_count;
    ensures unsupported_assert: vsf_acsl_assert_count == 1;
    ensures unsupported_return: \result == VSF_ERR_NOT_SUPPORT;
*/
vsf_err_t hal_proof_dma_ctrl(hal_proof_dma_t * dma_ptr, vsf_dma_ctrl_t ctrl, void * param);

/*@
    requires dma_ptr != \null;
    requires cfg_ptr != \null;
    requires vsf_acsl_assert_count == 0;
    assigns vsf_acsl_assert_count;
    ensures unsupported_assert: vsf_acsl_assert_count == 1;
    ensures unsupported_return: \result == VSF_ERR_NOT_SUPPORT;
*/
vsf_err_t hal_proof_dma_get_configuration(hal_proof_dma_t * dma_ptr, vsf_dma_cfg_t * cfg_ptr);

/*@
    requires dma_ptr != \null;
    requires cfg_ptr != \null;
    requires vsf_acsl_assert_count == 0;
    assigns vsf_acsl_assert_count;
    ensures unsupported_assert: vsf_acsl_assert_count == 1;
    ensures unsupported_return: \result == VSF_ERR_NOT_SUPPORT;
*/
vsf_err_t hal_proof_dma_channel_get_configuration(hal_proof_dma_t *dma_ptr, uint8_t channel, vsf_dma_channel_cfg_t *cfg_ptr);

/*@
    requires vsf_acsl_assert_count == 0;
    assigns vsf_acsl_assert_count;
    ensures assert_count: vsf_acsl_assert_count == (dma_ptr == \null ? 1 : 0) + (sg_desc_ptr == \null ? 1 : 0) + (sg_count == 0 ? 1 : 0);
    ensures result_code: \result == (dma_ptr == \null || sg_desc_ptr == \null || sg_count == 0 ? VSF_ERR_INVALID_PARAMETER : VSF_ERR_NOT_SUPPORT);
*/
vsf_err_t hal_proof_dma_channel_sg_config_desc(hal_proof_dma_t * dma_ptr, uint8_t channel, vsf_dma_isr_t isr, vsf_dma_channel_sg_desc_t * sg_desc_ptr, uint32_t sg_count);

/*@
    requires vsf_acsl_assert_count == 0;
    assigns vsf_acsl_assert_count;
    ensures assert_count: vsf_acsl_assert_count == (dma_ptr == \null ? 1 : 0);
    ensures result_code: \result == (dma_ptr == \null ? VSF_ERR_INVALID_PARAMETER : VSF_ERR_NOT_SUPPORT);
*/
vsf_err_t hal_proof_dma_channel_sg_start(hal_proof_dma_t * dma_ptr, uint8_t channel);

#include "hal/driver/common/dma/dma_template.inc"
