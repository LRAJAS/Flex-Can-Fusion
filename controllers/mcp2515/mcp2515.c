/**
 * @file    mcp2515.c
 * @brief   MCP2515 CAN Controller Port — Implementation
 *
 * All hardware access goes through injected hal_spi_t / hal_gpio_t.
 * No vendor SDK calls appear in this file.
 *
 * The bottom of this file contains the VTable adapter functions and
 * mcp2515_get_controller() — the only function application code calls.
 */

#include "mcp2515.h"
#include <string.h>

/* =========================================================================
 * SPI Instruction Set (MCP2515 datasheet DS21801E)
 * ========================================================================= */

#define MCP_RESET       0xC0U
#define MCP_READ        0x03U
#define MCP_WRITE       0x02U
#define MCP_RTS(n)      (0x80U | (n))
#define MCP_BIT_MODIFY  0x05U

/* =========================================================================
 * Register Map
 * ========================================================================= */

#define MCP_RXM0SIDH  0x20U
#define MCP_RXM1SIDH  0x24U
#define MCP_RXF0SIDH  0x00U
#define MCP_CNF3      0x28U
#define MCP_CNF2      0x29U
#define MCP_CNF1      0x2AU
#define MCP_CANINTE   0x2BU
#define MCP_CANINTF   0x2CU
#define MCP_EFLG      0x2DU
#define MCP_TXB0CTRL  0x30U
#define MCP_TXB0SIDH  0x31U
#define MCP_TXB1CTRL  0x40U
#define MCP_TXB1SIDH  0x41U
#define MCP_TXB2CTRL  0x50U
#define MCP_TXB2SIDH  0x51U
#define MCP_RXB0CTRL  0x60U
#define MCP_RXB0SIDH  0x61U
#define MCP_RXB1CTRL  0x70U
#define MCP_RXB1SIDH  0x71U
#define MCP_CANSTAT   0x0EU
#define MCP_CANCTRL   0x0FU
#define MCP_TEC       0x1CU
#define MCP_REC       0x1DU

#define MCP_MODE_MASK 0xE0U
#define MCP_TXREQ     (1U << 3)
#define MCP_RXM_ANY   0x60U

static const uint8_t TX_SIDH[3] = { MCP_TXB0SIDH, MCP_TXB1SIDH, MCP_TXB2SIDH };
static const uint8_t TX_CTRL[3] = { MCP_TXB0CTRL, MCP_TXB1CTRL, MCP_TXB2CTRL };
static const uint8_t RX_SIDH[2] = { MCP_RXB0SIDH, MCP_RXB1SIDH };

static const uint8_t FILTER_REGS[6] = {
    0x00U, 0x04U, 0x08U, 0x10U, 0x14U, 0x18U
};

/* =========================================================================
 * SPI Helpers
 * ========================================================================= */

static inline void cs_lo(mcp2515_t *d) { d->spi->cs_assert();   }
static inline void cs_hi(mcp2515_t *d) { d->spi->cs_deassert(); }

static void write_reg(mcp2515_t *d, uint8_t addr, uint8_t val)
{
    uint8_t buf[3] = { MCP_WRITE, addr, val };
    cs_lo(d); d->spi->tx(buf, 3); cs_hi(d);
}

static uint8_t read_reg(mcp2515_t *d, uint8_t addr)
{
    uint8_t tx[3] = { MCP_READ, addr, 0 };
    uint8_t rx[3] = { 0 };
    cs_lo(d); d->spi->transfer(tx, rx, 3); cs_hi(d);
    return rx[2];
}

static void write_regs(mcp2515_t *d, uint8_t addr,
                       const uint8_t *data, uint8_t len)
{
    uint8_t hdr[2] = { MCP_WRITE, addr };
    cs_lo(d); d->spi->tx(hdr, 2); d->spi->tx(data, len); cs_hi(d);
}

