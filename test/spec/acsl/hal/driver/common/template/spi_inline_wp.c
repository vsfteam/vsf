/* @acsl-json {"unit": "bus_inline_spi", "description": "SPI inline data-width helper WP/RTE", "mode": "wp", "wp_args": ["-wp-rte", "-wp-model", "Typed"], "functions": ["vsf_spi_mode_to_data_bits", "vsf_spi_data_bits_to_mode", "vsf_spi_mode_to_data_bytes"], "provers": "qed,alt-ergo,z3", "timeout": 10} */
#define VSF_SPI_CFG_FUNCTION_RENAME DISABLED
#define VSF_SPI_CFG_MULTI_CLASS     DISABLED

#include "hal/driver/driver.h"
