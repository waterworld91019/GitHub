/**
 * @file scemi_test_c.cpp
 * @brief C/C++ Side Test Program for SCEMI Dynamic Pipes
 *
 * This program demonstrates how to use SCEMI Dynamic Pipes from the C/HVL side.
 * It can be compiled as a standalone test or integrated with a SystemVerilog
 * simulation using DPI.
 *
 * Test Scenarios:
 * 1. Input Pipe: Send data from C to HDL
 * 2. Output Pipe: Receive data from HDL to C
 */

#include <iostream>
#include <thread>
#include <chrono>
#include <vector>
#include <cstring>
#include "scemi_dpi.h"
#include "scemi_types.h"

using namespace std;

// =============================================================================
// Test Configuration
// =============================================================================
const char* INPUT_PIPE_NAME  = "test_input_pipe";
const char* OUTPUT_PIPE_NAME = "test_output_pipe";
const int   PIPE_DEPTH       = 16;
const int   MAX_PAYLOAD      = 1024;

// =============================================================================
// Test: Input Pipe Producer (C sends data to HDL)
// =============================================================================
void test_input_pipe_producer(scemi_pipe_handle_t handle) {
    cout << "\n=== Test Input Pipe Producer (C -> HDL) ===" << endl;

    // Test data patterns
    vector<vector<uint8_t>> test_patterns = {
        {0x01, 0x02, 0x03, 0x04},                    // 4 bytes
        {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF},       // 6 bytes
        {0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x80}  // 8 bytes
    };

    for (size_t i = 0; i < test_patterns.size(); i++) {
        const auto& pattern = test_patterns[i];

        cout << "Sending pattern " << i << " (" << pattern.size() << " bytes): ";
        for (auto byte : pattern) {
            printf("%02X ", byte);
        }
        cout << endl;

        // Send data using blocking send
        int status = scemi_dpi_input_pipe_send(
            handle,
            pattern.data(),
            pattern.size()
        );

        if (status == SCEMI_OK) {
            cout << "  -> Sent successfully" << endl;
        } else {
            cout << "  -> Send failed: " << scemi_status_to_string((scemi_status_t)status) << endl;
        }

        // Small delay between sends
        this_thread::sleep_for(chrono::milliseconds(100));
    }

    cout << "=== Input Pipe Producer Test Complete ===" << endl;
}

// =============================================================================
// Test: Output Pipe Consumer (C receives data from HDL)
// =============================================================================
void test_output_pipe_consumer(scemi_pipe_handle_t handle) {
    cout << "\n=== Test Output Pipe Consumer (HDL -> C) ===" << endl;

    uint8_t buffer[MAX_PAYLOAD];
    int num_received;

    // Try to receive multiple packets
    for (int i = 0; i < 5; i++) {
        cout << "Attempting to receive packet " << i << "..." << endl;

        // Use try_receive (non-blocking)
        int status = scemi_dpi_output_pipe_try_receive(
            handle,
            buffer,
            MAX_PAYLOAD,
            &num_received
        );

        if (status == SCEMI_OK) {
            cout << "  -> Received " << num_received << " bytes: ";
            for (int j = 0; j < num_received; j++) {
                printf("%02X ", buffer[j]);
            }
            cout << endl;
        } else if (status == SCEMI_PIPE_EMPTY) {
            cout << "  -> Pipe empty, waiting..." << endl;
            this_thread::sleep_for(chrono::milliseconds(200));
        } else {
            cout << "  -> Receive failed: " << scemi_status_to_string((scemi_status_t)status) << endl;
        }
    }

    cout << "=== Output Pipe Consumer Test Complete ===" << endl;
}

// =============================================================================
// Callback for Pipe Notifications
// =============================================================================
void pipe_notify_callback(scemi_pipe_handle_t handle, void* user_data) {
    const char* pipe_name = (const char*)user_data;
    cout << "[Notification] Pipe '" << pipe_name << "' state changed" << endl;
}

