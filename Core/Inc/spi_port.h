#include   <stdint.h>
#include  <stdbool.h>

void spi_cs(bool active);
uint8_t spi_xfer(uint8_t out);