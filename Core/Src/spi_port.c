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
void spi_pins(bool on)
{
    if(!on)
    {
        HAL_GPIO_DeInit(GPIOB, GPIO_PIN_10 | GPIO_PIN_15);
        HAL_GPIO_DeInit(SPI2_CS_GPIO_Port, SPI2_CS_Pin);
    }
    else
    {
        HAL_SPI_MspInit(&hspi2);
        HAL_GPIO_WritePin(SPI2_CS_GPIO_Port, SPI2_CS_Pin ,GPIO_PIN_SET);
        GPIO_InitTypeDef GPIO_InitStruct = {0};
        /*Configure GPIO pins : PA15 SPI2_CS_Pin */
        GPIO_InitStruct.Pin =   SPI2_CS_Pin;
        GPIO_InitStruct.Mode =  GPIO_MODE_OUTPUT_PP;
        GPIO_InitStruct.Pull =  GPIO_NOPULL;
        GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
        HAL_GPIO_Init(SPI2_CS_GPIO_Port, &GPIO_InitStruct);
    }
}