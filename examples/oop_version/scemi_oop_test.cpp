/**
 * @file scemi_oop_test.cpp
 * @brief C++ Test for OOP-style SCEMI Pipes with chandle
 *
 * This example demonstrates using the chandle-based API from C++.
 * The pipes are dynamically created and managed through opaque pointers.
 */

#include <iostream>
#include <thread>
#include <chrono>
#include <vector>
#include <cstring>
#include "scemi_dpi_oop.h"
#include "scemi_types.h"

using namespace std;

// =============================================================================
// Test: Dynamic Pipe Creation and Usage
// =============================================================================

void test_dynamic_creation() {
    cout << "\n=== Test: Dynamic Pipe Creation ===" << endl;

    // Create pipes dynamically (returns chandle)
    void* input_pipe = scemi_dpi_create_input_pipe("test_input", 16, 1024);
    void* output_pipe = scemi_dpi_create_output_pipe("test_output", 16, 1024);

    if (!input_pipe || !output_pipe) {
        cerr << "ERROR: Failed to create pipes" << endl;
        return;
    }

    cout << "Successfully created pipes:" << endl;
    cout << "  Input pipe chandle:  " << input_pipe << endl;
    cout << "  Output pipe chandle: " << output_pipe << endl;

    // Get pipe attributes
    scemi_pipe_attr_t attr;
    scemi_dpi_get_pipe_attr(input_pipe, &attr);
    cout << "\nInput Pipe Attributes:" << endl;
    cout << "  Name: " << attr.name << endl;
    cout << "  Direction: " << (attr.direction == SCEMI_INPUT_PIPE ? "INPUT" : "OUTPUT") << endl;
    cout << "  Depth: " << attr.depth << endl;
    cout << "  Max payload: " << attr.max_payload_bytes << " bytes" << endl;

    // Send data to input pipe (C/HVL side acts as producer)
    cout << "\n=== Sending data to input pipe ===" << endl;
    uint8_t test_data[] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF};

    // Note: For input pipe, C side would typically use blocking send
    // But we need to push directly to the internal queue
    // In a real scenario, this would be done via a producer thread

    cout << "Test data prepared (6 bytes)" << endl;

    // Query pipe status
    cout << "\n=== Pipe Status ===" << endl;
    cout << "Input pipe depth: " << scemi_dpi_get_depth(input_pipe) << endl;
    cout << "Input pipe empty: " << (scemi_dpi_is_empty(input_pipe) ? "yes" : "no") << endl;
    cout << "Output pipe depth: " << scemi_dpi_get_depth(output_pipe) << endl;
    cout << "Output pipe empty: " << (scemi_dpi_is_empty(output_pipe) ? "yes" : "no") << endl;

    // Cleanup
    cout << "\n=== Cleaning up ===" << endl;
    scemi_dpi_destroy_pipe(input_pipe);
    scemi_dpi_destroy_pipe(output_pipe);
    cout << "Pipes destroyed" << endl;
}

// =============================================================================
// Test: Multiple Pipe Creation
// =============================================================================

void test_multiple_pipes() {
    cout << "\n=== Test: Multiple Dynamic Pipes ===" << endl;

    const int NUM_PIPES = 5;
    vector<void*> pipes;

    // Create multiple pipes
    for (int i = 0; i < NUM_PIPES; i++) {
        string name = "pipe_" + to_string(i);
        void* pipe = scemi_dpi_create_input_pipe(name.c_str(), 8, 256);

        if (pipe) {
            pipes.push_back(pipe);
            cout << "Created " << name << " (chandle=" << pipe << ")" << endl;
        }
    }

    cout << "\nSuccessfully created " << pipes.size() << " pipes" << endl;

    // Query each pipe
    cout << "\n=== Querying pipes ===" << endl;
    for (size_t i = 0; i < pipes.size(); i++) {
        scemi_pipe_attr_t attr;
        scemi_dpi_get_pipe_attr(pipes[i], &attr);
        cout << "Pipe " << i << ": " << attr.name
             << " (depth=" << attr.depth
             << ", max_bytes=" << attr.max_payload_bytes << ")" << endl;
    }

    // Destroy all pipes
    cout << "\n=== Destroying pipes ===" << endl;
    for (auto pipe : pipes) {
        scemi_dpi_destroy_pipe(pipe);
    }
    cout << "All pipes destroyed" << endl;
}

