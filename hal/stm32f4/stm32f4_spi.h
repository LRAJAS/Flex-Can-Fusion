/**
 * @file    stm32f4_spi.h
 * @brief   STM32F4 SPI / GPIO / Timer HAL Implementation
 *
 * Call these init functions once at startup, then pass the resulting
 * hal_spi_t / hal_gpio_t / hal_timer_t to mcp2515_t before calling
 * mcp2515_get_controller().
 */

#ifndef STM32F4_SPI_H
#define STM32F4_SPI_H

#include <stdint.h>
#include <stdbool.h>
#include "../hal_interface.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialise a SPI peripheral and populate hal_spi_t.
 *
 * @param spi_out      Output hal_spi_t — all function pointers filled on success.
 * @param spi_instance Peripheral number: 1 = SPI1, 2 = SPI2, 3 = SPI3.
 * @param clk_hz       Desired SPI clock in Hz — rounded to nearest hardware prescaler.
 * @return true on success.
 */
bool stm32f4_spi_init(hal_spi_t *spi_out, uint8_t spi_instance, uint32_t clk_hz);

/**
 * @brief Set the GPIO line used for chip-select.
 *        Call once after stm32f4_spi_init().
 *
 * @param port GPIO port (e.g. GPIOB).
 * @param pin  GPIO pin mask (e.g. GPIO_PIN_12).
 */
void stm32f4_spi_set_cs_pin(void *port, uint16_t pin);

/**
 * @brief Populate hal_gpio_t with STM32F4 GPIO callbacks.
 *
 * Pin ID encoding: bits[7:4] = port index (A=0, B=1, ...),
 *                 bits[3:0] = pin number (0–15).
 * Example: PB12 = (1 << 4) | 12 = 0x1C
 */
void stm32f4_gpio_init(hal_gpio_t *gpio_out);

/**
 * @brief Populate hal_timer_t using TIM2 as a 1 MHz free-running counter.
 *        Provides 1 µs resolution timestamps and delays.
 */
void stm32f4_timer_init(hal_timer_t *timer_out);

/**
 * @brief Call from HAL_GPIO_EXTI_Callback() in stm32f4xx_it.c.
 *        Dispatches to the registered hal_gpio_irq_cb_t for that pin.
 */
void stm32f4_hal_exti_dispatch(uint16_t gpio_pin);

/**
 * @brief Call from the TIM2 period-elapsed callback to service
 *        registered periodic timer callbacks.
 */
void stm32f4_timer_service(void);

#ifdef __cplusplus
}
#endif

#endif /* STM32F4_SPI_H */
