/**
 * @file    stm32f4_spi.c
 * @brief   STM32F4 SPI / GPIO / Timer HAL Implementation
 *
 * Built on STM32CubeF4 HAL library.
 * Default pin assignments (change to match your board):
 *   SPI2: SCK=PB13, MISO=PB14, MOSI=PB15
 *   CS  : configured via stm32f4_spi_set_cs_pin()
 *   TIM2: free-running 1 MHz counter (1 µs per tick, 32-bit)
 */

#include "stm32f4_spi.h"
#include "stm32f4xx_hal.h"

/* =========================================================================
 * Module-level handles
 * ========================================================================= */

static SPI_HandleTypeDef  s_spi;
static TIM_HandleTypeDef  s_tim2;

static GPIO_TypeDef *s_cs_port = NULL;
static uint16_t      s_cs_pin  = 0;

/* =========================================================================
 * SPI callbacks
 * ========================================================================= */

static hal_status_t spi_tx(const uint8_t *buf, uint16_t len)
{
    return (HAL_SPI_Transmit(&s_spi, (uint8_t *)buf, len, 100) == HAL_OK)
           ? HAL_STATUS_OK : HAL_STATUS_ERR_TIMEOUT;
}

static hal_status_t spi_rx(uint8_t *buf, uint16_t len)
{
    return (HAL_SPI_Receive(&s_spi, buf, len, 100) == HAL_OK)
           ? HAL_STATUS_OK : HAL_STATUS_ERR_TIMEOUT;
}

static hal_status_t spi_transfer(const uint8_t *tx, uint8_t *rx, uint16_t len)
{
    return (HAL_SPI_TransmitReceive(&s_spi, (uint8_t *)tx, rx, len, 100) == HAL_OK)
           ? HAL_STATUS_OK : HAL_STATUS_ERR_TIMEOUT;
}

static void cs_assert(void)
{
    if (s_cs_port)
        HAL_GPIO_WritePin(s_cs_port, s_cs_pin, GPIO_PIN_RESET);
}

static void cs_deassert(void)
{
    if (s_cs_port)
        HAL_GPIO_WritePin(s_cs_port, s_cs_pin, GPIO_PIN_SET);
}

/* =========================================================================
 * GPIO callbacks
 *
 * Pin ID encoding: bits[7:4] = port index (A=0, B=1, ...),
 *                 bits[3:0] = pin number (0–15)
 * ========================================================================= */

static GPIO_TypeDef *port_from_id(uint32_t id)
{
    static GPIO_TypeDef * const ports[] = {
        GPIOA, GPIOB, GPIOC, GPIOD, GPIOE, GPIOF, GPIOG, GPIOH, GPIOI
    };
    uint8_t idx = (uint8_t)((id >> 4) & 0x0FU);
    return (idx < 9U) ? ports[idx] : GPIOA;
}

static uint16_t pin_mask_from_id(uint32_t id)
{
    return (uint16_t)(1U << (id & 0x0FU));
}

static hal_gpio_state_t gpio_read(uint32_t pin_id)
{
    return (HAL_GPIO_ReadPin(port_from_id(pin_id),
                             pin_mask_from_id(pin_id)) == GPIO_PIN_SET)
           ? HAL_GPIO_HIGH : HAL_GPIO_LOW;
}

