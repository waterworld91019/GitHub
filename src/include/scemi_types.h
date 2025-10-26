/**
 * @file scemi_types.h
 * @brief SCEMI Type Definitions for C/C++ DPI Implementation
 *
 * This file defines C/C++ types and constants that correspond to the
 * SystemVerilog SCEMI types defined in scemi_types.svh.
 *
 * Specification: SCEMI 2.4 (Standard Co-Emulation Modeling Interface)
 */

#ifndef SCEMI_TYPES_H
#define SCEMI_TYPES_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// =============================================================================
// SCEMI Status Codes
// =============================================================================
typedef enum {
    SCEMI_OK                = 0,    /**< Operation successful */
    SCEMI_ERROR             = 1,    /**< General error */
    SCEMI_PIPE_FULL         = 2,    /**< Pipe is full, cannot send */
    SCEMI_PIPE_EMPTY        = 3,    /**< Pipe is empty, cannot receive */
    SCEMI_TIMEOUT           = 4,    /**< Operation timed out */
    SCEMI_INVALID_PARAM     = 5,    /**< Invalid parameter */
    SCEMI_NOT_INITIALIZED   = 6     /**< Pipe not initialized */
} scemi_status_t;

// =============================================================================
// SCEMI Pipe Direction
// =============================================================================
typedef enum {
    SCEMI_INPUT_PIPE  = 0,    /**< Data flows from HVL/C to HDL */
    SCEMI_OUTPUT_PIPE = 1     /**< Data flows from HDL to HVL/C */
} scemi_pipe_direction_t;

// =============================================================================
// SCEMI Constants
// =============================================================================
#define SCEMI_MAX_PIPE_NAME_LEN     256
#define SCEMI_MAX_PIPE_DEPTH        1024
#define SCEMI_DEFAULT_DEPTH         16
#define SCEMI_MAX_PAYLOAD_BYTES     4096

// =============================================================================
// SCEMI Pipe Handle Type
// =============================================================================
typedef int32_t scemi_pipe_handle_t;
#define SCEMI_INVALID_HANDLE        ((scemi_pipe_handle_t)-1)

// =============================================================================
// SCEMI Pipe Attributes
// =============================================================================
typedef struct {
    char name[SCEMI_MAX_PIPE_NAME_LEN];     /**< Pipe name */
    scemi_pipe_direction_t direction;        /**< Pipe direction */
    uint32_t depth;                          /**< Pipe depth (buffer size) */
    uint32_t max_payload_bytes;              /**< Maximum payload size in bytes */
    bool blocking_mode;                      /**< Blocking mode enabled */
} scemi_pipe_attr_t;

// =============================================================================
// SCEMI Pipe Statistics
// =============================================================================
typedef struct {
    uint64_t total_transactions;    /**< Total number of transactions */
    uint64_t total_bytes;            /**< Total bytes transferred */
    uint32_t current_depth;          /**< Current number of elements in pipe */
    uint32_t peak_depth;             /**< Peak depth reached */
    uint32_t overflow_count;         /**< Number of overflow events */
    uint32_t underflow_count;        /**< Number of underflow events */
} scemi_pipe_stats_t;

// =============================================================================
// Callback Function Types
// =============================================================================

/**
 * @brief Callback function type for pipe notifications
 * @param handle Pipe handle
 * @param user_data User-provided context data
 */
typedef void (*scemi_notify_callback_t)(scemi_pipe_handle_t handle, void* user_data);

// =============================================================================
// Utility Functions
// =============================================================================

/**
 * @brief Convert status code to string
 * @param status Status code
 * @return String representation of status
 */
const char* scemi_status_to_string(scemi_status_t status);

#ifdef __cplusplus
}
#endif

#endif // SCEMI_TYPES_H
