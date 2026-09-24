/**
 * @file    mcp2515.h
 * @brief   MCP2515 CAN Controller Port
 *
 * Implements flexcan_controller_ops_t. Application code never calls
 * mcp2515_* functions directly — it uses the flexcan_controller_t interface.
 *
 * Usage:
 *   mcp2515_t dev = { .spi = &my_spi, .gpio = &my_gpio, ... };
 *   flexcan_controller_t ctrl;
 *   mcp2515_get_controller(&dev, &ctrl);
 *   ctrl.ops->init(&ctrl);
 *   ctrl.ops->transmit(&ctrl, &frame);
 */

#ifndef MCP2515_H
#define MCP2515_H

#include <stdint.h>
#include <stdbool.h>
#include "../../hal/hal_interface.h"
#include "../../include/flexcan_controller.h"
#include "../../core/can_stack/can_timing.h"
#include "../../core/can_stack/can_error.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    MCP2515_MODE_NORMAL      = 0x00,
    MCP2515_MODE_SLEEP       = 0x20,
    MCP2515_MODE_LOOPBACK    = 0x40,
    MCP2515_MODE_LISTEN_ONLY = 0x60,
    MCP2515_MODE_CONFIG      = 0x80,
} mcp2515_mode_t;

typedef enum {
    MCP2515_TX_PRIO_LOW    = 0,
    MCP2515_TX_PRIO_MED    = 1,
    MCP2515_TX_PRIO_HIGH   = 2,
    MCP2515_TX_PRIO_URGENT = 3,
} mcp2515_tx_prio_t;

#define MCP2515_INT_RX0  (1U << 0)
#define MCP2515_INT_RX1  (1U << 1)
#define MCP2515_INT_TX0  (1U << 2)
#define MCP2515_INT_TX1  (1U << 3)
#define MCP2515_INT_TX2  (1U << 4)
#define MCP2515_INT_ERR  (1U << 5)
#define MCP2515_INT_WAKE (1U << 6)
#define MCP2515_INT_MERR (1U << 7)

typedef void (*mcp2515_rx_cb_t)     (const can_frame_t *frame, void *user_data);
typedef void (*mcp2515_tx_done_cb_t)(uint8_t tx_buf_idx,       void *user_data);
typedef void (*mcp2515_err_cb_t)    (uint8_t err_flags,        void *user_data);

typedef struct {
    hal_spi_t   *spi;
    hal_gpio_t  *gpio;
    hal_timer_t *timer;
    uint32_t     int_pin;
    uint32_t     rst_pin;

    can_timing_config_t  timing;
    mcp2515_mode_t       mode;
    uint8_t              int_enable;

    mcp2515_rx_cb_t      on_rx;
    mcp2515_tx_done_cb_t on_tx_done;
    mcp2515_err_cb_t     on_error;
    void                *user_data;

    can_error_ctx_t      err_ctx;
    bool                 initialised;
    uint8_t              seq_counter;
} mcp2515_t;

/* ---- Internal driver API (do not call from application code) ----------- */
bool            mcp2515_init       (mcp2515_t *dev);
bool            mcp2515_transmit   (mcp2515_t *dev, const can_frame_t *frame,
                                    uint8_t tx_buf, mcp2515_tx_prio_t prio);
bool            mcp2515_receive    (mcp2515_t *dev, can_frame_t *frame_out);
bool            mcp2515_set_filter (mcp2515_t *dev, uint8_t filter_idx,
                                    const flexcan_filter_t *filter);
void            mcp2515_poll       (mcp2515_t *dev);
void            mcp2515_irq_handler(mcp2515_t *dev);
bool            mcp2515_set_mode   (mcp2515_t *dev, mcp2515_mode_t mode);
void            mcp2515_reset      (mcp2515_t *dev);
can_bus_state_t mcp2515_get_bus_state(const mcp2515_t *dev);

/* ---- VTable wiring (call this once, then use flexcan_controller_t) ----- */
/**
 * @brief  Populate a flexcan_controller_t with MCP2515 operations.
 *
 * After calling this, application code uses only ctrl->ops->* and
 * never calls mcp2515_* functions directly.
 *
 * @param  dev       Initialized mcp2515_t instance.
 * @param  ctrl_out  Output controller handle to populate.
 */
void mcp2515_get_controller(mcp2515_t *dev, flexcan_controller_t *ctrl_out);

#ifdef __cplusplus
}
#endif

#endif /* MCP2515_H */
