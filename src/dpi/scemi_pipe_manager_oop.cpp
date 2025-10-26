/**
 * @file scemi_pipe_manager_oop.cpp
 * @brief SCEMI Pipe Manager - Object-Oriented Implementation with chandle
 *
 * This implementation uses chandle (void* pointers) directly to pass
 * pipe context between SystemVerilog and C. Benefits:
 * - No global lookup table needed for most operations
 * - Faster access (direct pointer dereference)
 * - Dynamic creation/destruction tied to SV object lifetime
 * - Better encapsulation
 *
 * The chandle is simply a pointer to ScemiPipeContext. SystemVerilog
 * stores this opaque pointer and passes it to all DPI functions.
 */

#include "scemi_dpi_oop.h"
#include "scemi_types.h"
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <queue>
#include <vector>
#include <mutex>
#include <condition_variable>
#include <string>

// =============================================================================
// Forward Declarations
// =============================================================================

struct FifoElement {
    std::vector<uint8_t> data;
    size_t size;

    FifoElement() : size(0) {}

    FifoElement(const uint8_t* bytes, size_t len) : size(len) {
        data.resize(len);
        std::memcpy(data.data(), bytes, len);
    }
};

// =============================================================================
// SCEMI Pipe Context (Directly used as chandle)
// =============================================================================

class ScemiPipeContext {
public:
    // Attributes
    std::string name;
    scemi_pipe_direction_t direction;
    uint32_t depth;
    uint32_t max_payload_bytes;

    // FIFO storage
    std::queue<FifoElement> fifo;
    std::mutex fifo_mutex;
    std::condition_variable cv_not_empty;
    std::condition_variable cv_not_full;

    // Statistics
    scemi_pipe_stats_t stats;

    // Callback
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
        , notify_callback(nullptr)
        , notify_user_data(nullptr)
    {
        std::memset(&stats, 0, sizeof(stats));
    }

    // Destructor
    ~ScemiPipeContext() {
        // Cleanup handled automatically by C++ destructors
    }

    // Helper methods
    bool is_empty() const { return fifo.empty(); }
    bool is_full() const { return fifo.size() >= depth; }
    uint32_t get_depth() const { return static_cast<uint32_t>(fifo.size()); }

    // Non-blocking push
    scemi_status_t push(const uint8_t* data, size_t num_bytes) {
        std::unique_lock<std::mutex> lock(fifo_mutex);

        if (is_full()) {
            stats.overflow_count++;
            return SCEMI_PIPE_FULL;
        }

        if (num_bytes > max_payload_bytes) {
            return SCEMI_INVALID_PARAM;
        }

        fifo.emplace(data, num_bytes);

        stats.total_transactions++;
        stats.total_bytes += num_bytes;
        stats.current_depth = get_depth();
        if (stats.current_depth > stats.peak_depth) {
            stats.peak_depth = stats.current_depth;
        }

        cv_not_empty.notify_one();
        return SCEMI_OK;
    }

    // Blocking push
    scemi_status_t push_blocking(const uint8_t* data, size_t num_bytes) {
        std::unique_lock<std::mutex> lock(fifo_mutex);

        cv_not_full.wait(lock, [this] { return !is_full(); });

        if (num_bytes > max_payload_bytes) {
            return SCEMI_INVALID_PARAM;
        }

        fifo.emplace(data, num_bytes);

        stats.total_transactions++;
        stats.total_bytes += num_bytes;
        stats.current_depth = get_depth();
        if (stats.current_depth > stats.peak_depth) {
            stats.peak_depth = stats.current_depth;
        }

        cv_not_empty.notify_one();
        return SCEMI_OK;
    }

    // Non-blocking pop
    scemi_status_t pop(uint8_t* data, size_t max_bytes, size_t* num_bytes_out) {
        std::unique_lock<std::mutex> lock(fifo_mutex);

        if (is_empty()) {
            stats.underflow_count++;
            return SCEMI_PIPE_EMPTY;
        }

        FifoElement& elem = fifo.front();

        if (elem.size > max_bytes) {
            return SCEMI_INVALID_PARAM;
        }

        std::memcpy(data, elem.data.data(), elem.size);
        *num_bytes_out = elem.size;

        fifo.pop();
        stats.current_depth = get_depth();

        cv_not_full.notify_one();
        return SCEMI_OK;
    }

