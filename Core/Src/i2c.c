/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    i2c.c
  * @brief   This file provides code for the configuration
  *          of the I2C instances.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "i2c.h"

/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

I2C_HandleTypeDef hi2c1;

/* I2C1 init function */
void MX_I2C1_Init(void)
{

  /* USER CODE BEGIN I2C1_Init 0 */

  /* USER CODE END I2C1_Init 0 */

  /* USER CODE BEGIN I2C1_Init 1 */

  /* USER CODE END I2C1_Init 1 */
  hi2c1.Instance = I2C1;
  hi2c1.Init.ClockSpeed = 100000;
  hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C1_Init 2 */

  /* USER CODE END I2C1_Init 2 */

}

void HAL_I2C_MspInit(I2C_HandleTypeDef* i2cHandle)
{

  GPIO_InitTypeDef GPIO_InitStruct = {0};
  if(i2cHandle->Instance==I2C1)
  {
  /* USER CODE BEGIN I2C1_MspInit 0 */

  /* USER CODE END I2C1_MspInit 0 */

    __HAL_RCC_GPIOB_CLK_ENABLE();
    /**I2C1 GPIO Configuration
    PB8     ------> I2C1_SCL
    PB9     ------> I2C1_SDA
    */
    GPIO_InitStruct.Pin = GPIO_PIN_8|GPIO_PIN_9;
    GPIO_InitStruct.Mode = GPIO_MODE_AF_OD;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF4_I2C1;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    /* I2C1 clock enable */
    __HAL_RCC_I2C1_CLK_ENABLE();
  /* USER CODE BEGIN I2C1_MspInit 1 */

  /* USER CODE END I2C1_MspInit 1 */
  }
}

void HAL_I2C_MspDeInit(I2C_HandleTypeDef* i2cHandle)
{

  if(i2cHandle->Instance==I2C1)
  {
  /* USER CODE BEGIN I2C1_MspDeInit 0 */

  /* USER CODE END I2C1_MspDeInit 0 */
    /* Peripheral clock disable */
    __HAL_RCC_I2C1_CLK_DISABLE();

    /**I2C1 GPIO Configuration
    PB8     ------> I2C1_SCL
    PB9     ------> I2C1_SDA
    */
    HAL_GPIO_DeInit(GPIOB, GPIO_PIN_8);

    HAL_GPIO_DeInit(GPIOB, GPIO_PIN_9);

  /* USER CODE BEGIN I2C1_MspDeInit 1 */

  /* USER CODE END I2C1_MspDeInit 1 */
  }
}

