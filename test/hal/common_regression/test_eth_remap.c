#include "hal/driver/driver.h"
#include <stdio.h>
#include <string.h>

typedef struct vsf_remapped_eth_t {
    vsf_eth_t use_as__vsf_eth_t;
} vsf_remapped_eth_t;

#define VSF_ETH_CFG_IMP_PREFIX                          vsf_remapped
#define VSF_ETH_CFG_IMP_UPCASE_PREFIX                   VSF_REMAPPED
#define VSF_ETH_CFG_IMP_REMAP_PREFIX                    vsf
#define VSF_ETH_CFG_IMP_EXTERN_OP                       DISABLED
#include "hal/driver/common/eth/eth_template.inc"

#ifdef VSF_ETH_CFG_IMP_REMAP_PREFIX
#   error "VSF_ETH_CFG_IMP_REMAP_PREFIX was not undefined after eth_template.inc"
#endif

static vsf_eth_irq_mask_t s_cleared = (vsf_eth_irq_mask_t)0;
static vsf_eth_phy_mode_t s_phy_mode = (vsf_eth_phy_mode_t)0;

static vsf_eth_irq_mask_t mock_irq_clear(vsf_eth_t *e, vsf_eth_irq_mask_t m)
{
    (void)e;
    s_cleared = m;
    return m;
}

static vsf_err_t mock_phy_set_mode(vsf_eth_t *e, vsf_eth_phy_mode_t m)
{
    (void)e;
    s_phy_mode = m;
    return VSF_ERR_NONE;
}

static vsf_err_t mock_phy_get_link(vsf_eth_t *e, vsf_eth_phy_mode_t *m)
{
    (void)e;
    *m = s_phy_mode;
    return VSF_ERR_NONE;
}

int main(void)
{
    vsf_eth_op_t op;
    memset(&op, 0, sizeof(op));
    op.irq_clear = mock_irq_clear;
    op.phy_set_mode = mock_phy_set_mode;
    op.phy_get_link_status = mock_phy_get_link;

    vsf_remapped_eth_t dev;
    memset(&dev, 0, sizeof(dev));
    dev.use_as__vsf_eth_t.op = &op;

    vsf_eth_irq_mask_t m = vsf_remapped_eth_irq_clear(&dev, VSF_ETH_IRQ_MASK_TX_COMPLETE);
    vsf_remapped_eth_phy_set_mode(&dev, VSF_ETH_PHY_MODE_SPEED_100M | VSF_ETH_PHY_MODE_DUPLEX_FULL);
    vsf_eth_phy_mode_t got = (vsf_eth_phy_mode_t)0;
    vsf_remapped_eth_phy_get_link_status(&dev, &got);

    if (m != VSF_ETH_IRQ_MASK_TX_COMPLETE || s_cleared != VSF_ETH_IRQ_MASK_TX_COMPLETE ||
        got != (VSF_ETH_PHY_MODE_SPEED_100M | VSF_ETH_PHY_MODE_DUPLEX_FULL)) {
        fprintf(stderr, "FAIL eth_remap: m=0x%x got=0x%x\n", (unsigned)m, (unsigned)got);
        return 1;
    }
    printf("PASS eth_remap\n");
    return 0;
}
