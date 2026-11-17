/**
 * @file    main.c
 * @brief   FlexCAN Milestone 3 (M3) Smoke Test — STM32F407 Hardware Bring-Up
 *
 * Scope:
 *   - 168 MHz SYSCLK initialization via HSE (8 MHz crystal) + PLL
 *   - USART1 initialization at 115200 baud 8N1 (PA9 = TX, PA10 = RX)
 *   - SysTick 1 ms interrupt configuration (HAL timebase)
 *   - Transmit "Boot OK!" banner over UART
 *   - Reference FlexCAN timing (CAN_TIMING_MCP2515_8MHz_500K)
 *   - 1 Hz heartbeat transmission
 */

#include "stm32f4xx_hal.h"
#include "flexcan.h"
#include "core/can_stack/can_timing.h"
#include <string.h>
#include <stdio.h>
#include <stddef.h>

/* =========================================================================
 * System Call Stubs (for newlib-nano / snprintf)
 * ========================================================================= */

extern char _end;

void *_sbrk(ptrdiff_t incr)
{
    static char *heap_end = NULL;
    char *prev_heap_end;

    if (heap_end == NULL) {
        heap_end = &_end;
    }
    prev_heap_end = heap_end;
    heap_end += incr;
    return (void *)prev_heap_end;
}

/* =========================================================================
 * Global Handles & Definitions
 * ========================================================================= */

static UART_HandleTypeDef s_huart1;

/* =========================================================================
 * SysTick Handler
 * ========================================================================= */

void SysTick_Handler(void)
{
    HAL_IncTick();
}

/* =========================================================================
 * System Clock Configuration (168 MHz from 8 MHz HSE)
 * ========================================================================= */

static void SystemClock_Config(void)
{
    RCC_OscInitTypeDef osc_init = {0};
    RCC_ClkInitTypeDef clk_init = {0};

    /* Enable Power Control clock */
    __HAL_RCC_PWR_CLK_ENABLE();

    /* Configure HSE and PLL
     * HSE = 8 MHz
     * PLL_M = 8   -> 1 MHz VCO input
     * PLL_N = 336 -> 336 MHz VCO output
     * PLL_P = 2   -> SYSCLK = 168 MHz
     * PLL_Q = 7   -> 48 MHz (USB / SDIO)
     */
    osc_init.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    osc_init.HSEState       = RCC_HSE_ON;
    osc_init.PLL.PLLState   = RCC_PLL_ON;
    osc_init.PLL.PLLSource  = RCC_PLLSOURCE_HSE;
    osc_init.PLL.PLLM       = 8;
    osc_init.PLL.PLLN       = 336;
    osc_init.PLL.PLLP       = RCC_PLLP_DIV2;
    osc_init.PLL.PLLQ       = 7;

    if (HAL_RCC_OscConfig(&osc_init) != HAL_OK) {
        /* Fallback / Error Handler: loop if HSE/PLL fails */
        while (1) { }
    }

    /* Configure Bus Clocks:
     * HCLK  = SYSCLK / 1 = 168 MHz
     * APB1  = HCLK / 4   = 42 MHz (max 42 MHz)
     * APB2  = HCLK / 2   = 84 MHz (max 84 MHz)
     * Flash Latency = 5 WS for 168 MHz @ 3.3V
     */
    clk_init.ClockType      = RCC_CLOCKTYPE_HCLK   |
                              RCC_CLOCKTYPE_SYSCLK |
                              RCC_CLOCKTYPE_PCLK1  |
                              RCC_CLOCKTYPE_PCLK2;
    clk_init.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
    clk_init.AHBCLKDivider  = RCC_SYSCLK_DIV1;
    clk_init.APB1CLKDivider = RCC_HCLK_DIV4;
    clk_init.APB2CLKDivider = RCC_HCLK_DIV2;

    if (HAL_RCC_ClockConfig(&clk_init, FLASH_LATENCY_5) != HAL_OK) {
        while (1) { }
    }

    /* Update SystemCoreClock variable */
    SystemCoreClockUpdate();
}

/* =========================================================================
 * USART1 Configuration (115200 8N1: PA9=TX, PA10=RX)
 * ========================================================================= */

static void UART1_Init(void)
{
    /* Enable GPIOA and USART1 peripheral clocks */
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_USART1_CLK_ENABLE();

    /* Configure PA9 (TX) and PA10 (RX) */
    GPIO_InitTypeDef gpio_init = {0};
    gpio_init.Pin       = GPIO_PIN_9 | GPIO_PIN_10;
    gpio_init.Mode      = GPIO_MODE_AF_PP;
    gpio_init.Pull      = GPIO_PULLUP;
    gpio_init.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio_init.Alternate = GPIO_AF7_USART1;
    HAL_GPIO_Init(GPIOA, &gpio_init);

    /* Configure USART1 */
    s_huart1.Instance          = USART1;
    s_huart1.Init.BaudRate     = 115200;
    s_huart1.Init.WordLength   = UART_WORDLENGTH_8B;
    s_huart1.Init.StopBits     = UART_STOPBITS_1;
    s_huart1.Init.Parity       = UART_PARITY_NONE;
    s_huart1.Init.Mode         = UART_MODE_TX_RX;
    s_huart1.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
    s_huart1.Init.OverSampling = UART_OVERSAMPLING_16;

    HAL_UART_Init(&s_huart1);
}

static void uart_print(const char *str)
{
    if (!str) return;
    HAL_UART_Transmit(&s_huart1, (const uint8_t *)str, (uint16_t)strlen(str), 1000);
}

/* =========================================================================
 * Main Application
 * ========================================================================= */

int main(void)
{
    /* Initialize STM32 HAL Library */
    HAL_Init();

    /* Configure system clocks to 168 MHz */
    SystemClock_Config();

    /* Initialize USART1 for debug console */
    UART1_Init();

    /* Send Boot Banner */
    uart_print("\r\n");
    uart_print("====================================================\r\n");
    uart_print("  FlexCAN Milestone 3 (M3) Smoke Test\r\n");
    uart_print("  Target: STM32F407VET6 (ARM Cortex-M4F @ 168 MHz)\r\n");
    uart_print("  UART:   USART1 115200 8N1 (PA9=TX, PA10=RX)\r\n");
    uart_print("====================================================\r\n");

    /* Validate FlexCAN timing configuration */
    if (can_timing_validate(&CAN_TIMING_MCP2515_8MHz_500K)) {
        uart_print("[OK] MCP2515 8MHz 500K timing validated (BRP=2, SP=75%)\r\n");
    } else {
        uart_print("[ERR] MCP2515 8MHz 500K timing validation failed!\r\n");
    }

    uart_print("[OK] Boot OK! Ready for MCP2515 wiring & CAN bring-up.\r\n\r\n");

    uint32_t heartbeat_cnt = 0;
    char msg[64];

    while (1) {
        HAL_Delay(1000);
        heartbeat_cnt++;
        snprintf(msg, sizeof(msg), "[Heartbeat #%lu] FlexCAN running\r\n", (unsigned long)heartbeat_cnt);
        uart_print(msg);
    }

    return 0;
}
