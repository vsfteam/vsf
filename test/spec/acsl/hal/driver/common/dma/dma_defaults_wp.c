/* @acsl-json {"unit": "analog_defaults_dma", "description": "DMA template default WP/RTE", "mode": "wp", "wp_args": ["-wp-rte", "-wp-model", "Typed"], "functions": ["hal_proof_dma_capability", "hal_proof_dma_ctrl", "hal_proof_dma_get_configuration", "hal_proof_dma_channel_get_configuration", "hal_proof_dma_channel_sg_config_desc", "hal_proof_dma_channel_sg_start"], "provers": "qed,alt-ergo,z3", "timeout": 8} */
#define VSF_ACSL_COUNT_ASSERTS 1

#include "hal/driver/driver.h"

typedef vsf_dma_t hal_proof_dma_t;
#define VSF_DMA_CFG_IMP_PREFIX hal_proof
#define VSF_DMA_CFG_IMP_UPCASE_PREFIX HAL_PROOF
#define VSF_DMA_CFG_IMP_EXTERN_OP DISABLED

/* Inline ACSL contracts live in source/hal/driver/common/dma/dma_template.inc */
#include "hal/driver/common/dma/dma_template.inc"
