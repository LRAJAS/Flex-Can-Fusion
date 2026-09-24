/**
 * @file    flexcan_controller.h
 * @brief   FlexCAN — Unified Controller Interface (C VTable)
 *
 * Defines the abstract controller interface that every CAN controller
 * port must implement. Application code interacts only through
 * flexcan_controller_t and never calls controller-specific functions
 * (e.g. mcp2515_transmit) directly.
 *
 * Usage:
 *   flexcan_controller_t ctrl;
 *   mcp2515_get_controller(&my_mcp2515, &ctrl);
 *   ctrl.ops->transmit(&ctrl, &frame);
 *
 * Adding a new controller:
 *   See docs/guides/WritingControllers.md
 */

#ifndef FLEXCAN_CONTROLLER_H
#define FLEXCAN_CONTROLLER_H

#include "flexcan_types.h"
#include "flexcan_error.h"

#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * Status Codes
 *
 * Every public API function returns flexcan_status_t.
 * Internal functions may use bool or local enums but must not appear
 * in public headers.
 * ========================================================================= */

typedef enum {
    FLEXCAN_OK                  = 0,  /**< Operation succeeded                */
    FLEXCAN_ERR_INVALID_PARAM   = 1,  /**< NULL pointer or out-of-range value */
    FLEXCAN_ERR_TIMEOUT         = 2,  /**< Hardware did not respond in time   */
    FLEXCAN_ERR_BUS_OFF         = 3,  /**< Controller is in bus-off state     */
    FLEXCAN_ERR_NOT_INITIALIZED = 4,  /**< init() was not called first        */
    FLEXCAN_ERR_BUFFER_FULL     = 5,  /**< TX buffer has no free slot         */
    FLEXCAN_ERR_NO_DATA         = 6,  /**< RX buffer is empty                 */
    FLEXCAN_ERR_HARDWARE        = 7,  /**< Unrecoverable peripheral fault     */
} flexcan_status_t;

/* =========================================================================
 * Acceptance Filter
 * ========================================================================= */

typedef struct {
    uint32_t id;        /**< CAN ID to match                                 */
    uint32_t mask;      /**< Bits set to 1 must match id exactly             */
    bool     extended;  /**< true = 29-bit extended ID, false = 11-bit std   */
    uint8_t  rx_buffer; /**< Target RX buffer index (controller-specific)    */
} flexcan_filter_t;

/* =========================================================================
 * Forward declaration
 * ========================================================================= */

typedef struct flexcan_controller_t flexcan_controller_t;

/* =========================================================================
 * Controller Operations VTable
 *
 * Every CAN controller port fills in this struct.
 * NULL entries mean "not supported by this controller."
 * Application code must check for NULL before calling optional operations.
 * ========================================================================= */

