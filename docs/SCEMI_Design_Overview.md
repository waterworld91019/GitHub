# SCEMI Dynamic Pipes - Design Overview

## Executive Summary

This document describes the design and implementation of SCEMI 2.4 Dynamic Pipes using SystemVerilog DPI. The implementation provides a bidirectional communication mechanism between Hardware Verification Language (HVL/C) and Hardware Description Language (HDL) environments.

## Table of Contents

1. [Introduction](#introduction)
2. [Architecture](#architecture)
3. [Design Principles](#design-principles)
4. [Component Details](#component-details)
5. [Data Flow](#data-flow)
6. [Synchronization and Blocking](#synchronization-and-blocking)
7. [Memory Management](#memory-management)
8. [Performance Considerations](#performance-considerations)

## Introduction

### What is SCEMI?

SCEMI (Standard Co-Emulation Modeling Interface) is an Accellera standard that defines APIs for communication between hardware emulators, simulators, and software testbenches. It provides standardized transaction-level interfaces for verification environments.

### Dynamic Pipes

Dynamic Pipes in SCEMI support variable-length payloads (byte arrays), making them suitable for:
- Network packet processing
- Memory transactions
- Protocol messages with variable lengths
- Image/video data streams

### DPI as the Bridge

SystemVerilog DPI (Direct Programming Interface) provides the mechanism to call C/C++ functions from SystemVerilog and vice versa, enabling seamless integration between HDL and software environments.

## Architecture

### High-Level Architecture

```
┌─────────────────────────────────────────────────────────────┐
│                    C/HVL Environment                        │
│                                                              │
│  ┌────────────────────────────────────────────────────┐    │
│  │         Application / Testbench                    │    │
│  │  - Test scenarios                                  │    │
│  │  - Data generation                                 │    │
│  │  - Result checking                                 │    │
│  └──────────────────┬─────────────────────────────────┘    │
│                     │ SCEMI API Calls                       │
│  ┌──────────────────▼─────────────────────────────────┐    │
│  │      SCEMI Pipe Manager (scemi_pipe_manager.cpp)  │    │
│  │                                                     │    │
│  │  ┌──────────────────────────────────────────────┐ │    │
│  │  │  Pipe Registry (std::map)                   │ │    │
│  │  │  - Handle → Pipe Context mapping            │ │    │
│  │  └──────────────────────────────────────────────┘ │    │
│  │                                                     │    │
│  │  ┌──────────────────────────────────────────────┐ │    │
│  │  │  Dynamic FIFO (std::queue)                  │ │    │
│  │  │  - Thread-safe operations                   │ │    │
│  │  │  - Mutex protection                         │ │    │
│  │  │  - Condition variables for blocking         │ │    │
│  │  └──────────────────────────────────────────────┘ │    │
│  │                                                     │    │
│  │  ┌──────────────────────────────────────────────┐ │    │
│  │  │  Statistics & Monitoring                     │ │    │
│  │  │  - Transaction counts                        │ │    │
│  │  │  - Throughput metrics                        │ │    │
│  │  └──────────────────────────────────────────────┘ │    │
│  └──────────────────┬─────────────────────────────────┘    │
└─────────────────────┼──────────────────────────────────────┘
                      │ DPI Function Calls
           ┌──────────▼──────────┐
           │   DPI Boundary      │
           │   (svdpi.h)         │
           └──────────┬──────────┘
                      │ import/export
┌─────────────────────▼──────────────────────────────────────┐
│                  HDL Environment                            │
│                                                              │
│  ┌──────────────────────────────────────────────────────┐  │
│  │  scemi_input_pipe.sv  │  scemi_output_pipe.sv       │  │
│  │                       │                              │  │
│  │  ┌─────────────────┐  │  ┌─────────────────┐       │  │
│  │  │ Initialization  │  │  │ Initialization  │       │  │
│  │  │ - DPI init call │  │  │ - DPI init call │       │  │
│  │  └─────────────────┘  │  └─────────────────┘       │  │
│  │                       │                              │  │
│  │  ┌─────────────────┐  │  ┌─────────────────┐       │  │
│  │  │ receive()       │  │  │ send()          │       │  │
│  │  │ - Blocking      │  │  │ - Blocking      │       │  │
│  │  │ - Polling       │  │  │ - Polling       │       │  │
│  │  └─────────────────┘  │  └─────────────────┘       │  │
│  │                       │                              │  │
│  │  ┌─────────────────┐  │  ┌─────────────────┐       │  │
│  │  │ try_receive()   │  │  │ try_send()      │       │  │
│  │  │ - Non-blocking  │  │  │ - Non-blocking  │       │  │
│  │  └─────────────────┘  │  └─────────────────┘       │  │
│  │                       │                              │  │
│  │  ┌─────────────────┐  │  ┌─────────────────┐       │  │
│  │  │ Query functions │  │  │ Flush operations│       │  │
│  │  └─────────────────┘  │  └─────────────────┘       │  │
│  └──────────────────────────────────────────────────────┘  │
│                                                              │
│  ┌──────────────────────────────────────────────────────┐  │
│  │         Design Under Test (DUT)                      │  │
│  │  - RTL modules                                        │  │
│  │  - Interfaces to pipes                                │  │
│  └──────────────────────────────────────────────────────┘  │
└─────────────────────────────────────────────────────────────┘
```

## Design Principles

### 1. Separation of Concerns

- **C++ Layer**: Manages FIFO storage, thread safety, and pipe state
- **DPI Layer**: Provides thin wrapper functions for cross-language calls
- **SystemVerilog Layer**: Implements SCEMI-compliant task/function interfaces

### 2. Thread Safety

All C++ FIFO operations are protected by mutexes, ensuring:
- Safe concurrent access from multiple threads
- Proper synchronization for blocking operations
- No race conditions in pipe state updates

### 3. Dynamic Memory Management

- Payloads use dynamic allocation (C++ `std::vector`, SV dynamic arrays)
- Efficient memory usage - only allocate what's needed
- Automatic cleanup when elements are consumed

### 4. Polling-Based Blocking

Rather than true blocking (which is complex across DPI boundary):
- Blocking operations poll pipe state in a loop
- Configurable polling interval balances latency vs. overhead
- Works consistently across different simulators

### 5. Zero-Copy Where Possible

- Data passed through DPI boundary with minimal copying
- SystemVerilog dynamic arrays map efficiently to C arrays
- Direct memory access in DPI functions

## Component Details

### C++ Components

#### ScemiPipeContext Class

The core data structure representing a pipe:

```cpp
class ScemiPipeContext {
    // Identity
    std::string name;
    scemi_pipe_direction_t direction;

    // Configuration
    uint32_t depth;                    // Max FIFO depth
    uint32_t max_payload_bytes;        // Max payload size

    // Storage
    std::queue<FifoElement> fifo;      // Dynamic FIFO

    // Synchronization
    std::mutex fifo_mutex;
    std::condition_variable cv_not_empty;
    std::condition_variable cv_not_full;

    // Statistics
    scemi_pipe_stats_t stats;

    // Callbacks
    scemi_notify_callback_t notify_callback;
    void* notify_user_data;
};
```

#### FifoElement Structure

Represents a single transaction in the FIFO:

```cpp
struct FifoElement {
    std::vector<uint8_t> data;  // Variable-length payload
    size_t size;                 // Actual size in bytes
};
```

#### Global Pipe Registry

Maps pipe handles to pipe contexts:

```cpp
std::map<scemi_pipe_handle_t, std::unique_ptr<ScemiPipeContext>> g_pipe_registry;
std::mutex g_registry_mutex;
```

### SystemVerilog Components

#### scemi_input_pipe Module

Parameters:
- `PIPE_NAME`: Unique identifier
- `PIPE_DEPTH`: Buffer capacity
- `MAX_PAYLOAD_BYTES`: Maximum transaction size
- `POLL_INTERVAL_NS`: Blocking operation polling period

Key Methods:
- `receive()`: Blocking receive task
- `try_receive()`: Non-blocking receive function
- `can_receive()`: Check if data available
- `is_empty()`: Query empty state

#### scemi_output_pipe Module

Parameters: Same as input pipe

Key Methods:
- `send()`: Blocking send task
- `try_send()`: Non-blocking send function
- `flush()`: Blocking flush task
- `try_flush()`: Non-blocking flush function
- `can_send()`: Check if space available
- `is_full()`: Query full state

## Data Flow

### Input Pipe Flow (C/HVL → HDL)

```
┌─────────────┐
│ C/HVL Code  │
│  send()     │
└──────┬──────┘
       │ 1. User calls scemi_dpi_input_pipe_send()
       ▼
┌─────────────────────────────────┐
│ C++ Pipe Manager                │
│  - Lock mutex                   │
│  - Check if FIFO full           │
│  - If full: wait on cv_not_full │
│  - Create FifoElement           │
│  - Push to queue                │
│  - Signal cv_not_empty          │
│  - Unlock mutex                 │
└──────┬──────────────────────────┘
       │ 2. Data stored in FIFO
       ▼
┌─────────────────────────────────┐
│ HDL Code                        │
│  receive()                      │
│  - Poll can_receive()           │
│  - Call DPI try_receive()       │◄─┐
│  - If empty: wait & retry       │──┘ 3. Polling loop
│  - If success: return data      │
└─────────────────────────────────┘
```

### Output Pipe Flow (HDL → C/HVL)

```
┌─────────────────────────────────┐
│ HDL Code                        │
│  send()                         │
│  - Poll can_send()              │◄─┐
│  - Call DPI try_send()          │──┘ 1. Polling loop
│  - If full: wait & retry        │
│  - If success: return           │
└──────┬──────────────────────────┘
       │ 2. Call DPI function
       ▼
┌─────────────────────────────────┐
│ C++ Pipe Manager                │
│  - Lock mutex                   │
│  - Check if FIFO full           │
│  - Create FifoElement           │
│  - Push to queue                │
│  - Signal cv_not_empty          │
│  - Unlock mutex                 │
└──────┬──────────────────────────┘
       │ 3. Data stored in FIFO
       ▼
┌─────────────┐
│ C/HVL Code  │
│  receive()  │
│  - Lock     │
│  - Wait if  │
│    empty    │
│  - Pop data │
│  - Signal   │
└─────────────┘
```

## Synchronization and Blocking

### Blocking Semantics

#### C++ Side (Using Condition Variables)

```cpp
// Blocking push
void push_blocking(data, size) {
    unique_lock lock(mutex);
    cv_not_full.wait(lock, [this] { return !is_full(); });
    // ... push data ...
    cv_not_empty.notify_one();
}

// Blocking pop
void pop_blocking(data, size) {
    unique_lock lock(mutex);
    cv_not_empty.wait(lock, [this] { return !is_empty(); });
    // ... pop data ...
    cv_not_full.notify_one();
}
```

#### SystemVerilog Side (Using Polling)

```systemverilog
// Blocking receive
task receive();
    while (1) begin
        if (can_receive()) begin
            status = try_receive(data, size);
            if (status == SCEMI_OK) return;
        end
        #(POLL_INTERVAL_NS * 1ns);  // Wait before retry
    end
endtask
```

### Why Polling in SystemVerilog?

1. **DPI Limitations**: Cannot directly wait on C++ condition variables from SV
2. **Simulator Independence**: Polling works consistently across all simulators
3. **Predictable Timing**: Configurable intervals allow latency/overhead tuning
4. **Simplicity**: Easier to debug and understand than event-based mechanisms

## Memory Management

### Dynamic Allocation Strategy

```cpp
// In C++: std::vector handles allocation
std::vector<uint8_t> data;
data.resize(num_bytes);  // Allocate exactly what's needed

// In SystemVerilog: dynamic array
byte unsigned data[];
data = new[num_bytes];   // Allocate exactly what's needed
```

### Lifetime Management

1. **Creation**: When `push()` is called, data is copied into new `FifoElement`
2. **Storage**: Element remains in `std::queue` until consumed
3. **Transfer**: Data is copied from FIFO to output buffer during `pop()`
4. **Destruction**: `std::vector` automatically frees memory when element is popped

### Memory Efficiency

- No pre-allocated large buffers
- Grows/shrinks with actual usage
- Maximum memory = `depth × average_payload_size`

## Performance Considerations

### Polling Interval Trade-offs

| Interval | Latency | CPU Usage | Use Case |
|----------|---------|-----------|----------|
| 10ns     | Very Low | High     | Real-time critical |
| 100ns    | Low      | Medium   | **Recommended default** |
| 1us      | Medium   | Low      | Background processing |
| 10us     | High     | Very Low | Low-priority pipes |

### FIFO Depth Sizing

Guidelines for choosing pipe depth:

```
depth = max_burst_size × (1 + rate_mismatch_ratio) × safety_factor

Where:
- max_burst_size: Largest expected burst of transactions
- rate_mismatch_ratio: Producer rate / Consumer rate - 1
- safety_factor: Typically 1.2 - 2.0 for margin
```

Examples:
- Matched rates, small bursts: depth = 4-8
- 2:1 rate mismatch, large bursts: depth = 64-128
- Highly variable rates: depth = 256-1024

### Optimization Tips

1. **Batch Operations**: Send/receive multiple transactions before checking
2. **Adjust Polling**: Tune `POLL_INTERVAL_NS` based on profiling
3. **Size Pipes Appropriately**: Avoid both too small (stalls) and too large (memory waste)
4. **Use Non-Blocking When Possible**: Lower overhead than blocking operations
5. **Monitor Statistics**: Use `get_stats()` to identify bottlenecks

## Error Handling

### Error Codes

All operations return status codes:
- `SCEMI_OK`: Success
- `SCEMI_PIPE_FULL`: Cannot send (full)
- `SCEMI_PIPE_EMPTY`: Cannot receive (empty)
- `SCEMI_INVALID_PARAM`: Invalid argument
- `SCEMI_NOT_INITIALIZED`: Pipe not initialized
- `SCEMI_ERROR`: General error

### Error Recovery

```cpp
// C++ side
int status = scemi_dpi_input_pipe_try_send(handle, data, size);
if (status != SCEMI_OK) {
    if (status == SCEMI_PIPE_FULL) {
        // Wait and retry, or drop packet
    } else {
        // Log error and abort
    }
}
```

```systemverilog
// SystemVerilog side
status = output_pipe.try_send(data, size);
if (status != SCEMI_OK) begin
    $error("Send failed: %s", scemi_status_to_string(status));
end
```

## Future Enhancements

Potential improvements for future versions:

1. **Event-Based Waking**: Use DPI callbacks to wake HDL tasks instead of polling
2. **Scatter-Gather**: Support for discontiguous payload buffers
3. **Zero-Copy DMA**: For very large payloads
4. **Compression**: Optional payload compression for bandwidth reduction
5. **Encryption**: Optional payload encryption for security
6. **Remote Pipes**: Support for network-based pipes (TCP/IP)

## Conclusion

This SCEMI Dynamic Pipes implementation provides a robust, efficient, and standards-compliant solution for HDL-HVL communication. The use of DPI ensures simulator portability while C++ provides powerful memory management and threading capabilities.

The design prioritizes:
- **Correctness**: Thread-safe, well-defined semantics
- **Performance**: Minimal overhead, configurable trade-offs
- **Usability**: Clean APIs, comprehensive error handling
- **Maintainability**: Clear architecture, well-documented code
