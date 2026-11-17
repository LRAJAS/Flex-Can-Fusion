/**
 * @file    stm32_i2c.c
 * @brief   STM32 I2C HAL Implementation
 */

#include "stm32_i2c.h"
#include "stm32f4xx_hal.h"

static I2C_HandleTypeDef s_i2c;

#define I2C_TIMEOUT_MS 100U

static hal_status_t i2c_write(uint8_t addr, const uint8_t *buf, uint16_t len)
{
    HAL_StatusTypeDef st = HAL_I2C_Master_Transmit(
        &s_i2c, (uint16_t)(addr << 1), (uint8_t *)buf, len, I2C_TIMEOUT_MS);
    if (st == HAL_OK)      return HAL_STATUS_OK;
    if (st == HAL_TIMEOUT) return HAL_STATUS_ERR_TIMEOUT;
    return HAL_STATUS_ERR_NACK;
}

static hal_status_t i2c_read(uint8_t addr, uint8_t *buf, uint16_t len)
{
    HAL_StatusTypeDef st = HAL_I2C_Master_Receive(
        &s_i2c, (uint16_t)(addr << 1), buf, len, I2C_TIMEOUT_MS);
    if (st == HAL_OK)      return HAL_STATUS_OK;
    if (st == HAL_TIMEOUT) return HAL_STATUS_ERR_TIMEOUT;
    return HAL_STATUS_ERR_NACK;
}

static hal_status_t i2c_read_reg(uint8_t addr, uint8_t reg,
                                  uint8_t *buf, uint16_t len)
{
    HAL_StatusTypeDef st = HAL_I2C_Mem_Read(
        &s_i2c, (uint16_t)(addr << 1), reg,
        I2C_MEMADD_SIZE_8BIT, buf, len, I2C_TIMEOUT_MS);
    if (st == HAL_OK)      return HAL_STATUS_OK;
    if (st == HAL_TIMEOUT) return HAL_STATUS_ERR_TIMEOUT;
    return HAL_STATUS_ERR_NACK;
}

static hal_status_t i2c_write_reg(uint8_t addr, uint8_t reg,
                                   const uint8_t *buf, uint16_t len)
{
    HAL_StatusTypeDef st = HAL_I2C_Mem_Write(
        &s_i2c, (uint16_t)(addr << 1), reg,
        I2C_MEMADD_SIZE_8BIT, (uint8_t *)buf, len, I2C_TIMEOUT_MS);
    if (st == HAL_OK)      return HAL_STATUS_OK;
    if (st == HAL_TIMEOUT) return HAL_STATUS_ERR_TIMEOUT;
    return HAL_STATUS_ERR_NACK;
}

bool stm32_i2c_init(hal_i2c_t *out, uint8_t instance, uint32_t clk_hz)
{
    I2C_TypeDef *hw;
    switch (instance) {
        case 1: hw = I2C1; break;
        case 2: hw = I2C2; break;
        case 3: hw = I2C3; break;
        default: return false;
    }

    s_i2c.Instance             = hw;
    s_i2c.Init.ClockSpeed      = clk_hz;
    s_i2c.Init.DutyCycle       = I2C_DUTYCYCLE_2;
    s_i2c.Init.OwnAddress1     = 0;
    s_i2c.Init.AddressingMode  = I2C_ADDRESSINGMODE_7BIT;
    s_i2c.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    s_i2c.Init.OwnAddress2     = 0;
    s_i2c.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    s_i2c.Init.NoStretchMode   = I2C_NOSTRETCH_DISABLE;

    if (HAL_I2C_Init(&s_i2c) != HAL_OK) return false;

    out->write     = i2c_write;
    out->read      = i2c_read;
    out->read_reg  = i2c_read_reg;
    out->write_reg = i2c_write_reg;
    return true;
}
