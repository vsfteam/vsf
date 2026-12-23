#define VSF_SPI_CFG_FUNCTION_RENAME DISABLED
#define VSF_SPI_CFG_MULTI_CLASS     DISABLED

#include "hal/driver/driver.h"

/*@ assigns \nothing;
    ensures width: \result == ((mode & VSF_SPI_DATASIZE_MASK) == VSF_SPI_DATASIZE_8 ? 8 : 0);
*/
static inline uint8_t vsf_spi_mode_to_data_bits(vsf_spi_mode_t mode);

/*@ assigns \nothing;
    ensures width: \result == (data_bits == 8 ? VSF_SPI_DATASIZE_8 : 0);
*/
static inline vsf_spi_mode_t vsf_spi_data_bits_to_mode(uint8_t data_bits);

/*@ assigns \nothing;
    ensures width: \result == ((mode & VSF_SPI_DATASIZE_MASK) == VSF_SPI_DATASIZE_8 ? 1 : 0);
*/
static inline uint8_t vsf_spi_mode_to_data_bytes(vsf_spi_mode_t mode);
