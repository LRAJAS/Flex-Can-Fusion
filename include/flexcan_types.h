/**
 * @file    flexcan_types.h
 * @brief   FlexCAN — Fundamental Public Types
 */

#ifndef FLEXCAN_TYPES_H
#define FLEXCAN_TYPES_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FLEXCAN_MAX_DLC      8U
#define FLEXCAN_STD_ID_MASK  0x7FFU
#define FLEXCAN_EXT_ID_FLAG  (1U << 31)

typedef struct {
    uint32_t id;
    uint8_t  dlc;
    uint8_t  data[FLEXCAN_MAX_DLC];
    bool     is_remote;
    uint32_t timestamp_us;
} can_frame_t;

static inline void pack_i16_le(uint8_t *buf, uint16_t offset, int16_t val)
{
    buf[offset]     = (uint8_t)(val & 0xFF);
    buf[offset + 1] = (uint8_t)((val >> 8) & 0xFF);
}

static inline int16_t unpack_i16_le(const uint8_t *buf, uint16_t offset)
{
    return (int16_t)((uint16_t)buf[offset] | ((uint16_t)buf[offset + 1] << 8));
}

static inline void pack_u32_le(uint8_t *buf, uint16_t offset, uint32_t val)
{
    buf[offset]     = (uint8_t)(val & 0xFF);
    buf[offset + 1] = (uint8_t)((val >> 8)  & 0xFF);
    buf[offset + 2] = (uint8_t)((val >> 16) & 0xFF);
    buf[offset + 3] = (uint8_t)((val >> 24) & 0xFF);
}

static inline uint32_t unpack_u32_le(const uint8_t *buf, uint16_t offset)
{
    return ((uint32_t)buf[offset])
         | ((uint32_t)buf[offset + 1] << 8)
         | ((uint32_t)buf[offset + 2] << 16)
         | ((uint32_t)buf[offset + 3] << 24);
}

#ifdef __cplusplus
}
#endif

#endif /* FLEXCAN_TYPES_H */
