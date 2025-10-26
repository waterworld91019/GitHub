/**
 * @file scemi_pipe_manager.cpp
 * @brief SCEMI Pipe Manager Implementation with Dynamic FIFO
 *
 * This file implements the C++ backend for SCEMI Dynamic Pipes using
 * dynamic memory management for FIFO buffers.
 *
 * Key Features:
 * - Dynamic memory allocation for pipe buffers
 * - Thread-safe FIFO operations
 * - Support for both blocking and non-blocking operations
 * - Notification callbacks for pipe state changes
 *
 * Specification: SCEMI 2.4 (Standard Co-Emulation Modeling Interface)
 */

#include "scemi_dpi.h"
#include "scemi_types.h"
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <queue>
#include <map>
#include <vector>
#include <mutex>
#include <condition_variable>
#include <memory>
#include <string>

// =============================================================================
// Dynamic FIFO Element Structure
// =============================================================================
struct FifoElement {
    std::vector<uint8_t> data;  // Dynamic byte array
    size_t size;                 // Size in bytes

    FifoElement() : size(0) {}

    FifoElement(const uint8_t* bytes, size_t len) : size(len) {
        data.resize(len);
        std::memcpy(data.data(), bytes, len);
    }
};

// =============================================================================
// SCEMI Pipe Context Structure
// =============================================================================
class ScemiPipeContext {
public:
    // Pipe attributes
    std::string name;
    scemi_pipe_direction_t direction;
    uint32_t depth;                     // Maximum FIFO depth
    uint32_t max_payload_bytes;
    bool blocking_mode;

    // FIFO storage
    std::queue<FifoElement> fifo;
    std::mutex fifo_mutex;
    std::condition_variable cv_not_empty;  // For blocking receive
    std::condition_variable cv_not_full;   // For blocking send

    // Statistics
    scemi_pipe_stats_t stats;

    // Notification callback
    scemi_notify_callback_t notify_callback;
    void* notify_user_data;

    // Constructor
    ScemiPipeContext(const char* pipe_name,
                     scemi_pipe_direction_t dir,
                     uint32_t pipe_depth,
                     uint32_t max_bytes)
        : name(pipe_name)
        , direction(dir)
        , depth(pipe_depth)
        , max_payload_bytes(max_bytes)
        , blocking_mode(true)
        , notify_callback(nullptr)
        , notify_user_data(nullptr)
    {
        std::memset(&stats, 0, sizeof(stats));
    }

    // Check if FIFO is empty
    bool is_empty() const {
        return fifo.empty();
    }

    // Check if FIFO is full
    bool is_full() const {
        return fifo.size() >= depth;
    }

    // Get current depth
    uint32_t get_depth() const {
        return static_cast<uint32_t>(fifo.size());
    }

    // Push element to FIFO
    scemi_status_t push(const uint8_t* data, size_t num_bytes) {
        std::unique_lock<std::mutex> lock(fifo_mutex);

        // Check if full
        if (is_full()) {
            stats.overflow_count++;
            return SCEMI_PIPE_FULL;
        }

        // Validate payload size
        if (num_bytes > max_payload_bytes) {
            return SCEMI_INVALID_PARAM;
        }

        // Create and push element
        fifo.emplace(data, num_bytes);

        // Update statistics
        stats.total_transactions++;
        stats.total_bytes += num_bytes;
        stats.current_depth = get_depth();
        if (stats.current_depth > stats.peak_depth) {
            stats.peak_depth = stats.current_depth;
        }

        // Notify waiting consumers
        cv_not_empty.notify_one();

        return SCEMI_OK;
    }

    // Push with blocking
    scemi_status_t push_blocking(const uint8_t* data, size_t num_bytes) {
        std::unique_lock<std::mutex> lock(fifo_mutex);

        // Wait until not full
        cv_not_full.wait(lock, [this] { return !is_full(); });

        // Validate payload size
        if (num_bytes > max_payload_bytes) {
            return SCEMI_INVALID_PARAM;
        }

        // Create and push element
        fifo.emplace(data, num_bytes);

        // Update statistics
        stats.total_transactions++;
        stats.total_bytes += num_bytes;
        stats.current_depth = get_depth();
        if (stats.current_depth > stats.peak_depth) {
            stats.peak_depth = stats.current_depth;
        }

        // Notify waiting consumers
        cv_not_empty.notify_one();

        return SCEMI_OK;
    }