static void read_regs(mcp2515_t *d, uint8_t addr, uint8_t *data, uint8_t len)
{
    uint8_t hdr[2] = { MCP_READ, addr };
    cs_lo(d); d->spi->tx(hdr, 2); d->spi->rx(data, len); cs_hi(d);
}

static void bit_modify(mcp2515_t *d, uint8_t addr, uint8_t mask, uint8_t val)
{
    uint8_t buf[4] = { MCP_BIT_MODIFY, addr, mask, val };
    cs_lo(d); d->spi->tx(buf, 4); cs_hi(d);
}

/* =========================================================================
 * Mode Change
 * ========================================================================= */

static bool set_mode_internal(mcp2515_t *d, mcp2515_mode_t mode)
{
    bit_modify(d, MCP_CANCTRL, MCP_MODE_MASK, (uint8_t)mode);
    for (int i = 0; i < 100; i++) {
        if ((read_reg(d, MCP_CANSTAT) & MCP_MODE_MASK) == (uint8_t)mode)
            return true;
        if (d->timer) d->timer->delay_us(100);
    }
    return false;
}

/* =========================================================================
 * Bit Timing
 * ========================================================================= */

static void apply_timing(mcp2515_t *d, const can_timing_config_t *t)
{
    uint8_t cnf1 = (uint8_t)(((t->sjw - 1U) & 0x03U) << 6)
                 | (uint8_t)((t->brp - 1U) & 0x3FU);
    uint8_t cnf2 = (1U << 7)
                 | (uint8_t)(((t->phase_seg1 - 1U) & 0x07U) << 3)
                 | (uint8_t)((t->prop_seg - 1U) & 0x07U);
    uint8_t cnf3 = (uint8_t)((t->phase_seg2 - 1U) & 0x07U);
    write_reg(d, MCP_CNF1, cnf1);
    write_reg(d, MCP_CNF2, cnf2);
    write_reg(d, MCP_CNF3, cnf3);
}

/* =========================================================================
 * Frame Load / Read
 * ========================================================================= */

static void load_tx(mcp2515_t *d, uint8_t buf_idx,
                    const can_frame_t *f, mcp2515_tx_prio_t prio)
{
    uint8_t regs[5 + 8];
    bool ext = (f->id & FLEXCAN_EXT_ID_FLAG) != 0;

    if (ext) {
        uint32_t id = f->id & ~FLEXCAN_EXT_ID_FLAG;
        regs[0] = (uint8_t)((id >> 21) & 0xFF);
        regs[1] = (uint8_t)(((id >> 18) & 0x07U) << 5) | (1U << 3)
                | (uint8_t)((id >> 16) & 0x03U);
        regs[2] = (uint8_t)((id >> 8) & 0xFF);
        regs[3] = (uint8_t)(id & 0xFF);
    } else {
        uint16_t id = (uint16_t)(f->id & FLEXCAN_STD_ID_MASK);
        regs[0] = (uint8_t)(id >> 3);
        regs[1] = (uint8_t)((id & 0x07U) << 5);
        regs[2] = 0; regs[3] = 0;
    }

    regs[4] = f->is_remote ? (0x40U | (f->dlc & 0x0FU)) : (f->dlc & 0x0FU);
    memcpy(&regs[5], f->data, f->dlc);
    write_regs(d, TX_SIDH[buf_idx], regs, 5 + f->dlc);
    bit_modify(d, TX_CTRL[buf_idx], 0x03U, (uint8_t)(prio & 0x03U));
}

static void read_rx_frame(mcp2515_t *d, uint8_t buf_idx, can_frame_t *f)
{
    uint8_t regs[5 + 8];
    read_regs(d, RX_SIDH[buf_idx], regs, 5 + 8);

    bool ext = (regs[1] & (1U << 3)) != 0;
    if (ext) {
        f->id = ((uint32_t)regs[0] << 21)
              | ((uint32_t)(regs[1] >> 5) << 18)
              | ((uint32_t)(regs[1] & 0x03U) << 16)
              | ((uint32_t)regs[2] << 8)
              |  (uint32_t)regs[3];
        f->id |= FLEXCAN_EXT_ID_FLAG;
    } else {
        f->id = ((uint32_t)regs[0] << 3) | ((uint32_t)(regs[1] >> 5));
    }

    f->dlc       = regs[4] & 0x0FU;
    f->is_remote = (regs[4] & 0x40U) != 0;
    if (f->dlc > FLEXCAN_MAX_DLC) f->dlc = FLEXCAN_MAX_DLC;
    memcpy(f->data, &regs[5], f->dlc);
    if (d->timer) f->timestamp_us = d->timer->get_us();
}

