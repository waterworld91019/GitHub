// =============================================================================
// SCEMI Types and Constants Definition
// =============================================================================
// This file defines types, parameters, and constants for SCEMI 2.4
// Dynamic Pipes implementation using DPI.
//
// Specification: SCEMI 2.4 (Standard Co-Emulation Modeling Interface)
// =============================================================================

`ifndef SCEMI_TYPES_SVH
`define SCEMI_TYPES_SVH

// =============================================================================
// SCEMI Pipe Status Codes
// =============================================================================
typedef enum logic [2:0] {
    SCEMI_OK                = 3'h0,  // Operation successful
    SCEMI_ERROR             = 3'h1,  // General error
    SCEMI_PIPE_FULL         = 3'h2,  // Pipe is full, cannot send
    SCEMI_PIPE_EMPTY        = 3'h3,  // Pipe is empty, cannot receive
    SCEMI_TIMEOUT           = 3'h4,  // Operation timed out
    SCEMI_INVALID_PARAM     = 3'h5,  // Invalid parameter
    SCEMI_NOT_INITIALIZED   = 3'h6   // Pipe not initialized
} scemi_status_t;

// =============================================================================
// SCEMI Pipe Direction
// =============================================================================
typedef enum logic {
    SCEMI_INPUT_PIPE  = 1'b0,  // Data flows from HVL/C to HDL
    SCEMI_OUTPUT_PIPE = 1'b1   // Data flows from HDL to HVL/C
} scemi_pipe_direction_t;

// =============================================================================
// SCEMI Pipe Parameters
// =============================================================================
parameter int SCEMI_MAX_PIPE_NAME_LEN = 256;
parameter int SCEMI_MAX_PIPE_DEPTH    = 1024;
parameter int SCEMI_DEFAULT_DEPTH     = 16;
parameter int SCEMI_MAX_PAYLOAD_BYTES = 4096;

// =============================================================================
// SCEMI Pipe Handle Type
// =============================================================================
typedef int scemi_pipe_handle_t;
parameter scemi_pipe_handle_t SCEMI_INVALID_HANDLE = -1;

// =============================================================================
// Utility Functions
// =============================================================================

// Convert status to string for debugging
function automatic string scemi_status_to_string(scemi_status_t status);
    case (status)
        SCEMI_OK:               return "SCEMI_OK";
        SCEMI_ERROR:            return "SCEMI_ERROR";
        SCEMI_PIPE_FULL:        return "SCEMI_PIPE_FULL";
        SCEMI_PIPE_EMPTY:       return "SCEMI_PIPE_EMPTY";
        SCEMI_TIMEOUT:          return "SCEMI_TIMEOUT";
        SCEMI_INVALID_PARAM:    return "SCEMI_INVALID_PARAM";
        SCEMI_NOT_INITIALIZED:  return "SCEMI_NOT_INITIALIZED";
        default:                return "UNKNOWN_STATUS";
    endcase
endfunction

// Convert bytes to bit vector
function automatic void bytes_to_bits(
    input  byte unsigned data[],
    input  int num_bytes,
    output logic [7:0] bits[]
);
    bits = new[num_bytes];
    for (int i = 0; i < num_bytes; i++) begin
        bits[i] = data[i];
    end
endfunction

// Convert bit vector to bytes
function automatic void bits_to_bytes(
    input  logic [7:0] bits[],
    input  int num_bytes,
    output byte unsigned data[]
);
    data = new[num_bytes];
    for (int i = 0; i < num_bytes; i++) begin
        data[i] = bits[i];
    end
endfunction

`endif // SCEMI_TYPES_SVH
