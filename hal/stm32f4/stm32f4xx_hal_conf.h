/**
 * @file    stm32f4xx_hal_conf.h
 * @brief   STM32F4xx HAL Library Configuration — FlexCAN v0.1
 *
 * Enables only the HAL modules FlexCAN actually uses.
 * All unused modules are left undefined to minimize code size.
 */

#ifndef STM32F4XX_HAL_CONF_H
#define STM32F4XX_HAL_CONF_H

/* Enabled modules */
#define HAL_MODULE_ENABLED
#define HAL_RCC_MODULE_ENABLED
#define HAL_FLASH_MODULE_ENABLED
#define HAL_PWR_MODULE_ENABLED
#define HAL_GPIO_MODULE_ENABLED
#define HAL_DMA_MODULE_ENABLED
#define HAL_SPI_MODULE_ENABLED
#define HAL_I2C_MODULE_ENABLED
#define HAL_TIM_MODULE_ENABLED
#define HAL_UART_MODULE_ENABLED
#define HAL_CORTEX_MODULE_ENABLED

#define VDD_VALUE                3300U
#define TICK_INT_PRIORITY        0x0FU

/* Oscillator values — STM32F407-Discovery: 8 MHz HSE crystal */
#if !defined(HSE_VALUE)
#  define HSE_VALUE              8000000U
#endif
#if !defined(HSE_STARTUP_TIMEOUT)
#  define HSE_STARTUP_TIMEOUT    100U
#endif
#if !defined(HSI_VALUE)
#  define HSI_VALUE              16000000U
#endif
#if !defined(LSE_VALUE)
#  define LSE_VALUE              32768U
#endif
#if !defined(LSE_STARTUP_TIMEOUT)
#  define LSE_STARTUP_TIMEOUT    5000U
#endif
#if !defined(LSI_VALUE)
#  define LSI_VALUE              32000U
#endif
#if !defined(EXTERNAL_CLOCK_VALUE)
#  define EXTERNAL_CLOCK_VALUE   12288000U
#endif

#define USE_SPI_CRC              1U
#define USE_RTOS                 0U
#define PREFETCH_ENABLE          1U
#define INSTRUCTION_CACHE_ENABLE 1U
#define DATA_CACHE_ENABLE        1U

/* ETH stubs (required to avoid compile errors even when disabled) */
#define ETH_TX_BUF_SIZE  1524U
#define ETH_RX_BUF_SIZE  1524U
#define ETH_RXBUFNB        4U
#define ETH_TXBUFNB        4U

/* HAL module includes */
#ifdef HAL_RCC_MODULE_ENABLED
#  include "stm32f4xx_hal_rcc.h"
#  include "stm32f4xx_hal_rcc_ex.h"
#endif
#ifdef HAL_FLASH_MODULE_ENABLED
#  include "stm32f4xx_hal_flash.h"
#  include "stm32f4xx_hal_flash_ex.h"
#endif
#ifdef HAL_PWR_MODULE_ENABLED
#  include "stm32f4xx_hal_pwr.h"
#  include "stm32f4xx_hal_pwr_ex.h"
#endif
#ifdef HAL_GPIO_MODULE_ENABLED
#  include "stm32f4xx_hal_gpio.h"
#endif
#ifdef HAL_DMA_MODULE_ENABLED
#  include "stm32f4xx_hal_dma.h"
#  include "stm32f4xx_hal_dma_ex.h"
#endif
#ifdef HAL_CORTEX_MODULE_ENABLED
#  include "stm32f4xx_hal_cortex.h"
#endif
#ifdef HAL_SPI_MODULE_ENABLED
#  include "stm32f4xx_hal_spi.h"
#endif
#ifdef HAL_I2C_MODULE_ENABLED
#  include "stm32f4xx_hal_i2c.h"
#endif
#ifdef HAL_TIM_MODULE_ENABLED
#  include "stm32f4xx_hal_tim.h"
#  include "stm32f4xx_hal_tim_ex.h"
#endif
#ifdef HAL_UART_MODULE_ENABLED
#  include "stm32f4xx_hal_uart.h"
#endif

/* Assert */
#ifdef  USE_FULL_ASSERT
#  define assert_param(expr) \
     ((expr) ? (void)0U : assert_failed((uint8_t *)__FILE__, __LINE__))
   void assert_failed(uint8_t *file, uint32_t line);
#else
#  define assert_param(expr) ((void)0U)
#endif

#endif /* STM32F4XX_HAL_CONF_H */
