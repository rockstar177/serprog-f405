#include "spi.h"
#include "main.h"
#include "spi_port.h"

void spi_cs(bool active)
{
    HAL_GPIO_WritePin(SPI2_CS_GPIO_Port,SPI2_CS_Pin, active ? GPIO_PIN_RESET : GPIO_PIN_SET);
}
uint8_t spi_xfer(uint8_t out)
{
    uint8_t result = 0;
    HAL_SPI_TransmitReceive(&hspi2, &out, &result, 1, 100);
    return result;
}