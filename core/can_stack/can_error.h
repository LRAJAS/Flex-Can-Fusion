/**
 * @file    can_error.h
 * @brief   FlexCAN Core — CAN Bus Error State Machine
 */

#ifndef CAN_ERROR_H
#define CAN_ERROR_H

#include <stdint.h>
#include <stdbool.h>
#include "../../include/flexcan_error.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CAN_ERR_PASSIVE_THRESHOLD  128U
#define CAN_ERR_BUSOFF_THRESHOLD   256U

typedef enum {
    CAN_BUS_ERROR_ACTIVE  = 0,
    CAN_BUS_ERROR_PASSIVE = 1,
    CAN_BUS_OFF           = 2,
} can_bus_state_t;

typedef enum {
    CAN_ERR_EVENT_TX_SUCCESS  = 0,
    CAN_ERR_EVENT_TX_ERROR    = 1,
    CAN_ERR_EVENT_RX_SUCCESS  = 2,
    CAN_ERR_EVENT_RX_ERROR    = 3,
    CAN_ERR_EVENT_STUFF_ERROR = 4,
    CAN_ERR_EVENT_FORM_ERROR  = 5,
    CAN_ERR_EVENT_ACK_ERROR   = 6,
    CAN_ERR_EVENT_BIT_ERROR   = 7,
    CAN_ERR_EVENT_CRC_ERROR   = 8,
} can_err_event_t;

typedef void (*can_busoff_cb_t)(void *user_data);
typedef void (*can_state_change_cb_t)(can_bus_state_t old_state,
                                      can_bus_state_t new_state,
                                      void *user_data);

typedef struct {
    uint16_t              tec;
    uint16_t              rec;
    can_bus_state_t       state;
    uint32_t              error_count;
    uint32_t              busoff_count;
    can_busoff_cb_t       on_busoff;
    can_state_change_cb_t on_state_change;
    void                 *user_data;
} can_error_ctx_t;

void            can_error_init        (can_error_ctx_t *ctx,
                                       can_busoff_cb_t on_busoff,
                                       can_state_change_cb_t on_state_change,
                                       void *user_data);
void            can_error_report      (can_error_ctx_t *ctx, can_err_event_t event);
void            can_error_busoff_recover(can_error_ctx_t *ctx);
can_bus_state_t can_error_get_state   (const can_error_ctx_t *ctx);
uint16_t        can_error_get_tec     (const can_error_ctx_t *ctx);
uint16_t        can_error_get_rec     (const can_error_ctx_t *ctx);

#ifdef __cplusplus
}
#endif

#endif /* CAN_ERROR_H */