static void gpio_write(uint32_t pin_id, hal_gpio_state_t state)
{
    HAL_GPIO_WritePin(port_from_id(pin_id),
                      pin_mask_from_id(pin_id),
                      (state == HAL_GPIO_HIGH) ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

#define MAX_EXTI_LINES 16U

static hal_gpio_irq_cb_t s_exti_cb  [MAX_EXTI_LINES];
static void             *s_exti_user[MAX_EXTI_LINES];

static hal_status_t gpio_attach_irq(uint32_t pin_id, hal_gpio_edge_t edge,
                                    hal_gpio_irq_cb_t cb, void *user_data)
{
    uint8_t line = (uint8_t)(pin_id & 0x0FU);
    if (line >= MAX_EXTI_LINES) return HAL_STATUS_ERR_PARAM;
    s_exti_cb  [line] = cb;
    s_exti_user[line] = user_data;
    (void)edge;   /* Edge configured in CubeMX / board init */
    return HAL_STATUS_OK;
}

static void gpio_detach_irq(uint32_t pin_id)
{
    uint8_t line = (uint8_t)(pin_id & 0x0FU);
    if (line < MAX_EXTI_LINES) {
        s_exti_cb  [line] = NULL;
        s_exti_user[line] = NULL;
    }
}

/* Called from HAL_GPIO_EXTI_Callback() in stm32f4xx_it.c */
void stm32f4_hal_exti_dispatch(uint16_t gpio_pin)
{
    uint8_t line = 0;
    while (line < MAX_EXTI_LINES && !(gpio_pin & (1U << line))) line++;
    if (line < MAX_EXTI_LINES && s_exti_cb[line])
        s_exti_cb[line](s_exti_user[line]);
}

/* =========================================================================
 * Timer callbacks — TIM2 as 1 MHz free-running 32-bit counter
 * ========================================================================= */

#define MAX_PERIODIC_SLOTS 4U

typedef struct {
    bool           active;
    uint32_t       period_us;
    uint32_t       next_fire_us;
    hal_timer_cb_t cb;
    void          *user_data;
} periodic_slot_t;

static periodic_slot_t s_periodic[MAX_PERIODIC_SLOTS];

static uint32_t timer_get_us(void)
{
    return __HAL_TIM_GET_COUNTER(&s_tim2);
}

static void timer_delay_us(uint32_t us)
{
    uint32_t start = timer_get_us();
    while ((timer_get_us() - start) < us) { /* busy-wait */ }
}

static void *timer_start_periodic(uint32_t period_us,
                                   hal_timer_cb_t cb, void *user_data)
{
    for (uint8_t i = 0; i < MAX_PERIODIC_SLOTS; i++) {
        if (!s_periodic[i].active) {
            s_periodic[i].active        = true;
            s_periodic[i].period_us     = period_us;
            s_periodic[i].next_fire_us  = timer_get_us() + period_us;
            s_periodic[i].cb            = cb;
            s_periodic[i].user_data     = user_data;
            return &s_periodic[i];
        }
    }
    return NULL;
}

static void timer_stop(void *handle)
{
    periodic_slot_t *s = (periodic_slot_t *)handle;
    if (s) s->active = false;
}

/* Call this from a 1 ms SysTick hook or the TIM2 update callback */
void stm32f4_timer_service(void)
{
    uint32_t now = timer_get_us();
    for (uint8_t i = 0; i < MAX_PERIODIC_SLOTS; i++) {
        if (s_periodic[i].active &&
            (int32_t)(now - s_periodic[i].next_fire_us) >= 0) {
            s_periodic[i].next_fire_us += s_periodic[i].period_us;
            if (s_periodic[i].cb)
                s_periodic[i].cb(s_periodic[i].user_data);
        }
    }
}

/* =========================================================================
 * Public init functions
 * ========================================================================= */

bool stm32f4_spi_init(hal_spi_t *out, uint8_t instance, uint32_t clk_hz)
{
    SPI_TypeDef *hw;
    uint32_t     apb_clk;

    switch (instance) {
        case 1: hw = SPI1; apb_clk = 84000000U; break;  /* APB2 */
        case 2: hw = SPI2; apb_clk = 42000000U; break;  /* APB1 */
        case 3: hw = SPI3; apb_clk = 42000000U; break;  /* APB1 */
        default: return false;
    }

    /* Find the smallest prescaler that keeps SPI clock <= clk_hz */
    uint32_t div = apb_clk / (clk_hz ? clk_hz : 1U);
    uint32_t psc;
    if      (div <=   2) psc = SPI_BAUDRATEPRESCALER_2;
    else if (div <=   4) psc = SPI_BAUDRATEPRESCALER_4;
    else if (div <=   8) psc = SPI_BAUDRATEPRESCALER_8;
    else if (div <=  16) psc = SPI_BAUDRATEPRESCALER_16;
    else if (div <=  32) psc = SPI_BAUDRATEPRESCALER_32;
    else if (div <=  64) psc = SPI_BAUDRATEPRESCALER_64;
    else if (div <= 128) psc = SPI_BAUDRATEPRESCALER_128;
    else                 psc = SPI_BAUDRATEPRESCALER_256;

    s_spi.Instance               = hw;
    s_spi.Init.Mode              = SPI_MODE_MASTER;
    s_spi.Init.Direction         = SPI_DIRECTION_2LINES;
    s_spi.Init.DataSize          = SPI_DATASIZE_8BIT;
    s_spi.Init.CLKPolarity       = SPI_POLARITY_LOW;   /* MCP2515 Mode 0,0 */
    s_spi.Init.CLKPhase          = SPI_PHASE_1EDGE;
    s_spi.Init.NSS               = SPI_NSS_SOFT;
    s_spi.Init.BaudRatePrescaler = psc;
    s_spi.Init.FirstBit          = SPI_FIRSTBIT_MSB;
    s_spi.Init.TIMode            = SPI_TIMODE_DISABLE;
    s_spi.Init.CRCCalculation    = SPI_CRCCALCULATION_DISABLE;
    s_spi.Init.CRCPolynomial     = 10;

    if (HAL_SPI_Init(&s_spi) != HAL_OK) return false;

    out->tx          = spi_tx;
    out->rx          = spi_rx;
    out->transfer    = spi_transfer;
    out->cs_assert   = cs_assert;
    out->cs_deassert = cs_deassert;
    return true;
}

void stm32f4_spi_set_cs_pin(void *port, uint16_t pin)
{
    s_cs_port = (GPIO_TypeDef *)port;
    s_cs_pin  = pin;
}

void stm32f4_gpio_init(hal_gpio_t *out)
{
    for (uint8_t i = 0; i < MAX_EXTI_LINES; i++) {
        s_exti_cb  [i] = NULL;
        s_exti_user[i] = NULL;
    }
    out->read       = gpio_read;
    out->write      = gpio_write;
    out->attach_irq = gpio_attach_irq;
    out->detach_irq = gpio_detach_irq;
}

void stm32f4_timer_init(hal_timer_t *out)
{
    /* TIM2: 32-bit, APB1 timer clock = 84 MHz, PSC=83 → 1 MHz (1 µs/tick) */
    s_tim2.Instance               = TIM2;
    s_tim2.Init.Prescaler         = 83U;
    s_tim2.Init.CounterMode       = TIM_COUNTERMODE_UP;
    s_tim2.Init.Period            = 0xFFFFFFFFU;
    s_tim2.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    s_tim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;

    HAL_TIM_Base_Init(&s_tim2);
    HAL_TIM_Base_Start(&s_tim2);

    for (uint8_t i = 0; i < MAX_PERIODIC_SLOTS; i++)
        s_periodic[i].active = false;

    out->start_periodic = timer_start_periodic;
    out->stop           = timer_stop;
    out->get_us         = timer_get_us;
    out->delay_us       = timer_delay_us;
}