/* USER CODE BEGIN 1 */
int smbus_read_word (uint8_t addr, uint8_t cmd, uint8_t * out)
{
    HAL_StatusTypeDef st = HAL_I2C_Mem_Read(&hi2c1, addr, cmd, I2C_MEMADD_SIZE_8BIT, out, 2, 100);
    if (st != HAL_OK)
    {
        HAL_I2C_DeInit(&hi2c1);
        HAL_I2C_Init(&hi2c1);
    }
    return st;
}
int smbus_read_block(uint8_t addr8, uint8_t cmd, uint8_t *out)
{
    I2C_TypeDef *I2Cx = hi2c1.Instance;
    uint32_t t;
    int n;

    /* шина должна быть свободна */
    t = 100000; while (I2Cx->SR2 & I2C_SR2_BUSY) if (!--t) return -1;

    I2Cx->CR1 &= ~I2C_CR1_POS;
    I2Cx->CR1 |=  I2C_CR1_ACK;

    /* START + адрес на запись */
    I2Cx->CR1 |= I2C_CR1_START;
    t = 100000; while (!(I2Cx->SR1 & I2C_SR1_SB)) if (!--t) return -2;
    I2Cx->DR = addr8 & ~1u;
    t = 100000;
    while (!(I2Cx->SR1 & I2C_SR1_ADDR)) {
        if (I2Cx->SR1 & I2C_SR1_AF) { I2Cx->SR1 &= ~I2C_SR1_AF; I2Cx->CR1 |= I2C_CR1_STOP; return -3; }
        if (!--t) { I2Cx->CR1 |= I2C_CR1_STOP; return -4; }
    }
    (void)I2Cx->SR1; (void)I2Cx->SR2;                 /* очистить ADDR */

    /* код регистра */
    t = 100000; while (!(I2Cx->SR1 & I2C_SR1_TXE)) if (!--t) { I2Cx->CR1 |= I2C_CR1_STOP; return -5; }
    I2Cx->DR = cmd;
    t = 100000; while (!(I2Cx->SR1 & I2C_SR1_BTF)) if (!--t) { I2Cx->CR1 |= I2C_CR1_STOP; return -6; }

    /* ReSTART + адрес на чтение */
    I2Cx->CR1 |= I2C_CR1_START;
    t = 100000; while (!(I2Cx->SR1 & I2C_SR1_SB)) if (!--t) { I2Cx->CR1 |= I2C_CR1_STOP; return -7; }
    I2Cx->DR = addr8 | 1u;
    t = 100000;
    while (!(I2Cx->SR1 & I2C_SR1_ADDR)) {
        if (I2Cx->SR1 & I2C_SR1_AF) { I2Cx->SR1 &= ~I2C_SR1_AF; I2Cx->CR1 |= I2C_CR1_STOP; return -8; }
        if (!--t) { I2Cx->CR1 |= I2C_CR1_STOP; return -9; }
    }
    (void)I2Cx->SR1; (void)I2Cx->SR2;                 /* очистить ADDR, ACK остаётся 1 -> счётчик ACK-нется */

    /* байт 0 = счётчик N (всегда ACK) */
    t = 100000; while (!(I2Cx->SR1 & I2C_SR1_RXNE)) if (!--t) { I2Cx->CR1 |= I2C_CR1_STOP; return -10; }
    n = I2Cx->DR;
    if (n > 32) n = 32;

    if (n == 0) { I2Cx->CR1 &= ~I2C_CR1_ACK; I2Cx->CR1 |= I2C_CR1_STOP; }

    /* ровно N байт данных; на последнем заранее снимаем ACK и ставим STOP */
    for (int i = 0; i < n; i++) {
        if (i == n - 1) { I2Cx->CR1 &= ~I2C_CR1_ACK; I2Cx->CR1 |= I2C_CR1_STOP; }
        t = 100000; while (!(I2Cx->SR1 & I2C_SR1_RXNE)) if (!--t) { I2Cx->CR1 |= I2C_CR1_STOP; return -11; }
        out[i] = I2Cx->DR;
    }

    t = 100000; while (I2Cx->CR1 & I2C_CR1_STOP) if (!--t) break;   /* дождаться снятия STOP */
    I2Cx->CR1 |= I2C_CR1_ACK;                                       /* вернуть дефолт для будущих обменов */
    return n;
}
/* SMBus Write Word на STM32F4 (I2C-v1), прямой доступ к регистрам.
   addr8 — 8-битный адрес (батарея 0x16), cmd — код регистра,
   val — 16-битное слово (младший байт уходит первым).
   Возврат: 0 OK, <0 ошибка (вызывающий делает DeInit/Init). */
