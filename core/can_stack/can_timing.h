/**
 * @file    can_timing.h
 * @brief   FlexCAN Core — CAN Bit Timing Configuration
 */

#ifndef CAN_TIMING_H
#define CAN_TIMING_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t baud_rate;
    uint32_t clock_hz;
    uint16_t brp;
    uint8_t  prop_seg;
    uint8_t  phase_seg1;
    uint8_t  phase_seg2;
    uint8_t  sjw;
    uint8_t  sample_point_pct;
} can_timing_config_t;

/* ---- STM32F4 APB1 @ 42 MHz ---- */
/* Verified: 42MHz / (7 x 12)  = 500000 bps, SP = 83% */
extern const can_timing_config_t CAN_TIMING_STM32F4_500K;
/* Verified: 42MHz / (14 x 12) = 250000 bps, SP = 83% */
extern const can_timing_config_t CAN_TIMING_STM32F4_250K;

/* ---- MCP2515 with 16 MHz crystal ---- */
/* Verified: 16MHz / (4 x 8) = 500000 bps, SP = 75% */
extern const can_timing_config_t CAN_TIMING_MCP2515_16MHz_500K;
/* Verified: 16MHz / (8 x 8) = 250000 bps, SP = 75% */
extern const can_timing_config_t CAN_TIMING_MCP2515_16MHz_250K;

/* ---- MCP2515 with 8 MHz crystal (the modules on hand) ---- */
/* Verified: 8MHz / (2 x 8) = 500000 bps, SP = 75% */
extern const can_timing_config_t CAN_TIMING_MCP2515_8MHz_500K;
/* Verified: 8MHz / (4 x 8) = 250000 bps, SP = 75% */
extern const can_timing_config_t CAN_TIMING_MCP2515_8MHz_250K;

bool     can_timing_validate   (const can_timing_config_t *cfg);
uint32_t can_timing_actual_baud(const can_timing_config_t *cfg);
bool     can_timing_compute    (can_timing_config_t *cfg,
                                uint32_t baud_rate, uint32_t clock_hz);

#ifdef __cplusplus
}
#endif

#endif /* CAN_TIMING_H */
