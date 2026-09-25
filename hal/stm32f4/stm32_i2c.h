/**
 * @file    stm32_i2c.h
 * @brief   STM32 I2C HAL — isolated, application use only
 *
 * No FlexCAN core or controller module depends on I2C.
 * Available for application code (e.g. MPU-6050 in examples/).
 */

#ifndef STM32_I2C_H
#define STM32_I2C_H

#include <stdint.h>
#include <stdbool.h>
#include "../hal_interface.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialise I2C peripheral and populate hal_i2c_t.
 * @param i2c_out      Output hal_i2c_t.
 * @param i2c_instance 1, 2, or 3.
 * @param clk_hz       100000 (standard) or 400000 (fast mode).
 * @return true on success.
 */
bool stm32_i2c_init(hal_i2c_t *i2c_out, uint8_t i2c_instance, uint32_t clk_hz);

#ifdef __cplusplus
}
#endif

#endif /* STM32_I2C_H */