/* =========================================================================
 * Interrupt Dispatch
 * ========================================================================= */

static void handle_irq(mcp2515_t *d)
{
    uint8_t intf = read_reg(d, MCP_CANINTF);
    if (!intf) return;

    if (intf & MCP2515_INT_RX0) {
        can_frame_t f;
        read_rx_frame(d, 0, &f);
        bit_modify(d, MCP_CANINTF, MCP2515_INT_RX0, 0x00);
        can_error_report(&d->err_ctx, CAN_ERR_EVENT_RX_SUCCESS);
        if (d->on_rx) d->on_rx(&f, d->user_data);
    }
    if (intf & MCP2515_INT_RX1) {
        can_frame_t f;
        read_rx_frame(d, 1, &f);
        bit_modify(d, MCP_CANINTF, MCP2515_INT_RX1, 0x00);
        can_error_report(&d->err_ctx, CAN_ERR_EVENT_RX_SUCCESS);
        if (d->on_rx) d->on_rx(&f, d->user_data);
    }
    for (uint8_t i = 0; i < 3; i++) {
        uint8_t bit = (uint8_t)(MCP2515_INT_TX0 << i);
        if (intf & bit) {
            bit_modify(d, MCP_CANINTF, bit, 0x00);
            can_error_report(&d->err_ctx, CAN_ERR_EVENT_TX_SUCCESS);
            if (d->on_tx_done) d->on_tx_done(i, d->user_data);
        }
    }
    if (intf & (MCP2515_INT_ERR | MCP2515_INT_MERR)) {
        uint8_t eflg = read_reg(d, MCP_EFLG);
        can_error_report(&d->err_ctx, CAN_ERR_EVENT_TX_ERROR);
        bit_modify(d, MCP_CANINTF, MCP2515_INT_ERR | MCP2515_INT_MERR, 0x00);
        if (d->on_error) d->on_error(eflg, d->user_data);
    }
}

/* =========================================================================
 * Public Driver API
 * ========================================================================= */

bool mcp2515_init(mcp2515_t *d)
{
    can_error_init(&d->err_ctx, NULL, NULL, NULL);
    mcp2515_reset(d);

    if (!set_mode_internal(d, MCP2515_MODE_CONFIG)) return false;

    apply_timing(d, &d->timing);

    uint8_t zeros[4] = {0};
    write_regs(d, MCP_RXM0SIDH, zeros, 4);
    write_regs(d, MCP_RXM1SIDH, zeros, 4);

    write_reg(d, MCP_RXB0CTRL, MCP_RXM_ANY | (1U << 2));
    write_reg(d, MCP_RXB1CTRL, MCP_RXM_ANY);
    write_reg(d, MCP_CANINTE,  d->int_enable);
    write_reg(d, MCP_CANINTF,  0x00);

    if (d->gpio && d->int_pin != 0) {
        d->gpio->attach_irq(d->int_pin, HAL_GPIO_EDGE_FALLING,
                            (hal_gpio_irq_cb_t)mcp2515_irq_handler, d);
    }

    if (!set_mode_internal(d, d->mode)) return false;

    d->initialised = true;
    return true;
}

bool mcp2515_transmit(mcp2515_t *d, const can_frame_t *f,
                      uint8_t tx_buf, mcp2515_tx_prio_t prio)
{
    if (!d->initialised || tx_buf > 2) return false;
    if (read_reg(d, TX_CTRL[tx_buf]) & MCP_TXREQ)  return false;
    load_tx(d, tx_buf, f, prio);
    uint8_t rts = (uint8_t)MCP_RTS(1U << tx_buf);
    cs_lo(d); d->spi->tx(&rts, 1); cs_hi(d);
    return true;
}