// =============================================================================
// Main Test Function
// =============================================================================
int main() {
    cout << "======================================" << endl;
    cout << "SCEMI Dynamic Pipes Test (C/C++ Side)" << endl;
    cout << "======================================" << endl;

    // Initialize pipes
    cout << "\nInitializing pipes..." << endl;

    scemi_pipe_handle_t input_handle = scemi_dpi_pipe_init(
        INPUT_PIPE_NAME,
        SCEMI_INPUT_PIPE,
        PIPE_DEPTH,
        MAX_PAYLOAD
    );

    scemi_pipe_handle_t output_handle = scemi_dpi_pipe_init(
        OUTPUT_PIPE_NAME,
        SCEMI_OUTPUT_PIPE,
        PIPE_DEPTH,
        MAX_PAYLOAD
    );

    if (input_handle == SCEMI_INVALID_HANDLE || output_handle == SCEMI_INVALID_HANDLE) {
        cerr << "ERROR: Failed to initialize pipes" << endl;
        return 1;
    }

    cout << "Input pipe handle: " << input_handle << endl;
    cout << "Output pipe handle: " << output_handle << endl;

    // Set notification callbacks
    scemi_dpi_pipe_set_notify_callback(input_handle, pipe_notify_callback, (void*)INPUT_PIPE_NAME);
    scemi_dpi_pipe_set_notify_callback(output_handle, pipe_notify_callback, (void*)OUTPUT_PIPE_NAME);

    // Get pipe attributes
    scemi_pipe_attr_t input_attr, output_attr;
    scemi_dpi_pipe_get_attr(input_handle, &input_attr);
    scemi_dpi_pipe_get_attr(output_handle, &output_attr);

    cout << "\nInput Pipe Attributes:" << endl;
    cout << "  Name: " << input_attr.name << endl;
    cout << "  Direction: " << (input_attr.direction == SCEMI_INPUT_PIPE ? "INPUT" : "OUTPUT") << endl;
    cout << "  Depth: " << input_attr.depth << endl;
    cout << "  Max Payload: " << input_attr.max_payload_bytes << " bytes" << endl;

    cout << "\nOutput Pipe Attributes:" << endl;
    cout << "  Name: " << output_attr.name << endl;
    cout << "  Direction: " << (output_attr.direction == SCEMI_INPUT_PIPE ? "INPUT" : "OUTPUT") << endl;
    cout << "  Depth: " << output_attr.depth << endl;
    cout << "  Max Payload: " << output_attr.max_payload_bytes << " bytes" << endl;

    // Run tests
    test_input_pipe_producer(input_handle);
    test_output_pipe_consumer(output_handle);

    // Print statistics
    scemi_pipe_stats_t input_stats, output_stats;
    scemi_dpi_pipe_get_stats(input_handle, &input_stats);
    scemi_dpi_pipe_get_stats(output_handle, &output_stats);

    cout << "\n=== Final Statistics ===" << endl;
    cout << "Input Pipe:" << endl;
    cout << "  Total transactions: " << input_stats.total_transactions << endl;
    cout << "  Total bytes: " << input_stats.total_bytes << endl;
    cout << "  Peak depth: " << input_stats.peak_depth << endl;
    cout << "  Overflow count: " << input_stats.overflow_count << endl;

    cout << "\nOutput Pipe:" << endl;
    cout << "  Total transactions: " << output_stats.total_transactions << endl;
    cout << "  Total bytes: " << output_stats.total_bytes << endl;
    cout << "  Peak depth: " << output_stats.peak_depth << endl;
    cout << "  Underflow count: " << output_stats.underflow_count << endl;

    // Cleanup
    cout << "\nClosing pipes..." << endl;
    scemi_dpi_pipe_close(input_handle);
    scemi_dpi_pipe_close(output_handle);

    cout << "\n=== Test Complete ===" << endl;
    return 0;
}