    // Pop element from FIFO
    scemi_status_t pop(uint8_t* data, size_t max_bytes, size_t* num_bytes_out) {
        std::unique_lock<std::mutex> lock(fifo_mutex);

        // Check if empty
        if (is_empty()) {
            stats.underflow_count++;
            return SCEMI_PIPE_EMPTY;
        }

        // Get front element
        FifoElement& elem = fifo.front();

        // Check buffer size
        if (elem.size > max_bytes) {
            return SCEMI_INVALID_PARAM;
        }

        // Copy data
        std::memcpy(data, elem.data.data(), elem.size);
        *num_bytes_out = elem.size;

        // Remove element
        fifo.pop();

        // Update statistics
        stats.current_depth = get_depth();

        // Notify waiting producers
        cv_not_full.notify_one();

        return SCEMI_OK;
    }

    // Pop with blocking
    scemi_status_t pop_blocking(uint8_t* data, size_t max_bytes, size_t* num_bytes_out) {
        std::unique_lock<std::mutex> lock(fifo_mutex);

        // Wait until not empty
        cv_not_empty.wait(lock, [this] { return !is_empty(); });

        // Get front element
        FifoElement& elem = fifo.front();

        // Check buffer size
        if (elem.size > max_bytes) {
            return SCEMI_INVALID_PARAM;
        }

        // Copy data
        std::memcpy(data, elem.data.data(), elem.size);
        *num_bytes_out = elem.size;

        // Remove element
        fifo.pop();

        // Update statistics
        stats.current_depth = get_depth();

        // Notify waiting producers
        cv_not_full.notify_one();

        return SCEMI_OK;
    }

    // Flush FIFO (clear all elements)
    void flush() {
        std::unique_lock<std::mutex> lock(fifo_mutex);
        while (!fifo.empty()) {
            fifo.pop();
        }
        stats.current_depth = 0;
        cv_not_full.notify_all();
    }
};

// =============================================================================
// Global Pipe Registry
// =============================================================================
static std::map<scemi_pipe_handle_t, std::unique_ptr<ScemiPipeContext>> g_pipe_registry;
static std::mutex g_registry_mutex;
static scemi_pipe_handle_t g_next_handle = 1;

// =============================================================================
// Helper Functions
// =============================================================================

static ScemiPipeContext* get_pipe_context(scemi_pipe_handle_t handle) {
    std::lock_guard<std::mutex> lock(g_registry_mutex);
    auto it = g_pipe_registry.find(handle);
    if (it == g_pipe_registry.end()) {
        return nullptr;
    }
    return it->second.get();
}

// =============================================================================
// DPI Function Implementations
// =============================================================================

