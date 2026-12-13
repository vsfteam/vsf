#define main vsf_spi_regression_main
#include "test_fifo2req_spi.c"
#undef main

int main(int argc, char **argv)
{
    if (argc != 2) {
        return 2;
    }
    bool complete = strcmp(argv[1], "complete") == 0;
    bool pending_rx = strcmp(argv[1], "pending-rx") == 0;
    if (!complete && !pending_rx && strcmp(argv[1], "pending-tx") != 0) {
        return 2;
    }
    mock_spi_t hw;
    vsf_fifo2req_spi_t adapter;
    cb_ctx_t ctx;
    setup_f2r(&hw, &adapter, &ctx);
    vsf_spi_t *spi = &adapter.use_as__vsf_spi_t;
    uint8_t tx_a = 0x11, rx_a = 0, tx_b = 0xA5, rx_b = 0;
    if (vsf_spi_request_transfer(spi, &tx_a, &rx_a, 1) != VSF_ERR_NONE) {
        return 2;
    }
    if (pending_rx || complete) {
        mspi_hw_shift_all(&hw);
    }
    if (complete) {
        mspi_fire_irq(&hw, VSF_SPI_IRQ_MASK_RX);
        if (ctx.cpl_cnt != 1 || rx_a != 0xEE) {
            return 2;
        }
    } else if (vsf_spi_cancel_transfer(spi) != VSF_ERR_NONE) {
        return 2;
    }
    uint_fast32_t sent = 0, received = 0;
    vsf_spi_get_transferred_count(spi, &sent, &received);
    printf("%s before B: tx_fifo=%u rx_fifo=%u sent=%u received=%u irq=0x%x\n", argv[1], (unsigned)hw.tx_len,
           (unsigned)hw.rx_len, (unsigned)sent, (unsigned)received, (unsigned)hw.irq_en);
    if (sent != 1 || received != (complete ? 1u : 0u) || ctx.cpl_cnt != (complete ? 1 : 0) || hw.irq_en != 0 ||
        hw.tx_len != (!complete && !pending_rx ? 1u : 0u) || hw.rx_len != (pending_rx ? 1u : 0u)) {
        return 2;
    }
    int completions = ctx.cpl_cnt;
    if (vsf_spi_request_transfer(spi, &tx_b, &rx_b, 1) != VSF_ERR_NONE) {
        return 2;
    }
    mspi_hw_shift_all(&hw);
    mspi_fire_irq(&hw, VSF_SPI_IRQ_MASK_RX);
    printf("B received=0x%02X expected=0x5A callbacks=%d\n", (unsigned)rx_b, ctx.cpl_cnt - completions);
    if (ctx.cpl_cnt != completions + 1) {
        return 2;
    }
    return rx_b == 0x5A ? 0 : 1;
}