    // Blocking pop
    scemi_status_t pop_blocking(uint8_t* data, size_t max_bytes, size_t* num_bytes_out) {
        std::unique_lock<std::mutex> lock(fifo_mutex);

        cv_not_empty.wait(lock, [this] { return !is_empty(); });

        FifoElement& elem = fifo.front();

        if (elem.size > max_bytes) {
            return SCEMI_INVALID_PARAM;
        }

        std::memcpy(data, elem.data.data(), elem.size);
        *num_bytes_out = elem.size;

        fifo.pop();
        stats.current_depth = get_depth();

        cv_not_full.notify_one();
        return SCEMI_OK;
    }
};

// =============================================================================
// Helper: Convert chandle to context pointer
// =============================================================================

static inline ScemiPipeContext* get_context(void* handle) {
    return static_cast<ScemiPipeContext*>(handle);
}

// =============================================================================
// DPI Function Implementations
// =============================================================================

extern "C" {

/**
 * Create input pipe - returns chandle (ScemiPipeContext*)
 */
void* scemi_dpi_create_input_pipe(
    const char* name,
    int depth,
    int max_payload_bytes)
{
    if (!name || depth <= 0 || max_payload_bytes <= 0) {
        return nullptr;
    }

    try {
        // Allocate new context on heap
        ScemiPipeContext* ctx = new ScemiPipeContext(
            name,
            SCEMI_INPUT_PIPE,
            static_cast<uint32_t>(depth),
            static_cast<uint32_t>(max_payload_bytes)
        );

        printf("[SCEMI OOP] Created input pipe '%s' (chandle=%p, depth=%d, max_bytes=%d)\n",
               name, (void*)ctx, depth, max_payload_bytes);

        // Return as opaque pointer (chandle)
        return static_cast<void*>(ctx);
    } catch (const std::exception& e) {
        fprintf(stderr, "[SCEMI OOP] Error creating input pipe: %s\n", e.what());
        return nullptr;
    }
}

/**
 * Create output pipe - returns chandle (ScemiPipeContext*)
 */
void* scemi_dpi_create_output_pipe(
    const char* name,
    int depth,
    int max_payload_bytes)
{
    if (!name || depth <= 0 || max_payload_bytes <= 0) {
        return nullptr;
    }

    try {
        ScemiPipeContext* ctx = new ScemiPipeContext(
            name,
            SCEMI_OUTPUT_PIPE,
            static_cast<uint32_t>(depth),
            static_cast<uint32_t>(max_payload_bytes)
        );

        printf("[SCEMI OOP] Created output pipe '%s' (chandle=%p, depth=%d, max_bytes=%d)\n",
               name, (void*)ctx, depth, max_payload_bytes);

        return static_cast<void*>(ctx);
    } catch (const std::exception& e) {
        fprintf(stderr, "[SCEMI OOP] Error creating output pipe: %s\n", e.what());
        return nullptr;
    }
}

/**
 * Destroy pipe - free heap memory
 */
void scemi_dpi_destroy_pipe(void* handle) {
    if (!handle) return;

    ScemiPipeContext* ctx = get_context(handle);
    printf("[SCEMI OOP] Destroying pipe '%s' (chandle=%p)\n",
           ctx->name.c_str(), handle);

    delete ctx;
}

// =============================================================================
// Input Pipe Operations
// =============================================================================

/**
 * Blocking receive (for C/HVL side)
 */
int scemi_dpi_input_receive(
    void* handle,
    unsigned char* data,
    int max_bytes,
    int* num_bytes_received)
{
    ScemiPipeContext* ctx = get_context(handle);
    if (!ctx || !data || !num_bytes_received) {
        return SCEMI_INVALID_PARAM;
    }

    if (ctx->direction != SCEMI_INPUT_PIPE) {
        return SCEMI_ERROR;
    }

    size_t received = 0;
    scemi_status_t status = ctx->pop_blocking(data, max_bytes, &received);
    *num_bytes_received = static_cast<int>(received);

    if (status == SCEMI_OK) {
        printf("[SCEMI OOP] Input '%s' received %d bytes (depth=%d/%d)\n",
               ctx->name.c_str(), *num_bytes_received,
               ctx->get_depth(), ctx->depth);
    }

    return status;
}

/**
 * Non-blocking try receive (for HDL side via DPI)
 */
int scemi_dpi_input_try_receive(
    void* handle,
    unsigned char* data,
    int max_bytes,
    int* num_bytes_received)
{
    ScemiPipeContext* ctx = get_context(handle);
    if (!ctx || !data || !num_bytes_received) {
        return SCEMI_INVALID_PARAM;
    }

    if (ctx->direction != SCEMI_INPUT_PIPE) {
        return SCEMI_ERROR;
    }

    size_t received = 0;
    scemi_status_t status = ctx->pop(data, max_bytes, &received);
    *num_bytes_received = static_cast<int>(received);

    return status;
}

/**
 * Check if can receive
 */
int scemi_dpi_input_can_receive(void* handle) {
    ScemiPipeContext* ctx = get_context(handle);
    if (!ctx) return 0;
    return !ctx->is_empty() ? 1 : 0;
}

// =============================================================================
// Output Pipe Operations
// =============================================================================

/**
 * Blocking send (for HDL side, but uses non-blocking internally)
 */
int scemi_dpi_output_send(
    void* handle,
    const unsigned char* data,
    int num_bytes)
{
    ScemiPipeContext* ctx = get_context(handle);
    if (!ctx || !data) {
        return SCEMI_INVALID_PARAM;
    }

    if (ctx->direction != SCEMI_OUTPUT_PIPE) {
        return SCEMI_ERROR;
    }

    // Note: Blocking is handled by polling on SV side
    scemi_status_t status = ctx->push(data, num_bytes);

    if (status == SCEMI_OK) {
        printf("[SCEMI OOP] Output '%s' sent %d bytes (depth=%d/%d)\n",
               ctx->name.c_str(), num_bytes, ctx->get_depth(), ctx->depth);
    }

    return status;
}

/**
 * Non-blocking try send
 */
int scemi_dpi_output_try_send(
    void* handle,
    const unsigned char* data,
    int num_bytes)
{
    ScemiPipeContext* ctx = get_context(handle);
    if (!ctx || !data) {
        return SCEMI_INVALID_PARAM;
    }

    if (ctx->direction != SCEMI_OUTPUT_PIPE) {
        return SCEMI_ERROR;
    }

    return ctx->push(data, num_bytes);
}

/**
 * Check if can send
 */
int scemi_dpi_output_can_send(void* handle) {
    ScemiPipeContext* ctx = get_context(handle);
    if (!ctx) return 0;
    return !ctx->is_full() ? 1 : 0;
}

/**
 * Flush (check if empty)
 */
int scemi_dpi_output_flush(void* handle) {
    ScemiPipeContext* ctx = get_context(handle);
    if (!ctx) return SCEMI_INVALID_PARAM;
    return ctx->is_empty() ? SCEMI_OK : SCEMI_PIPE_FULL;
}

// =============================================================================
// Query Functions
// =============================================================================

int scemi_dpi_get_depth(void* handle) {
    ScemiPipeContext* ctx = get_context(handle);
    if (!ctx) return -1;
    return static_cast<int>(ctx->get_depth());
}

int scemi_dpi_is_empty(void* handle) {
    ScemiPipeContext* ctx = get_context(handle);
    if (!ctx) return -1;
    return ctx->is_empty() ? 1 : 0;
}

int scemi_dpi_is_full(void* handle) {
    ScemiPipeContext* ctx = get_context(handle);
    if (!ctx) return -1;
    return ctx->is_full() ? 1 : 0;
}

int scemi_dpi_get_pipe_attr(void* handle, scemi_pipe_attr_t* attr) {
    ScemiPipeContext* ctx = get_context(handle);
    if (!ctx || !attr) return SCEMI_INVALID_PARAM;

    std::strncpy(attr->name, ctx->name.c_str(), SCEMI_MAX_PIPE_NAME_LEN - 1);
    attr->name[SCEMI_MAX_PIPE_NAME_LEN - 1] = '\0';
    attr->direction = ctx->direction;
    attr->depth = ctx->depth;
    attr->max_payload_bytes = ctx->max_payload_bytes;
    attr->blocking_mode = true;

    return SCEMI_OK;
}

int scemi_dpi_get_pipe_stats(void* handle, scemi_pipe_stats_t* stats) {
    ScemiPipeContext* ctx = get_context(handle);
    if (!ctx || !stats) return SCEMI_INVALID_PARAM;

    std::memcpy(stats, &ctx->stats, sizeof(scemi_pipe_stats_t));
    return SCEMI_OK;
}

int scemi_dpi_set_notify_callback(
    void* handle,
    scemi_notify_callback_t callback,
    void* user_data)
{
    ScemiPipeContext* ctx = get_context(handle);
    if (!ctx) return SCEMI_INVALID_PARAM;

    ctx->notify_callback = callback;
    ctx->notify_user_data = user_data;

    return SCEMI_OK;
}

} // extern "C"