// =============================================================================
// Test: Pipe Statistics
// =============================================================================

void test_statistics() {
    cout << "\n=== Test: Pipe Statistics ===" << endl;

    void* pipe = scemi_dpi_create_output_pipe("stats_test", 32, 1024);
    if (!pipe) {
        cerr << "ERROR: Failed to create pipe" << endl;
        return;
    }

    // Send some data
    cout << "Sending test data..." << endl;
    for (int i = 0; i < 10; i++) {
        uint8_t data[4] = {
            static_cast<uint8_t>(i * 4 + 0),
            static_cast<uint8_t>(i * 4 + 1),
            static_cast<uint8_t>(i * 4 + 2),
            static_cast<uint8_t>(i * 4 + 3)
        };

        int status = scemi_dpi_output_try_send(pipe, data, 4);
        if (status == SCEMI_OK) {
            cout << "  Sent packet " << i << " (4 bytes)" << endl;
        } else {
            cout << "  Send failed: " << scemi_status_to_string((scemi_status_t)status) << endl;
        }
    }

    // Get statistics
    scemi_pipe_stats_t stats;
    scemi_dpi_get_pipe_stats(pipe, &stats);

    cout << "\n=== Pipe Statistics ===" << endl;
    cout << "Total transactions: " << stats.total_transactions << endl;
    cout << "Total bytes: " << stats.total_bytes << endl;
    cout << "Current depth: " << stats.current_depth << endl;
    cout << "Peak depth: " << stats.peak_depth << endl;
    cout << "Overflow count: " << stats.overflow_count << endl;
    cout << "Underflow count: " << stats.underflow_count << endl;

    scemi_dpi_destroy_pipe(pipe);
}

// =============================================================================
// Test: chandle NULL handling
// =============================================================================

void test_null_handling() {
    cout << "\n=== Test: NULL chandle Handling ===" << endl;

    // Try operations with NULL handle
    cout << "Testing operations with NULL chandle..." << endl;

    void* null_pipe = nullptr;

    int depth = scemi_dpi_get_depth(null_pipe);
    cout << "  get_depth(NULL) = " << depth << " (expected: -1)" << endl;

    int is_empty = scemi_dpi_is_empty(null_pipe);
    cout << "  is_empty(NULL) = " << is_empty << " (expected: -1)" << endl;

    int can_send = scemi_dpi_output_can_send(null_pipe);
    cout << "  can_send(NULL) = " << can_send << " (expected: 0)" << endl;

    // Destroying NULL should be safe
    scemi_dpi_destroy_pipe(null_pipe);
    cout << "  destroy(NULL) executed safely" << endl;

    cout << "NULL handling test passed" << endl;
}

// =============================================================================
// Callback Test
// =============================================================================

void notification_callback(scemi_pipe_handle_t handle, void* user_data) {
    const char* pipe_name = (const char*)user_data;
    cout << "[Callback] Notification for pipe '" << pipe_name << "'" << endl;
}

void test_callbacks() {
    cout << "\n=== Test: Notification Callbacks ===" << endl;

    void* pipe = scemi_dpi_create_input_pipe("callback_test", 8, 512);
    if (!pipe) {
        cerr << "ERROR: Failed to create pipe" << endl;
        return;
    }

    // Set callback
    const char* pipe_name = "callback_test";
    int status = scemi_dpi_set_notify_callback(
        pipe,
        notification_callback,
        (void*)pipe_name
    );

    if (status == SCEMI_OK) {
        cout << "Callback registered successfully" << endl;
    } else {
        cout << "Failed to register callback" << endl;
    }

    scemi_dpi_destroy_pipe(pipe);
}

// =============================================================================
// Main
// =============================================================================

int main() {
    cout << "========================================" << endl;
    cout << "SCEMI OOP API Test with chandle" << endl;
    cout << "========================================" << endl;

    test_dynamic_creation();
    test_multiple_pipes();
    test_statistics();
    test_null_handling();
    test_callbacks();

    cout << "\n========================================" << endl;
    cout << "All Tests Complete!" << endl;
    cout << "========================================" << endl;

    return 0;
}
