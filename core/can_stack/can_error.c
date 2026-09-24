/**
 * @file    can_error.c
 * @brief   FlexCAN Core — Error State Machine Implementation
 */

#include "can_error.h"
#include <string.h>

static void update_state(can_error_ctx_t *ctx)
{
    can_bus_state_t new_state;
    if (ctx->tec >= CAN_ERR_BUSOFF_THRESHOLD) {
        new_state = CAN_BUS_OFF;
    } else if (ctx->tec >= CAN_ERR_PASSIVE_THRESHOLD ||
               ctx->rec >= CAN_ERR_PASSIVE_THRESHOLD) {
        new_state = CAN_BUS_ERROR_PASSIVE;
    } else {
        new_state = CAN_BUS_ERROR_ACTIVE;
    }

    if (new_state != ctx->state) {
        can_bus_state_t old = ctx->state;
        ctx->state = new_state;
        if (new_state == CAN_BUS_OFF) {
            ctx->busoff_count++;
            if (ctx->on_busoff) ctx->on_busoff(ctx->user_data);
        }
        if (ctx->on_state_change)
            ctx->on_state_change(old, new_state, ctx->user_data);
    }
}

void can_error_init(can_error_ctx_t *ctx,
                    can_busoff_cb_t on_busoff,
                    can_state_change_cb_t on_state_change,
                    void *user_data)
{
    memset(ctx, 0, sizeof(*ctx));
    ctx->state           = CAN_BUS_ERROR_ACTIVE;
    ctx->on_busoff       = on_busoff;
    ctx->on_state_change = on_state_change;
    ctx->user_data       = user_data;
}

void can_error_report(can_error_ctx_t *ctx, can_err_event_t event)
{
    if (ctx->state == CAN_BUS_OFF) return;

    switch (event) {
        case CAN_ERR_EVENT_TX_SUCCESS:
            if (ctx->tec >= 1U) ctx->tec -= 1U; else ctx->tec = 0;
            break;
        case CAN_ERR_EVENT_TX_ERROR:
        case CAN_ERR_EVENT_ACK_ERROR:
            ctx->tec += 8U;
            ctx->error_count++;
            break;
        case CAN_ERR_EVENT_RX_SUCCESS:
            if (ctx->rec > 0) ctx->rec -= 1U;
            break;
        case CAN_ERR_EVENT_RX_ERROR:
        case CAN_ERR_EVENT_STUFF_ERROR:
        case CAN_ERR_EVENT_FORM_ERROR:
        case CAN_ERR_EVENT_BIT_ERROR:
        case CAN_ERR_EVENT_CRC_ERROR:
            ctx->rec += 1U;
            ctx->error_count++;
            break;
        default:
            break;
    }

    if (ctx->tec > CAN_ERR_BUSOFF_THRESHOLD)
        ctx->tec = CAN_ERR_BUSOFF_THRESHOLD;

    update_state(ctx);
}

void can_error_busoff_recover(can_error_ctx_t *ctx)
{
    if (ctx->state != CAN_BUS_OFF) return;
    ctx->tec   = 0;
    ctx->rec   = 0;
    ctx->state = CAN_BUS_ERROR_ACTIVE;
    if (ctx->on_state_change)
        ctx->on_state_change(CAN_BUS_OFF, CAN_BUS_ERROR_ACTIVE, ctx->user_data);
}

can_bus_state_t can_error_get_state(const can_error_ctx_t *ctx) { return ctx->state; }
uint16_t        can_error_get_tec  (const can_error_ctx_t *ctx) { return ctx->tec;   }
uint16_t        can_error_get_rec  (const can_error_ctx_t *ctx) { return ctx->rec;   }
