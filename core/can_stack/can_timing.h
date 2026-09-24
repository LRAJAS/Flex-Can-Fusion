/**
 * @file    can_timing.h
 * @brief   FlexCAN Core — Bit Timing Configuration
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

/* Verified: 42MHz/(7×12)=500000bps, SP=83% */
extern const can_timing_config_t CAN_TIMING_STM32F4_500K;
/* Verified: 42MHz/(14×12)=250000bps, SP=83% */
extern const can_timing_config_t CAN_TIMING_STM32F4_250K;
/* Verified: 16MHz/(4×8)=500000bps, SP=75% */
extern const can_timing_config_t CAN_TIMING_MCP2515_16MHz_500K;
/* Verified: 16MHz/(8×8)=250000bps, SP=75% */
extern const can_timing_config_t CAN_TIMING_MCP2515_16MHz_250K;

bool     can_timing_validate   (const can_timing_config_t *cfg);
uint32_t can_timing_actual_baud(const can_timing_config_t *cfg);
bool     can_timing_compute    (can_timing_config_t *cfg,
                                uint32_t baud_rate, uint32_t clock_hz);

#ifdef __cplusplus
}
#endif

#endif /* CAN_TIMING_H */