bool mcp2515_receive(mcp2515_t *d, can_frame_t *frame_out)
{
    if (!d->initialised) return false;
    uint8_t intf = read_reg(d, MCP_CANINTF);
    if (intf & MCP2515_INT_RX0) {
        read_rx_frame(d, 0, frame_out);
        bit_modify(d, MCP_CANINTF, MCP2515_INT_RX0, 0x00);
        can_error_report(&d->err_ctx, CAN_ERR_EVENT_RX_SUCCESS);
        return true;
    }
    if (intf & MCP2515_INT_RX1) {
        read_rx_frame(d, 1, frame_out);
        bit_modify(d, MCP_CANINTF, MCP2515_INT_RX1, 0x00);
        can_error_report(&d->err_ctx, CAN_ERR_EVENT_RX_SUCCESS);
        return true;
    }
    return false;
}

bool mcp2515_set_filter(mcp2515_t *d, uint8_t idx,
                        const flexcan_filter_t *filter)
{
    if (idx > 5 || !filter) return false;
    bool was_normal = (d->mode == MCP2515_MODE_NORMAL);
    if (was_normal) set_mode_internal(d, MCP2515_MODE_CONFIG);

    uint8_t regs[4];
    if (filter->extended) {
        uint32_t id = filter->id;
        regs[0] = (uint8_t)((id >> 21) & 0xFF);
        regs[1] = (uint8_t)(((id >> 18) & 0x07U) << 5) | (1U << 3)
                | (uint8_t)((id >> 16) & 0x03U);
        regs[2] = (uint8_t)((id >> 8) & 0xFF);
        regs[3] = (uint8_t)(id & 0xFF);
    } else {
        uint16_t id = (uint16_t)(filter->id & 0x7FFU);
        regs[0] = (uint8_t)(id >> 3);
        regs[1] = (uint8_t)((id & 0x07U) << 5);
        regs[2] = 0; regs[3] = 0;
    }
    write_regs(d, FILTER_REGS[idx], regs, 4);

    if (was_normal) set_mode_internal(d, MCP2515_MODE_NORMAL);
    return true;
}

void mcp2515_poll       (mcp2515_t *d) { if (d->initialised) handle_irq(d); }
void mcp2515_irq_handler(mcp2515_t *d) { handle_irq(d); }

bool mcp2515_set_mode(mcp2515_t *d, mcp2515_mode_t mode)
{
    d->mode = mode;
    return set_mode_internal(d, mode);
}

void mcp2515_reset(mcp2515_t *d)
{
    if (d->gpio && d->rst_pin != 0) {
        d->gpio->write(d->rst_pin, HAL_GPIO_LOW);
        if (d->timer) d->timer->delay_us(10);
        d->gpio->write(d->rst_pin, HAL_GPIO_HIGH);
        if (d->timer) d->timer->delay_us(1000);
    } else {
        uint8_t cmd = MCP_RESET;
        cs_lo(d); d->spi->tx(&cmd, 1); cs_hi(d);
        if (d->timer) d->timer->delay_us(1000);
    }
}

can_bus_state_t mcp2515_get_bus_state(const mcp2515_t *d)
{
    return can_error_get_state(&d->err_ctx);
}

/* =========================================================================
 * VTable Adapter — maps flexcan_controller_ops_t to mcp2515_* functions
 *
 * These are the only functions the VTable calls. Application code
 * never calls mcp2515_* directly after mcp2515_get_controller() is used.
 * ========================================================================= */

static flexcan_status_t vtbl_init(flexcan_controller_t *ctrl)
{
    mcp2515_t *dev = (mcp2515_t *)ctrl->ctx;
    if (!dev) return FLEXCAN_ERR_INVALID_PARAM;
    return mcp2515_init(dev) ? FLEXCAN_OK : FLEXCAN_ERR_HARDWARE;
}

