/**
 * @file    flexcan_error.h
 * @brief   FlexCAN — Public Bus State Type
 */

#ifndef FLEXCAN_ERROR_H
#define FLEXCAN_ERROR_H

#include "flexcan_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    FLEXCAN_BUS_ERROR_ACTIVE  = 0,
    FLEXCAN_BUS_ERROR_PASSIVE = 1,
    FLEXCAN_BUS_OFF           = 2,
} flexcan_bus_state_t;

#ifdef __cplusplus
}
#endif

#endif /* FLEXCAN_ERROR_H */
