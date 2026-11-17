/**
 * @file    hal_interface.h
 * @brief   FlexCAN HAL — Abstract Hardware Interface Contracts
 */

#ifndef HAL_INTERFACE_H
#define HAL_INTERFACE_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    HAL_STATUS_OK          = 0,
    HAL_STATUS_ERR_TIMEOUT = 1,
    HAL_STATUS_ERR_BUSY    = 2,
    HAL_STATUS_ERR_NACK    = 3,
    HAL_STATUS_ERR_FAULT   = 4,
    HAL_STATUS_ERR_PARAM   = 5,
} hal_status_t;

typedef struct {
    hal_status_t (*tx)      (const uint8_t *buf, uint16_t len);
    hal_status_t (*rx)      (uint8_t *buf, uint16_t len);
    hal_status_t (*transfer)(const uint8_t *tx_buf, uint8_t *rx_buf, uint16_t len);
    void         (*cs_assert)   (void);
    void         (*cs_deassert) (void);
} hal_spi_t;

typedef struct {
    hal_status_t (*write)    (uint8_t dev_addr, const uint8_t *buf, uint16_t len);
    hal_status_t (*read)     (uint8_t dev_addr, uint8_t *buf, uint16_t len);
    hal_status_t (*read_reg) (uint8_t dev_addr, uint8_t reg, uint8_t *buf, uint16_t len);
    hal_status_t (*write_reg)(uint8_t dev_addr, uint8_t reg, const uint8_t *buf, uint16_t len);
} hal_i2c_t;

typedef enum { HAL_GPIO_LOW = 0, HAL_GPIO_HIGH = 1 } hal_gpio_state_t;
typedef enum { HAL_GPIO_EDGE_RISING = 0, HAL_GPIO_EDGE_FALLING = 1, HAL_GPIO_EDGE_BOTH = 2 } hal_gpio_edge_t;
typedef void (*hal_gpio_irq_cb_t)(void *user_data);

typedef struct {
    hal_gpio_state_t (*read)      (uint32_t pin_id);
    void             (*write)     (uint32_t pin_id, hal_gpio_state_t state);
    hal_status_t     (*attach_irq)(uint32_t pin_id, hal_gpio_edge_t edge,
                                   hal_gpio_irq_cb_t cb, void *user_data);
    void             (*detach_irq)(uint32_t pin_id);
} hal_gpio_t;

typedef void (*hal_timer_cb_t)(void *user_data);

typedef struct {
    void*    (*start_periodic)(uint32_t period_us, hal_timer_cb_t cb, void *user_data);
    void     (*stop)          (void *handle);
    uint32_t (*get_us)        (void);
    void     (*delay_us)      (uint32_t us);
} hal_timer_t;

#ifdef __cplusplus
}
#endif

#endif /* HAL_INTERFACE_H */
