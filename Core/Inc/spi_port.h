#include   <stdint.h>
#include  <stdbool.h>

void spi_cs(bool active);
uint8_t spi_xfer(uint8_t out);
uint32_t spi_set_freq(uint32_t hz);
void spi_pins(bool on);