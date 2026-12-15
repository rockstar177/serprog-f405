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
uint32_t spi_set_freq(uint32_t Hz)
{
    uint32_t pclk = HAL_RCC_GetPCLK1Freq();
    for (int i = 0; i < 8; ++i)
    {
        if(pclk >> (i+1) <= Hz)
        {
            hspi2.Init.BaudRatePrescaler = (i<<3);
            HAL_SPI_Init(&hspi2);
            return pclk >>(i+1);
        }
    }
    hspi2.Init.BaudRatePrescaler = (7<<3);
    HAL_SPI_Init(&hspi2);
    return pclk>>8;
}