int smbus_write_word(uint8_t addr8, uint8_t cmd, uint16_t val)
{
    I2C_TypeDef *I2Cx = hi2c1.Instance;
    uint32_t t;

    t = 100000; while (I2Cx->SR2 & I2C_SR2_BUSY) if (!--t) return -1;
    I2Cx->CR1 &= ~I2C_CR1_POS;

    /* START + адрес на запись */
    I2Cx->CR1 |= I2C_CR1_START;
    t = 100000; while (!(I2Cx->SR1 & I2C_SR1_SB)) if (!--t) return -2;
    I2Cx->DR = addr8 & ~1u;
    t = 100000;
    while (!(I2Cx->SR1 & I2C_SR1_ADDR)) {
        if (I2Cx->SR1 & I2C_SR1_AF) { I2Cx->SR1 &= ~I2C_SR1_AF; I2Cx->CR1 |= I2C_CR1_STOP; return -3; }
        if (!--t) { I2Cx->CR1 |= I2C_CR1_STOP; return -4; }
    }
    (void)I2Cx->SR1; (void)I2Cx->SR2;                 /* очистить ADDR */

    /* три байта: cmd, lo, hi — каждый по TXE, с проверкой NACK */
    uint8_t bytes[3] = { cmd, (uint8_t)(val & 0xff), (uint8_t)(val >> 8) };
    for (int i = 0; i < 3; i++) {
        t = 100000;
        while (!(I2Cx->SR1 & I2C_SR1_TXE)) {
            if (I2Cx->SR1 & I2C_SR1_AF) { I2Cx->SR1 &= ~I2C_SR1_AF; I2Cx->CR1 |= I2C_CR1_STOP; return -(5 + i); }
            if (!--t) { I2Cx->CR1 |= I2C_CR1_STOP; return -8; }
        }
        I2Cx->DR = bytes[i];
    }
    /* дождаться ухода последнего байта */
    t = 100000;
    while (!(I2Cx->SR1 & I2C_SR1_BTF)) {
        if (I2Cx->SR1 & I2C_SR1_AF) { I2Cx->SR1 &= ~I2C_SR1_AF; I2Cx->CR1 |= I2C_CR1_STOP; return -9; }
        if (!--t) { I2Cx->CR1 |= I2C_CR1_STOP; return -10; }
    }
    I2Cx->CR1 |= I2C_CR1_STOP;
    t = 100000; while (I2Cx->CR1 & I2C_CR1_STOP) if (!--t) break;
    return 0;
}
int smbus_write_byte(uint8_t addr8, uint8_t cmd, uint8_t data)
{
    I2C_TypeDef *I2Cx = hi2c1.Instance;
    uint32_t t;
    t = 100000; while (I2Cx->SR2 & I2C_SR2_BUSY) if (!--t) return -1;
    I2Cx->CR1 &= ~I2C_CR1_POS;
    I2Cx->CR1 |= I2C_CR1_START;
    t = 100000; while (!(I2Cx->SR1 & I2C_SR1_SB)) if (!--t) return -2;
    I2Cx->DR = addr8 & ~1u;
    t = 100000;
    while (!(I2Cx->SR1 & I2C_SR1_ADDR)) {
        if (I2Cx->SR1 & I2C_SR1_AF) { I2Cx->SR1 &= ~I2C_SR1_AF; I2Cx->CR1 |= I2C_CR1_STOP; return -3; }
        if (!--t) { I2Cx->CR1 |= I2C_CR1_STOP; return -4; }
    }
    (void)I2Cx->SR1; (void)I2Cx->SR2;
    uint8_t bytes[2] = { cmd, data };
    for (int i = 0; i < 2; i++) {
        t = 100000;
        while (!(I2Cx->SR1 & I2C_SR1_TXE)) {
            if (I2Cx->SR1 & I2C_SR1_AF) { I2Cx->SR1 &= ~I2C_SR1_AF; I2Cx->CR1 |= I2C_CR1_STOP; return -(5 + i); }
            if (!--t) { I2Cx->CR1 |= I2C_CR1_STOP; return -8; }
        }
        I2Cx->DR = bytes[i];
    }
    t = 100000;
    while (!(I2Cx->SR1 & I2C_SR1_BTF)) {
        if (I2Cx->SR1 & I2C_SR1_AF) { I2Cx->SR1 &= ~I2C_SR1_AF; I2Cx->CR1 |= I2C_CR1_STOP; return -9; }
        if (!--t) { I2Cx->CR1 |= I2C_CR1_STOP; return -10; }
    }
    I2Cx->CR1 |= I2C_CR1_STOP;
    t = 100000; while (I2Cx->CR1 & I2C_CR1_STOP) if (!--t) break;
    return 0;
}
/* USER CODE END 1 */