extern "C" {

/**
 * Convert status to string
 */
const char* scemi_status_to_string(scemi_status_t status) {
    switch (status) {
        case SCEMI_OK:               return "SCEMI_OK";
        case SCEMI_ERROR:            return "SCEMI_ERROR";
        case SCEMI_PIPE_FULL:        return "SCEMI_PIPE_FULL";
        case SCEMI_PIPE_EMPTY:       return "SCEMI_PIPE_EMPTY";
        case SCEMI_TIMEOUT:          return "SCEMI_TIMEOUT";
        case SCEMI_INVALID_PARAM:    return "SCEMI_INVALID_PARAM";
        case SCEMI_NOT_INITIALIZED:  return "SCEMI_NOT_INITIALIZED";
        default:                     return "UNKNOWN_STATUS";
    }
}

/**
 * Initialize a SCEMI pipe
 */
scemi_pipe_handle_t scemi_dpi_pipe_init(
    const char* name,
    int direction,
    int depth,
    int max_payload_bytes)
{
    if (!name || depth <= 0 || max_payload_bytes <= 0) {
        return SCEMI_INVALID_HANDLE;
    }

    std::lock_guard<std::mutex> lock(g_registry_mutex);

    // Create new pipe context
    scemi_pipe_handle_t handle = g_next_handle++;
    auto ctx = std::make_unique<ScemiPipeContext>(
        name,
        static_cast<scemi_pipe_direction_t>(direction),
        static_cast<uint32_t>(depth),
        static_cast<uint32_t>(max_payload_bytes)
    );

    g_pipe_registry[handle] = std::move(ctx);

    printf("[SCEMI] Initialized pipe '%s' (handle=%d, dir=%s, depth=%d, max_bytes=%d)\n",
           name, handle,
           direction == SCEMI_INPUT_PIPE ? "INPUT" : "OUTPUT",
           depth, max_payload_bytes);

    return handle;
}

/**
 * Close and cleanup a SCEMI pipe
 */
int scemi_dpi_pipe_close(scemi_pipe_handle_t handle) {
    std::lock_guard<std::mutex> lock(g_registry_mutex);

    auto it = g_pipe_registry.find(handle);
    if (it == g_pipe_registry.end()) {
        return SCEMI_INVALID_PARAM;
    }

    printf("[SCEMI] Closing pipe '%s' (handle=%d)\n",
           it->second->name.c_str(), handle);

    g_pipe_registry.erase(it);
    return SCEMI_OK;
}

/**
 * Reset a SCEMI pipe
 */
int scemi_dpi_pipe_reset(scemi_pipe_handle_t handle) {
    ScemiPipeContext* ctx = get_pipe_context(handle);
    if (!ctx) {
        return SCEMI_INVALID_PARAM;
    }

    ctx->flush();
    std::memset(&ctx->stats, 0, sizeof(ctx->stats));

    printf("[SCEMI] Reset pipe '%s' (handle=%d)\n", ctx->name.c_str(), handle);

    return SCEMI_OK;
}

// =============================================================================
// Input Pipe Functions (C/HVL -> HDL)
// =============================================================================

/**
 * Send data to input pipe (from C/HVL side)
 */
int scemi_dpi_input_pipe_send(
    scemi_pipe_handle_t handle,
    const unsigned char* data,
    int num_bytes)
{
    ScemiPipeContext* ctx = get_pipe_context(handle);
    if (!ctx) {
        return SCEMI_INVALID_PARAM;
    }

    if (ctx->direction != SCEMI_INPUT_PIPE) {
        return SCEMI_ERROR;
    }

    // Blocking send
    scemi_status_t status = ctx->push_blocking(data, num_bytes);

    if (status == SCEMI_OK) {
        printf("[SCEMI] Input pipe '%s' send: %d bytes (depth=%d/%d)\n",
               ctx->name.c_str(), num_bytes, ctx->get_depth(), ctx->depth);
    }

    return status;
}

/**
 * Try to send data to input pipe (non-blocking)
 */
int scemi_dpi_input_pipe_try_send(
    scemi_pipe_handle_t handle,
    const unsigned char* data,
    int num_bytes)
{
    ScemiPipeContext* ctx = get_pipe_context(handle);
    if (!ctx) {
        return SCEMI_INVALID_PARAM;
    }

    if (ctx->direction != SCEMI_INPUT_PIPE) {
        return SCEMI_ERROR;
    }

    // Non-blocking send
    scemi_status_t status = ctx->push(data, num_bytes);

    if (status == SCEMI_OK) {
        printf("[SCEMI] Input pipe '%s' try_send: %d bytes (depth=%d/%d)\n",
               ctx->name.c_str(), num_bytes, ctx->get_depth(), ctx->depth);
    }

    return status;
}

/**
 * Receive data from input pipe (from HDL side)
 */
int scemi_dpi_input_pipe_receive(
    scemi_pipe_handle_t handle,
    unsigned char* data,
    int max_bytes,
    int* num_bytes_received)
{
    ScemiPipeContext* ctx = get_pipe_context(handle);
    if (!ctx) {
        return SCEMI_INVALID_PARAM;
    }

    if (ctx->direction != SCEMI_INPUT_PIPE) {
        return SCEMI_ERROR;
    }

    // Blocking receive
    size_t received = 0;
    scemi_status_t status = ctx->pop_blocking(data, max_bytes, &received);
    *num_bytes_received = static_cast<int>(received);

    if (status == SCEMI_OK) {
        printf("[SCEMI] Input pipe '%s' receive: %d bytes (depth=%d/%d)\n",
               ctx->name.c_str(), *num_bytes_received, ctx->get_depth(), ctx->depth);
    }

    return status;
}

/**
 * Try to receive data from input pipe (non-blocking)
 */
int scemi_dpi_input_pipe_try_receive(
    scemi_pipe_handle_t handle,
    unsigned char* data,
    int max_bytes,
    int* num_bytes_received)
{
    ScemiPipeContext* ctx = get_pipe_context(handle);
    if (!ctx) {
        return SCEMI_INVALID_PARAM;
    }

    if (ctx->direction != SCEMI_INPUT_PIPE) {
        return SCEMI_ERROR;
    }

    // Non-blocking receive
    size_t received = 0;
    scemi_status_t status = ctx->pop(data, max_bytes, &received);
    *num_bytes_received = static_cast<int>(received);

    if (status == SCEMI_OK) {
        printf("[SCEMI] Input pipe '%s' try_receive: %d bytes (depth=%d/%d)\n",
               ctx->name.c_str(), *num_bytes_received, ctx->get_depth(), ctx->depth);
    }

    return status;
}

/**
 * Check if input pipe can send
 */
int scemi_dpi_input_pipe_can_send(scemi_pipe_handle_t handle) {
    ScemiPipeContext* ctx = get_pipe_context(handle);
    if (!ctx) {
        return 0;
    }
    return !ctx->is_full() ? 1 : 0;
}

/**
 * Check if input pipe can receive
 */
int scemi_dpi_input_pipe_can_receive(scemi_pipe_handle_t handle) {
    ScemiPipeContext* ctx = get_pipe_context(handle);
    if (!ctx) {
        return 0;
    }
    return !ctx->is_empty() ? 1 : 0;
}

// =============================================================================
// Output Pipe Functions (HDL -> C/HVL)
// =============================================================================

/**
 * Send data to output pipe (from HDL side)
 */
int scemi_dpi_output_pipe_send(
    scemi_pipe_handle_t handle,
    const unsigned char* data,
    int num_bytes)
{
    ScemiPipeContext* ctx = get_pipe_context(handle);
    if (!ctx) {
        return SCEMI_INVALID_PARAM;
    }

    if (ctx->direction != SCEMI_OUTPUT_PIPE) {
        return SCEMI_ERROR;
    }

    // Blocking send
    scemi_status_t status = ctx->push_blocking(data, num_bytes);

    if (status == SCEMI_OK) {
        printf("[SCEMI] Output pipe '%s' send: %d bytes (depth=%d/%d)\n",
               ctx->name.c_str(), num_bytes, ctx->get_depth(), ctx->depth);
    }

    return status;
}

/**
 * Try to send data to output pipe (non-blocking)
 */
int scemi_dpi_output_pipe_try_send(
    scemi_pipe_handle_t handle,
    const unsigned char* data,
    int num_bytes)
{
    ScemiPipeContext* ctx = get_pipe_context(handle);
    if (!ctx) {
        return SCEMI_INVALID_PARAM;
    }

    if (ctx->direction != SCEMI_OUTPUT_PIPE) {
        return SCEMI_ERROR;
    }

    // Non-blocking send
    scemi_status_t status = ctx->push(data, num_bytes);

    if (status == SCEMI_OK) {
        printf("[SCEMI] Output pipe '%s' try_send: %d bytes (depth=%d/%d)\n",
               ctx->name.c_str(), num_bytes, ctx->get_depth(), ctx->depth);
    }

    return status;
}

/**
 * Receive data from output pipe (from C/HVL side)
 */
int scemi_dpi_output_pipe_receive(
    scemi_pipe_handle_t handle,
    unsigned char* data,
    int max_bytes,
    int* num_bytes_received)
{
    ScemiPipeContext* ctx = get_pipe_context(handle);
    if (!ctx) {
        return SCEMI_INVALID_PARAM;
    }

    if (ctx->direction != SCEMI_OUTPUT_PIPE) {
        return SCEMI_ERROR;
    }

    // Blocking receive
    size_t received = 0;
    scemi_status_t status = ctx->pop_blocking(data, max_bytes, &received);
    *num_bytes_received = static_cast<int>(received);

    if (status == SCEMI_OK) {
        printf("[SCEMI] Output pipe '%s' receive: %d bytes (depth=%d/%d)\n",
               ctx->name.c_str(), *num_bytes_received, ctx->get_depth(), ctx->depth);
    }

    return status;
}

/**
 * Try to receive data from output pipe (non-blocking)
 */
int scemi_dpi_output_pipe_try_receive(
    scemi_pipe_handle_t handle,
    unsigned char* data,
    int max_bytes,
    int* num_bytes_received)
{
    ScemiPipeContext* ctx = get_pipe_context(handle);
    if (!ctx) {
        return SCEMI_INVALID_PARAM;
    }

    if (ctx->direction != SCEMI_OUTPUT_PIPE) {
        return SCEMI_ERROR;
    }

    // Non-blocking receive
    size_t received = 0;
    scemi_status_t status = ctx->pop(data, max_bytes, &received);
    *num_bytes_received = static_cast<int>(received);

    if (status == SCEMI_OK) {
        printf("[SCEMI] Output pipe '%s' try_receive: %d bytes (depth=%d/%d)\n",
               ctx->name.c_str(), *num_bytes_received, ctx->get_depth(), ctx->depth);
    }

    return status;
}

/**
 * Check if output pipe can send
 */
int scemi_dpi_output_pipe_can_send(scemi_pipe_handle_t handle) {
    ScemiPipeContext* ctx = get_pipe_context(handle);
    if (!ctx) {
        return 0;
    }
    return !ctx->is_full() ? 1 : 0;
}

/**
 * Check if output pipe can receive
 */
int scemi_dpi_output_pipe_can_receive(scemi_pipe_handle_t handle) {
    ScemiPipeContext* ctx = get_pipe_context(handle);
    if (!ctx) {
        return 0;
    }
    return !ctx->is_empty() ? 1 : 0;
}

// =============================================================================
// Notification Functions
// =============================================================================

int scemi_dpi_pipe_set_notify_callback(
    scemi_pipe_handle_t handle,
    scemi_notify_callback_t callback,
    void* user_data)
{
    ScemiPipeContext* ctx = get_pipe_context(handle);
    if (!ctx) {
        return SCEMI_INVALID_PARAM;
    }

    ctx->notify_callback = callback;
    ctx->notify_user_data = user_data;

    return SCEMI_OK;
}

int scemi_dpi_notify_hdl(scemi_pipe_handle_t handle) {
    // This would trigger HDL-side events
    // Implementation depends on simulator's event mechanism
    return SCEMI_OK;
}

int scemi_dpi_notify_c(scemi_pipe_handle_t handle) {
    ScemiPipeContext* ctx = get_pipe_context(handle);
    if (!ctx) {
        return SCEMI_INVALID_PARAM;
    }

    if (ctx->notify_callback) {
        ctx->notify_callback(handle, ctx->notify_user_data);
    }

    return SCEMI_OK;
}

// =============================================================================
// Flush Functions
// =============================================================================

int scemi_dpi_pipe_flush(scemi_pipe_handle_t handle) {
    ScemiPipeContext* ctx = get_pipe_context(handle);
    if (!ctx) {
        return SCEMI_INVALID_PARAM;
    }

    ctx->flush();

    printf("[SCEMI] Flushed pipe '%s' (handle=%d)\n", ctx->name.c_str(), handle);

    return SCEMI_OK;
}

int scemi_dpi_pipe_try_flush(scemi_pipe_handle_t handle) {
    ScemiPipeContext* ctx = get_pipe_context(handle);
    if (!ctx) {
        return SCEMI_INVALID_PARAM;
    }

    if (!ctx->is_empty()) {
        return SCEMI_PIPE_FULL;
    }

    return SCEMI_OK;
}

// =============================================================================
// Query Functions
// =============================================================================

int scemi_dpi_pipe_get_attr(
    scemi_pipe_handle_t handle,
    scemi_pipe_attr_t* attr)
{
    ScemiPipeContext* ctx = get_pipe_context(handle);
    if (!ctx || !attr) {
        return SCEMI_INVALID_PARAM;
    }

    std::strncpy(attr->name, ctx->name.c_str(), SCEMI_MAX_PIPE_NAME_LEN - 1);
    attr->name[SCEMI_MAX_PIPE_NAME_LEN - 1] = '\0';
    attr->direction = ctx->direction;
    attr->depth = ctx->depth;
    attr->max_payload_bytes = ctx->max_payload_bytes;
    attr->blocking_mode = ctx->blocking_mode;

    return SCEMI_OK;
}

int scemi_dpi_pipe_get_stats(
    scemi_pipe_handle_t handle,
    scemi_pipe_stats_t* stats)
{
    ScemiPipeContext* ctx = get_pipe_context(handle);
    if (!ctx || !stats) {
        return SCEMI_INVALID_PARAM;
    }

    std::memcpy(stats, &ctx->stats, sizeof(scemi_pipe_stats_t));

    return SCEMI_OK;
}

int scemi_dpi_pipe_get_depth(scemi_pipe_handle_t handle) {
    ScemiPipeContext* ctx = get_pipe_context(handle);
    if (!ctx) {
        return -1;
    }
    return static_cast<int>(ctx->get_depth());
}

int scemi_dpi_pipe_is_empty(scemi_pipe_handle_t handle) {
    ScemiPipeContext* ctx = get_pipe_context(handle);
    if (!ctx) {
        return -1;
    }
    return ctx->is_empty() ? 1 : 0;
}

int scemi_dpi_pipe_is_full(scemi_pipe_handle_t handle) {
    ScemiPipeContext* ctx = get_pipe_context(handle);
    if (!ctx) {
        return -1;
    }
    return ctx->is_full() ? 1 : 0;
}

} // extern "C"
