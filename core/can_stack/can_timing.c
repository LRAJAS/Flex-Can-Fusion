/**
 * @file    can_timing.c
 * @brief   FlexCAN Core — Bit Timing Implementation
 */

#include "can_timing.h"

/* ---- STM32F4 APB1 @ 42 MHz ---- */

const can_timing_config_t CAN_TIMING_STM32F4_500K = {
    .baud_rate = 500000, .clock_hz = 42000000,
    .brp = 7, .prop_seg = 1, .phase_seg1 = 8, .phase_seg2 = 2,
    .sjw = 1, .sample_point_pct = 83,
};

const can_timing_config_t CAN_TIMING_STM32F4_250K = {
    .baud_rate = 250000, .clock_hz = 42000000,
    .brp = 14, .prop_seg = 1, .phase_seg1 = 8, .phase_seg2 = 2,
    .sjw = 1, .sample_point_pct = 83,
};

/* ---- MCP2515 with 16 MHz crystal ---- */

const can_timing_config_t CAN_TIMING_MCP2515_16MHz_500K = {
    .baud_rate = 500000, .clock_hz = 16000000,
    .brp = 4, .prop_seg = 1, .phase_seg1 = 4, .phase_seg2 = 2,
    .sjw = 1, .sample_point_pct = 75,
};

const can_timing_config_t CAN_TIMING_MCP2515_16MHz_250K = {
    .baud_rate = 250000, .clock_hz = 16000000,
    .brp = 8, .prop_seg = 1, .phase_seg1 = 4, .phase_seg2 = 2,
    .sjw = 1, .sample_point_pct = 75,
};

/* ---- MCP2515 with 8 MHz crystal (the modules on hand) ---- */

const can_timing_config_t CAN_TIMING_MCP2515_8MHz_500K = {
    .baud_rate = 500000, .clock_hz = 8000000,
    .brp = 2, .prop_seg = 1, .phase_seg1 = 4, .phase_seg2 = 2,
    .sjw = 1, .sample_point_pct = 75,
};

const can_timing_config_t CAN_TIMING_MCP2515_8MHz_250K = {
    .baud_rate = 250000, .clock_hz = 8000000,
    .brp = 4, .prop_seg = 1, .phase_seg1 = 4, .phase_seg2 = 2,
    .sjw = 1, .sample_point_pct = 75,
};

/* ---- API ---- */

bool can_timing_validate(const can_timing_config_t *cfg)
{
    if (!cfg || cfg->brp == 0) return false;
    uint32_t nTq = 1U + cfg->prop_seg + cfg->phase_seg1 + cfg->phase_seg2;
    if (nTq < 3 || nTq > 25) return false;
    uint32_t actual = cfg->clock_hz / (cfg->brp * nTq);
    uint32_t diff = (actual > cfg->baud_rate)
                  ? (actual - cfg->baud_rate)
                  : (cfg->baud_rate - actual);
    return (diff * 100U / cfg->baud_rate) < 2U;
}

uint32_t can_timing_actual_baud(const can_timing_config_t *cfg)
{
    if (!cfg || cfg->brp == 0) return 0;
    uint32_t nTq = 1U + cfg->prop_seg + cfg->phase_seg1 + cfg->phase_seg2;
    return cfg->clock_hz / (cfg->brp * nTq);
}

bool can_timing_compute(can_timing_config_t *cfg,
                        uint32_t baud_rate, uint32_t clock_hz)
{
    if (!cfg || baud_rate == 0 || clock_hz == 0) return false;
    for (uint16_t brp = 1; brp <= 64; brp++) {
        uint32_t nTq = clock_hz / (brp * baud_rate);
        if (nTq < 4 || nTq > 25) continue;
        uint8_t prop = 1;
        uint8_t seg1 = (uint8_t)((nTq - 1U - prop) * 2U / 3U);
        uint8_t seg2 = (uint8_t)(nTq - 1U - prop - seg1);
        if (seg1 < 1 || seg1 > 8 || seg2 < 2 || seg2 > 8) continue;
        cfg->baud_rate        = baud_rate;
        cfg->clock_hz         = clock_hz;
        cfg->brp              = (uint16_t)brp;
        cfg->prop_seg         = prop;
        cfg->phase_seg1       = seg1;
        cfg->phase_seg2       = seg2;
        cfg->sjw              = 1;
        cfg->sample_point_pct = (uint8_t)((1U + prop + seg1) * 100U / nTq);
        return true;
    }
    return false;
}