static flexcan_status_t vtbl_transmit(flexcan_controller_t *ctrl,
                                       const can_frame_t    *frame)
{
    mcp2515_t *dev = (mcp2515_t *)ctrl->ctx;
    if (!dev || !frame)  return FLEXCAN_ERR_INVALID_PARAM;
    if (!dev->initialised) return FLEXCAN_ERR_NOT_INITIALIZED;
    if (dev->err_ctx.state == CAN_BUS_OFF) return FLEXCAN_ERR_BUS_OFF;

    /* Try TX buffers 0, 1, 2 in order */
    for (uint8_t i = 0; i < 3; i++) {
        if (mcp2515_transmit(dev, frame, i, MCP2515_TX_PRIO_HIGH))
            return FLEXCAN_OK;
    }
    return FLEXCAN_ERR_BUFFER_FULL;
}

static flexcan_status_t vtbl_receive(flexcan_controller_t *ctrl,
                                      can_frame_t          *frame_out)
{
    mcp2515_t *dev = (mcp2515_t *)ctrl->ctx;
    if (!dev || !frame_out) return FLEXCAN_ERR_INVALID_PARAM;
    if (!dev->initialised)  return FLEXCAN_ERR_NOT_INITIALIZED;

    return mcp2515_receive(dev, frame_out) ? FLEXCAN_OK : FLEXCAN_ERR_NO_DATA;
}

static flexcan_status_t vtbl_get_bus_state(flexcan_controller_t *ctrl,
                                            flexcan_bus_state_t  *state_out)
{
    mcp2515_t *dev = (mcp2515_t *)ctrl->ctx;
    if (!dev || !state_out) return FLEXCAN_ERR_INVALID_PARAM;
    if (!dev->initialised)  return FLEXCAN_ERR_NOT_INITIALIZED;

    switch (mcp2515_get_bus_state(dev)) {
        case CAN_BUS_ERROR_ACTIVE:  *state_out = FLEXCAN_BUS_ERROR_ACTIVE;  break;
        case CAN_BUS_ERROR_PASSIVE: *state_out = FLEXCAN_BUS_ERROR_PASSIVE; break;
        case CAN_BUS_OFF:           *state_out = FLEXCAN_BUS_OFF;           break;
        default:                    *state_out = FLEXCAN_BUS_ERROR_ACTIVE;  break;
    }
    return FLEXCAN_OK;
}

static flexcan_status_t vtbl_set_filter(flexcan_controller_t   *ctrl,
                                         uint8_t                 index,
                                         const flexcan_filter_t *filter)
{
    mcp2515_t *dev = (mcp2515_t *)ctrl->ctx;
    if (!dev || !filter)   return FLEXCAN_ERR_INVALID_PARAM;
    if (!dev->initialised) return FLEXCAN_ERR_NOT_INITIALIZED;
    if (index > 5)         return FLEXCAN_ERR_INVALID_PARAM;

    return mcp2515_set_filter(dev, index, filter)
           ? FLEXCAN_OK : FLEXCAN_ERR_HARDWARE;
}

static void vtbl_deinit(flexcan_controller_t *ctrl)
{
    mcp2515_t *dev = (mcp2515_t *)ctrl->ctx;
    if (!dev) return;
    mcp2515_reset(dev);
    dev->initialised = false;
}

/* Static VTable instance — one per controller type */
static const flexcan_controller_ops_t mcp2515_ops = {
    .init          = vtbl_init,
    .transmit      = vtbl_transmit,
    .receive       = vtbl_receive,
    .get_bus_state = vtbl_get_bus_state,
    .set_filter    = vtbl_set_filter,
    .deinit        = vtbl_deinit,
};

void mcp2515_get_controller(mcp2515_t *dev, flexcan_controller_t *ctrl_out)
{
    ctrl_out->ops = &mcp2515_ops;
    ctrl_out->ctx = dev;
}
