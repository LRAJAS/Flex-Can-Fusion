/**
 * @file    test_can_frame.c
 * @brief   FlexCAN Core Unit Tests — host-buildable, no hardware required
 *
 * Build:
 *   cmake .. -DTARGET_PLATFORM=host && make && ctest
 */

#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "../../include/flexcan.h"
#include "../../core/can_stack/can_error.h"
#include "../../core/can_stack/can_timing.h"

/* =========================================================================
 * Test harness
 * ========================================================================= */

static int g_failures = 0;

#define RUN_TEST(name) \
    do { \
        if (name()) { printf("  PASS  " #name "\n"); } \
        else        { printf("  FAIL  " #name "\n"); g_failures++; } \
    } while(0)

static bool test_bit_packing(void)
{
    uint8_t buf[8] = {0};

    pack_i16_le(buf, 0, -1234);
    assert(unpack_i16_le(buf, 0) == -1234);

    pack_i16_le(buf, 2, 32767);
    assert(unpack_i16_le(buf, 2) == 32767);

    pack_i16_le(buf, 4, -32768);
    assert(unpack_i16_le(buf, 4) == -32768);

    pack_u32_le(buf, 0, 0xDEADBEEFU);
    assert(unpack_u32_le(buf, 0) == 0xDEADBEEFU);
    /* Explicit byte-order check */
    assert(buf[0] == 0xEF);
    assert(buf[1] == 0xBE);
    assert(buf[2] == 0xAD);
    assert(buf[3] == 0xDE);

    return true;
}

static bool test_frame_layout(void)
{
    can_frame_t f;
    memset(&f, 0, sizeof(f));
    f.id  = 0x7FFU;
    f.dlc = 8;
    f.data[0] = 0xAA;
    f.data[7] = 0x55;
    f.is_remote = false;

    assert(f.id  == 0x7FFU);
    assert(f.dlc == 8);
    assert(f.data[0] == 0xAA);
    assert(f.data[7] == 0x55);
    assert(FLEXCAN_MAX_DLC == 8);
    assert(FLEXCAN_STD_ID_MASK == 0x7FFU);
    return true;
}

static bool test_error_fsm_transitions(void)
{
    can_error_ctx_t ctx;
    can_error_init(&ctx, NULL, NULL, NULL);

    assert(can_error_get_state(&ctx) == CAN_BUS_ERROR_ACTIVE);
    assert(can_error_get_tec(&ctx) == 0);

    /* 16 TX errors × 8 = 128 → passive threshold */
    for (int i = 0; i < 16; i++)
        can_error_report(&ctx, CAN_ERR_EVENT_TX_ERROR);
    assert(can_error_get_state(&ctx) == CAN_BUS_ERROR_PASSIVE);

    /* 16 more × 8 = 128 additional → bus-off */
    for (int i = 0; i < 16; i++)
        can_error_report(&ctx, CAN_ERR_EVENT_TX_ERROR);
    assert(can_error_get_state(&ctx) == CAN_BUS_OFF);

    /* Events ignored in bus-off */
    can_error_report(&ctx, CAN_ERR_EVENT_TX_SUCCESS);
    assert(can_error_get_state(&ctx) == CAN_BUS_OFF);

    /* Recovery */
    can_error_busoff_recover(&ctx);
    assert(can_error_get_state(&ctx) == CAN_BUS_ERROR_ACTIVE);
    assert(can_error_get_tec(&ctx) == 0);
    return true;
}

static bool test_error_fsm_recovery(void)
{
    can_error_ctx_t ctx;
    can_error_init(&ctx, NULL, NULL, NULL);

    for (int i = 0; i < 10; i++)
        can_error_report(&ctx, CAN_ERR_EVENT_TX_ERROR);
    assert(can_error_get_tec(&ctx) == 80);

    can_error_report(&ctx, CAN_ERR_EVENT_TX_SUCCESS);
    assert(can_error_get_tec(&ctx) == 79);
    return true;
}

static bool test_timing_validate(void)
{
    assert(can_timing_validate(&CAN_TIMING_STM32F4_500K));
    assert(can_timing_validate(&CAN_TIMING_STM32F4_250K));
    assert(can_timing_validate(&CAN_TIMING_MCP2515_16MHz_500K));
    assert(can_timing_validate(&CAN_TIMING_MCP2515_16MHz_250K));
    assert(can_timing_validate(&CAN_TIMING_MCP2515_8MHz_500K));
    assert(can_timing_validate(&CAN_TIMING_MCP2515_8MHz_250K));

    assert(can_timing_actual_baud(&CAN_TIMING_STM32F4_500K) == 500000);
    assert(can_timing_actual_baud(&CAN_TIMING_STM32F4_250K) == 250000);
    assert(can_timing_actual_baud(&CAN_TIMING_MCP2515_16MHz_500K) == 500000);
    assert(can_timing_actual_baud(&CAN_TIMING_MCP2515_16MHz_250K) == 250000);
    assert(can_timing_actual_baud(&CAN_TIMING_MCP2515_8MHz_500K) == 500000);
    assert(can_timing_actual_baud(&CAN_TIMING_MCP2515_8MHz_250K) == 250000);
    return true;
}

static bool test_timing_compute(void)
{
    can_timing_config_t cfg;
    bool ok = can_timing_compute(&cfg, 500000, 42000000);
    assert(ok);
    assert(can_timing_validate(&cfg));
    uint32_t actual = can_timing_actual_baud(&cfg);
    uint32_t diff   = (actual > 500000) ? (actual - 500000) : (500000 - actual);
    assert((diff * 100U / 500000U) < 2U);
    return true;
}

/* =========================================================================
 * VTable interface test — mock controller implementing flexcan_controller_ops_t
 * ========================================================================= */

typedef struct { int init_called; int tx_count; can_frame_t last_rx; } mock_ctx_t;

static flexcan_status_t mock_init(flexcan_controller_t *c)
{
    ((mock_ctx_t *)c->ctx)->init_called = 1;
    return FLEXCAN_OK;
}
static flexcan_status_t mock_transmit(flexcan_controller_t *c, const can_frame_t *f)
{
    ((mock_ctx_t *)c->ctx)->tx_count++;
    (void)f;
    return FLEXCAN_OK;
}
static flexcan_status_t mock_receive(flexcan_controller_t *c, can_frame_t *out)
{
    *out = ((mock_ctx_t *)c->ctx)->last_rx;
    return FLEXCAN_OK;
}
static flexcan_status_t mock_get_bus_state(flexcan_controller_t *c, flexcan_bus_state_t *s)
{
    (void)c; *s = FLEXCAN_BUS_ERROR_ACTIVE; return FLEXCAN_OK;
}
static flexcan_status_t mock_set_filter(flexcan_controller_t *c, uint8_t idx,
                                         const flexcan_filter_t *f)
{
    (void)c; (void)idx; (void)f; return FLEXCAN_OK;
}
static void mock_deinit(flexcan_controller_t *c) { (void)c; }

static const flexcan_controller_ops_t mock_ops = {
    .init          = mock_init,
    .transmit      = mock_transmit,
    .receive       = mock_receive,
    .get_bus_state = mock_get_bus_state,
    .set_filter    = mock_set_filter,
    .deinit        = mock_deinit,
};

static bool test_vtable_interface(void)
{
    mock_ctx_t ctx = {0};
    ctx.last_rx.id  = 0x101U;
    ctx.last_rx.dlc = 4;
    ctx.last_rx.data[0] = 0xDE;
    ctx.last_rx.data[3] = 0xAD;

    flexcan_controller_t ctrl;
    ctrl.ops = &mock_ops;
    ctrl.ctx = &ctx;

    /* init */
    assert(ctrl.ops->init(&ctrl) == FLEXCAN_OK);
    assert(ctx.init_called == 1);

    /* transmit */
    can_frame_t tx = { .id = 0x200U, .dlc = 2, .data = {0x11, 0x22} };
    assert(ctrl.ops->transmit(&ctrl, &tx) == FLEXCAN_OK);
    assert(ctx.tx_count == 1);

    /* receive */
    can_frame_t rx = {0};
    assert(ctrl.ops->receive(&ctrl, &rx) == FLEXCAN_OK);
    assert(rx.id == 0x101U);
    assert(rx.data[0] == 0xDE);

    /* bus state */
    flexcan_bus_state_t state;
    assert(ctrl.ops->get_bus_state(&ctrl, &state) == FLEXCAN_OK);
    assert(state == FLEXCAN_BUS_ERROR_ACTIVE);

    /* set filter */
    flexcan_filter_t filt = { .id = 0x100U, .mask = 0x7F0U, .extended = false };
    assert(ctrl.ops->set_filter(&ctrl, 0, &filt) == FLEXCAN_OK);

    /* deinit — must not crash */
    ctrl.ops->deinit(&ctrl);

    return true;
}

/* =========================================================================
 * Main
 * ========================================================================= */

int main(void)
{
    printf("\n=== FlexCAN Core Unit Tests ===\n");
    RUN_TEST(test_bit_packing);
    RUN_TEST(test_frame_layout);
    RUN_TEST(test_error_fsm_transitions);
    RUN_TEST(test_error_fsm_recovery);
    RUN_TEST(test_timing_validate);
    RUN_TEST(test_timing_compute);
    RUN_TEST(test_vtable_interface);
    printf("================================\n");

    if (g_failures == 0) {
        printf("All tests PASSED.\n\n");
        return 0;
    }
    printf("%d test(s) FAILED.\n\n", g_failures);
    return 1;
}