typedef struct {
    /**
     * @brief  Initialize the controller hardware.
     *
     * Must be the first operation called on a controller. Configures the
     * physical CAN controller, applies bit timing, and enters normal mode.
     *
     * @param  ctrl  Controller instance.
     * @return FLEXCAN_OK on success.
     *         FLEXCAN_ERR_HARDWARE if the controller does not respond.
     *         FLEXCAN_ERR_INVALID_PARAM if ctx is NULL or misconfigured.
     */
    flexcan_status_t (*init)(flexcan_controller_t *ctrl);

    /**
     * @brief  Transmit one CAN frame.
     *
     * Non-blocking: returns immediately if a TX buffer is available.
     *
     * @param  ctrl   Controller instance.
     * @param  frame  Frame to transmit. Must not be NULL.
     * @return FLEXCAN_OK if the frame was accepted into a TX buffer.
     *         FLEXCAN_ERR_BUFFER_FULL if no TX buffer is available.
     *         FLEXCAN_ERR_BUS_OFF if the controller is in bus-off state.
     *         FLEXCAN_ERR_NOT_INITIALIZED if init() was not called.
     */
    flexcan_status_t (*transmit)(flexcan_controller_t       *ctrl,
                                 const can_frame_t          *frame);

    /**
     * @brief  Receive one CAN frame.
     *
     * Non-blocking: returns FLEXCAN_ERR_NO_DATA if the RX buffer is empty.
     *
     * @param  ctrl       Controller instance.
     * @param  frame_out  Output frame buffer. Must not be NULL.
     * @return FLEXCAN_OK if a frame was read into frame_out.
     *         FLEXCAN_ERR_NO_DATA if no frame is available.
     *         FLEXCAN_ERR_NOT_INITIALIZED if init() was not called.
     *         FLEXCAN_ERR_HARDWARE on peripheral fault.
     */
    flexcan_status_t (*receive)(flexcan_controller_t *ctrl,
                                can_frame_t          *frame_out);

    /**
     * @brief  Query the current bus error state.
     *
     * Pure query — must not perform hardware I/O.
     *
     * @param  ctrl       Controller instance.
     * @param  state_out  Output bus state. Must not be NULL.
     * @return FLEXCAN_OK always (state is always readable).
     *         FLEXCAN_ERR_NOT_INITIALIZED if init() was not called.
     */
    flexcan_status_t (*get_bus_state)(flexcan_controller_t *ctrl,
                                      flexcan_bus_state_t  *state_out);

    /**
     * @brief  Set an acceptance filter.
     *
     * May be NULL if the controller does not support hardware filtering.
     * Valid filter index range is controller-specific.
     *
     * @param  ctrl    Controller instance.
     * @param  index   Filter slot index (0-based).
     * @param  filter  Filter configuration. Must not be NULL.
     * @return FLEXCAN_OK on success.
     *         FLEXCAN_ERR_INVALID_PARAM if index is out of range.
     *         FLEXCAN_ERR_NOT_INITIALIZED if init() was not called.
     */
    flexcan_status_t (*set_filter)(flexcan_controller_t   *ctrl,
                                   uint8_t                 index,
                                   const flexcan_filter_t *filter);

    /**
     * @brief  Release hardware resources.
     *
     * Puts the controller in a low-power or reset state. Optional.
     * May be NULL if the controller does not support deinitialization.
     *
     * @param  ctrl  Controller instance.
     */
    void (*deinit)(flexcan_controller_t *ctrl);

} flexcan_controller_ops_t;

/* =========================================================================
 * Controller Instance
 *
 * One instance per physical CAN controller on the board.
 * The ctx field holds controller-specific state (e.g. mcp2515_t *).
 *
 * Controllers are populated via their own get_controller() function:
 *   mcp2515_get_controller(&my_mcp2515, &ctrl);
 *
 * Application code then uses only the ops interface:
 *   ctrl.ops->init(&ctrl);
 *   ctrl.ops->transmit(&ctrl, &frame);
 * ========================================================================= */

struct flexcan_controller_t {
    const flexcan_controller_ops_t *ops; /**< Filled by controller port init  */
    void                           *ctx; /**< Controller-specific context ptr */
};

/* =========================================================================
 * Convenience macros
 * ========================================================================= */

/** Safe transmit — checks ops and init state before calling */
#define FLEXCAN_TRANSMIT(ctrl, frame) \
    ((ctrl)->ops && (ctrl)->ops->transmit \
        ? (ctrl)->ops->transmit((ctrl), (frame)) \
        : FLEXCAN_ERR_NOT_INITIALIZED)

/** Safe receive — checks ops before calling */
#define FLEXCAN_RECEIVE(ctrl, frame_out) \
    ((ctrl)->ops && (ctrl)->ops->receive \
        ? (ctrl)->ops->receive((ctrl), (frame_out)) \
        : FLEXCAN_ERR_NOT_INITIALIZED)

/** Safe bus state query */
#define FLEXCAN_GET_BUS_STATE(ctrl, state_out) \
    ((ctrl)->ops && (ctrl)->ops->get_bus_state \
        ? (ctrl)->ops->get_bus_state((ctrl), (state_out)) \
        : FLEXCAN_ERR_NOT_INITIALIZED)

#ifdef __cplusplus
}
#endif

#endif /* FLEXCAN_CONTROLLER_H */
