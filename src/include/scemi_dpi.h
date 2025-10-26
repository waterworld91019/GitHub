/**
 * @file scemi_dpi.h
 * @brief SCEMI DPI Function Declarations
 *
 * This file declares all DPI functions for SCEMI Dynamic Pipes.
 * These functions are called from SystemVerilog via the DPI interface.
 *
 * Specification: SCEMI 2.4 (Standard Co-Emulation Modeling Interface)
 */

#ifndef SCEMI_DPI_H
#define SCEMI_DPI_H

#include "scemi_types.h"
#include "svdpi.h"  // SystemVerilog DPI header

#ifdef __cplusplus
extern "C" {
#endif

// =============================================================================
// Pipe Management Functions
// =============================================================================

/**
 * @brief Initialize a SCEMI pipe
 * @param name Pipe name (null-terminated string)
 * @param direction Pipe direction (0=input, 1=output)
 * @param depth Pipe depth (buffer size)
 * @param max_payload_bytes Maximum payload size in bytes
 * @return Pipe handle on success, SCEMI_INVALID_HANDLE on failure
 */
scemi_pipe_handle_t scemi_dpi_pipe_init(
    const char* name,
    int direction,
    int depth,
    int max_payload_bytes
);

/**
 * @brief Close and cleanup a SCEMI pipe
 * @param handle Pipe handle
 * @return SCEMI_OK on success, error code otherwise
 */
int scemi_dpi_pipe_close(scemi_pipe_handle_t handle);

/**
 * @brief Reset a SCEMI pipe (clear all data)
 * @param handle Pipe handle
 * @return SCEMI_OK on success, error code otherwise
 */
int scemi_dpi_pipe_reset(scemi_pipe_handle_t handle);

// =============================================================================
// Input Pipe Functions (HVL/C -> HDL)
// =============================================================================

/**
 * @brief Send data to input pipe (C side, called from HVL/C)
 * @param handle Pipe handle
 * @param data Pointer to byte array
 * @param num_bytes Number of bytes to send
 * @return SCEMI_OK on success, error code otherwise
 */
int scemi_dpi_input_pipe_send(
    scemi_pipe_handle_t handle,
    const unsigned char* data,
    int num_bytes
);

/**
 * @brief Try to send data to input pipe (non-blocking)
 * @param handle Pipe handle
 * @param data Pointer to byte array
 * @param num_bytes Number of bytes to send
 * @return SCEMI_OK on success, SCEMI_PIPE_FULL if full, error code otherwise
 */
int scemi_dpi_input_pipe_try_send(
    scemi_pipe_handle_t handle,
    const unsigned char* data,
    int num_bytes
);

/**
 * @brief Receive data from input pipe (HDL side, called from SV)
 * @param handle Pipe handle
 * @param data Pointer to buffer to receive bytes
 * @param max_bytes Maximum number of bytes buffer can hold
 * @param num_bytes_received Output: actual number of bytes received
 * @return SCEMI_OK on success, error code otherwise
 */
int scemi_dpi_input_pipe_receive(
    scemi_pipe_handle_t handle,
    unsigned char* data,
    int max_bytes,
    int* num_bytes_received
);

/**
 * @brief Try to receive data from input pipe (non-blocking)
 * @param handle Pipe handle
 * @param data Pointer to buffer to receive bytes
 * @param max_bytes Maximum number of bytes buffer can hold
 * @param num_bytes_received Output: actual number of bytes received
 * @return SCEMI_OK on success, SCEMI_PIPE_EMPTY if empty, error code otherwise
 */
int scemi_dpi_input_pipe_try_receive(
    scemi_pipe_handle_t handle,
    unsigned char* data,
    int max_bytes,
    int* num_bytes_received
);

/**
 * @brief Check if input pipe can send (has space)
 * @param handle Pipe handle
 * @return 1 if can send, 0 otherwise
 */
int scemi_dpi_input_pipe_can_send(scemi_pipe_handle_t handle);

/**
 * @brief Check if input pipe can receive (has data)
 * @param handle Pipe handle
 * @return 1 if can receive, 0 otherwise
 */
int scemi_dpi_input_pipe_can_receive(scemi_pipe_handle_t handle);

// =============================================================================
// Output Pipe Functions (HDL -> HVL/C)
// =============================================================================

/**
 * @brief Send data to output pipe (HDL side, called from SV)
 * @param handle Pipe handle
 * @param data Pointer to byte array
 * @param num_bytes Number of bytes to send
 * @return SCEMI_OK on success, error code otherwise
 */
int scemi_dpi_output_pipe_send(
    scemi_pipe_handle_t handle,
    const unsigned char* data,
    int num_bytes
);

/**
 * @brief Try to send data to output pipe (non-blocking)
 * @param handle Pipe handle
 * @param data Pointer to byte array
 * @param num_bytes Number of bytes to send
 * @return SCEMI_OK on success, SCEMI_PIPE_FULL if full, error code otherwise
 */
int scemi_dpi_output_pipe_try_send(
    scemi_pipe_handle_t handle,
    const unsigned char* data,
    int num_bytes
);

/**
 * @brief Receive data from output pipe (C side, called from HVL/C)
 * @param handle Pipe handle
 * @param data Pointer to buffer to receive bytes
 * @param max_bytes Maximum number of bytes buffer can hold
 * @param num_bytes_received Output: actual number of bytes received
 * @return SCEMI_OK on success, error code otherwise
 */
int scemi_dpi_output_pipe_receive(
    scemi_pipe_handle_t handle,
    unsigned char* data,
    int max_bytes,
    int* num_bytes_received
);

/**
 * @brief Try to receive data from output pipe (non-blocking)
 * @param handle Pipe handle
 * @param data Pointer to buffer to receive bytes
 * @param max_bytes Maximum number of bytes buffer can hold
 * @param num_bytes_received Output: actual number of bytes received
 * @return SCEMI_OK on success, SCEMI_PIPE_EMPTY if empty, error code otherwise
 */
int scemi_dpi_output_pipe_try_receive(
    scemi_pipe_handle_t handle,
    unsigned char* data,
    int max_bytes,
    int* num_bytes_received
);

/**
 * @brief Check if output pipe can send (has space)
 * @param handle Pipe handle
 * @return 1 if can send, 0 otherwise
 */
int scemi_dpi_output_pipe_can_send(scemi_pipe_handle_t handle);

/**
 * @brief Check if output pipe can receive (has data)
 * @param handle Pipe handle
 * @return 1 if can receive, 0 otherwise
 */
int scemi_dpi_output_pipe_can_receive(scemi_pipe_handle_t handle);

// =============================================================================
// Notification Functions
// =============================================================================

/**
 * @brief Set notification callback for pipe events
 * @param handle Pipe handle
 * @param callback Callback function
 * @param user_data User context data
 * @return SCEMI_OK on success, error code otherwise
 */
int scemi_dpi_pipe_set_notify_callback(
    scemi_pipe_handle_t handle,
    scemi_notify_callback_t callback,
    void* user_data
);

/**
 * @brief Notify HDL side that pipe state changed (called from C)
 * @param handle Pipe handle
 * @return SCEMI_OK on success, error code otherwise
 */
int scemi_dpi_notify_hdl(scemi_pipe_handle_t handle);

/**
 * @brief Notify C side that pipe state changed (called from HDL)
 * @param handle Pipe handle
 * @return SCEMI_OK on success, error code otherwise
 */
int scemi_dpi_notify_c(scemi_pipe_handle_t handle);

// =============================================================================
// Flush Functions
// =============================================================================

/**
 * @brief Flush pipe (ensure all data is processed)
 * @param handle Pipe handle
 * @return SCEMI_OK on success, error code otherwise
 */
int scemi_dpi_pipe_flush(scemi_pipe_handle_t handle);

/**
 * @brief Try to flush pipe (non-blocking)
 * @param handle Pipe handle
 * @return SCEMI_OK if flushed, SCEMI_PIPE_FULL if not empty, error code otherwise
 */
int scemi_dpi_pipe_try_flush(scemi_pipe_handle_t handle);

// =============================================================================
// Query Functions
// =============================================================================

/**
 * @brief Get pipe attributes
 * @param handle Pipe handle
 * @param attr Output: pipe attributes
 * @return SCEMI_OK on success, error code otherwise
 */
int scemi_dpi_pipe_get_attr(
    scemi_pipe_handle_t handle,
    scemi_pipe_attr_t* attr
);

/**
 * @brief Get pipe statistics
 * @param handle Pipe handle
 * @param stats Output: pipe statistics
 * @return SCEMI_OK on success, error code otherwise
 */
int scemi_dpi_pipe_get_stats(
    scemi_pipe_handle_t handle,
    scemi_pipe_stats_t* stats
);

/**
 * @brief Get current pipe depth (number of elements)
 * @param handle Pipe handle
 * @return Current depth, or -1 on error
 */
int scemi_dpi_pipe_get_depth(scemi_pipe_handle_t handle);

/**
 * @brief Check if pipe is empty
 * @param handle Pipe handle
 * @return 1 if empty, 0 if not empty, -1 on error
 */
int scemi_dpi_pipe_is_empty(scemi_pipe_handle_t handle);

/**
 * @brief Check if pipe is full
 * @param handle Pipe handle
 * @return 1 if full, 0 if not full, -1 on error
 */
int scemi_dpi_pipe_is_full(scemi_pipe_handle_t handle);

#ifdef __cplusplus
}
#endif

#endif // SCEMI_DPI_H
