/**
 * @file scemi_dpi_oop.h
 * @brief SCEMI DPI Functions for Object-Oriented API with chandle
 *
 * This header defines DPI functions that use chandle (opaque C pointers)
 * for dynamic pipe creation and management. This approach provides:
 * - True dynamic memory management
 * - Object lifetime tied to SystemVerilog object lifetime
 * - Direct pointer passing (no integer handle lookup)
 * - Better encapsulation
 *
 * Specification: SCEMI 2.4 with DPI extensions
 */

#ifndef SCEMI_DPI_OOP_H
#define SCEMI_DPI_OOP_H

#include "scemi_types.h"
#include "svdpi.h"

#ifdef __cplusplus
extern "C" {
#endif

// =============================================================================
// Pipe Creation and Destruction (chandle-based)
// =============================================================================

/**
 * @brief Create an input pipe and return chandle
 *
 * This function dynamically allocates a pipe context on the C heap and
 * returns an opaque pointer (chandle) to it. The SystemVerilog side stores
 * this chandle and uses it for all subsequent operations.
 *
 * @param name Pipe name (null-terminated string)
 * @param depth Pipe depth (buffer size)
 * @param max_payload_bytes Maximum payload size in bytes
 * @return chandle (void*) to pipe context, NULL on failure
 */
void* scemi_dpi_create_input_pipe(
    const char* name,
    int depth,
    int max_payload_bytes
);

/**
 * @brief Create an output pipe and return chandle
 *
 * @param name Pipe name (null-terminated string)
 * @param depth Pipe depth (buffer size)
 * @param max_payload_bytes Maximum payload size in bytes
 * @return chandle (void*) to pipe context, NULL on failure
 */
void* scemi_dpi_create_output_pipe(
    const char* name,
    int depth,
    int max_payload_bytes
);

/**
 * @brief Destroy a pipe and free all resources
 *
 * This function frees the C-side memory associated with the pipe.
 * It should be called from the SystemVerilog destructor or cleanup code.
 *
 * @param handle chandle (void*) to pipe context
 */
void scemi_dpi_destroy_pipe(void* handle);

// =============================================================================
// Input Pipe Operations (chandle-based)
// =============================================================================

/**
 * @brief Blocking receive from input pipe
 *
 * This function blocks (using condition variables) until data is available.
 * It's designed to be called from C/HVL side.
 *
 * @param handle chandle to pipe context
 * @param data Output buffer for received bytes
 * @param max_bytes Maximum buffer size
 * @param num_bytes_received Output: actual bytes received
 * @return SCEMI_OK on success, error code otherwise
 */
int scemi_dpi_input_receive(
    void* handle,
    unsigned char* data,
    int max_bytes,
    int* num_bytes_received
);

/**
 * @brief Non-blocking try receive from input pipe
 *
 * Called from HDL side via DPI.
 *
 * @param handle chandle to pipe context
 * @param data Output buffer
 * @param max_bytes Maximum buffer size
 * @param num_bytes_received Output: actual bytes received
 * @return SCEMI_OK on success, SCEMI_PIPE_EMPTY if no data
 */
int scemi_dpi_input_try_receive(
    void* handle,
    unsigned char* data,
    int max_bytes,
    int* num_bytes_received
);

/**
 * @brief Check if input pipe has data available
 *
 * @param handle chandle to pipe context
 * @return 1 if data available, 0 otherwise
 */
int scemi_dpi_input_can_receive(void* handle);

// =============================================================================
// Output Pipe Operations (chandle-based)
// =============================================================================

/**
 * @brief Blocking send to output pipe
 *
 * Called from HDL side. Blocks (via polling) until space is available.
 *
 * @param handle chandle to pipe context
 * @param data Data to send
 * @param num_bytes Number of bytes to send
 * @return SCEMI_OK on success, error code otherwise
 */
int scemi_dpi_output_send(
    void* handle,
    const unsigned char* data,
    int num_bytes
);

/**
 * @brief Non-blocking try send to output pipe
 *
 * @param handle chandle to pipe context
 * @param data Data to send
 * @param num_bytes Number of bytes
 * @return SCEMI_OK on success, SCEMI_PIPE_FULL if no space
 */
int scemi_dpi_output_try_send(
    void* handle,
    const unsigned char* data,
    int num_bytes
);

/**
 * @brief Check if output pipe has space
 *
 * @param handle chandle to pipe context
 * @return 1 if space available, 0 otherwise
 */
int scemi_dpi_output_can_send(void* handle);

/**
 * @brief Flush output pipe
 *
 * @param handle chandle to pipe context
 * @return SCEMI_OK if empty, SCEMI_PIPE_FULL otherwise
 */
int scemi_dpi_output_flush(void* handle);

// =============================================================================
// Query Functions (chandle-based)
// =============================================================================

/**
 * @brief Get current pipe depth
 *
 * @param handle chandle to pipe context
 * @return Current number of elements, -1 on error
 */
int scemi_dpi_get_depth(void* handle);

/**
 * @brief Check if pipe is empty
 *
 * @param handle chandle to pipe context
 * @return 1 if empty, 0 otherwise, -1 on error
 */
int scemi_dpi_is_empty(void* handle);

/**
 * @brief Check if pipe is full
 *
 * @param handle chandle to pipe context
 * @return 1 if full, 0 otherwise, -1 on error
 */
int scemi_dpi_is_full(void* handle);

/**
 * @brief Get pipe attributes
 *
 * @param handle chandle to pipe context
 * @param attr Output: pipe attributes structure
 * @return SCEMI_OK on success, error code otherwise
 */
int scemi_dpi_get_pipe_attr(
    void* handle,
    scemi_pipe_attr_t* attr
);

/**
 * @brief Get pipe statistics
 *
 * @param handle chandle to pipe context
 * @param stats Output: pipe statistics structure
 * @return SCEMI_OK on success, error code otherwise
 */
int scemi_dpi_get_pipe_stats(
    void* handle,
    scemi_pipe_stats_t* stats
);

// =============================================================================
// Callback Support (chandle-based)
// =============================================================================

/**
 * @brief Set notification callback
 *
 * @param handle chandle to pipe context
 * @param callback Callback function pointer
 * @param user_data User-provided context
 * @return SCEMI_OK on success, error code otherwise
 */
int scemi_dpi_set_notify_callback(
    void* handle,
    scemi_notify_callback_t callback,
    void* user_data
);

#ifdef __cplusplus
}
#endif

#endif // SCEMI_DPI_OOP_H
