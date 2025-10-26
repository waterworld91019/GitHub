// =============================================================================
// SCEMI Dynamic Output Pipe - HDL Side Implementation
// =============================================================================
// This module implements the HDL Producer side of a SCEMI Dynamic Output Pipe.
// Data flows: HDL (Producer) -> DPI -> C/HVL (Consumer)
//
// Features:
// - Blocking send() task
// - Non-blocking try_send() function
// - Dynamic byte array payloads
// - DPI-based communication with C/HVL side
// - Flush operations
//
// Specification: SCEMI 2.4 (Standard Co-Emulation Modeling Interface)
// =============================================================================

`include "scemi_types.svh"

module scemi_output_pipe #(
    parameter string       PIPE_NAME          = "default_output_pipe",
    parameter int          PIPE_DEPTH         = 16,
    parameter int          MAX_PAYLOAD_BYTES  = 1024,
    parameter int          POLL_INTERVAL_NS   = 100  // Polling interval for blocking operations
) (
    input  logic clk,
    input  logic rst_n
);

    // =========================================================================
    // DPI Function Imports
    // =========================================================================

    import "DPI-C" function int scemi_dpi_pipe_init(
        input string name,
        input int direction,
        input int depth,
        input int max_payload_bytes
    );

    import "DPI-C" function int scemi_dpi_output_pipe_send(
        input int handle,
        input byte unsigned data[],
        input int num_bytes
    );

    import "DPI-C" function int scemi_dpi_output_pipe_try_send(
        input int handle,
        input byte unsigned data[],
        input int num_bytes
    );

    import "DPI-C" function int scemi_dpi_output_pipe_can_send(
        input int handle
    );

    import "DPI-C" function int scemi_dpi_pipe_flush(
        input int handle
    );

    import "DPI-C" function int scemi_dpi_pipe_try_flush(
        input int handle
    );

    import "DPI-C" function int scemi_dpi_pipe_get_depth(
        input int handle
    );

    import "DPI-C" function int scemi_dpi_pipe_is_full(
        input int handle
    );

    import "DPI-C" function int scemi_dpi_pipe_is_empty(
        input int handle
    );

    // =========================================================================
    // Local Variables
    // =========================================================================

    scemi_pipe_handle_t pipe_handle;
    logic               initialized;

    // =========================================================================
    // Initialization
    // =========================================================================

    initial begin
        initialized = 0;
        pipe_handle = SCEMI_INVALID_HANDLE;

        // Wait for reset deassertion
        @(posedge rst_n);

        // Initialize pipe via DPI
        pipe_handle = scemi_dpi_pipe_init(
            PIPE_NAME,
            int'(SCEMI_OUTPUT_PIPE),
            PIPE_DEPTH,
            MAX_PAYLOAD_BYTES
        );

        if (pipe_handle == SCEMI_INVALID_HANDLE) begin
            $error("[SCEMI Output Pipe] Failed to initialize pipe '%s'", PIPE_NAME);
        end else begin
            $display("[SCEMI Output Pipe] Initialized pipe '%s' (handle=%0d)",
                     PIPE_NAME, pipe_handle);
            initialized = 1;
        end
    end

    // =========================================================================
    // Blocking Send Task
    // =========================================================================
    // Sends data to the pipe (blocks until space is available)
    // This is called from HDL testbench/producer side

    task automatic send(
        input byte unsigned data[],
        input int num_bytes,
        output scemi_status_t status
    );
        int dpi_status;

        if (!initialized) begin
            status = SCEMI_NOT_INITIALIZED;
            return;
        end

        if (num_bytes > MAX_PAYLOAD_BYTES) begin
            status = SCEMI_INVALID_PARAM;
            $error("[SCEMI Output Pipe '%s'] Payload too large: %0d > %0d bytes",
                   PIPE_NAME, num_bytes, MAX_PAYLOAD_BYTES);
            return;
        end

        // Poll until space is available (blocking behavior)
        while (1) begin
            // Check if space is available
            if (scemi_dpi_output_pipe_can_send(pipe_handle)) begin
                // Try to send data
                dpi_status = scemi_dpi_output_pipe_try_send(
                    pipe_handle,
                    data,
                    num_bytes
                );

                if (dpi_status == SCEMI_OK) begin
                    // Success
                    status = SCEMI_OK;
                    return;
                end else if (dpi_status != SCEMI_PIPE_FULL) begin
                    // Error occurred
                    status = scemi_status_t'(dpi_status);
                    return;
                end
            end

            // Wait before polling again
            #(POLL_INTERVAL_NS * 1ns);
        end
    endtask

    // =========================================================================
    // Non-Blocking Try Send Function
    // =========================================================================
    // Attempts to send data to the pipe (returns immediately)
    // Returns SCEMI_OK if successful, SCEMI_PIPE_FULL if no space available

    function automatic scemi_status_t try_send(
        input byte unsigned data[],
        input int num_bytes
    );
        int dpi_status;

        if (!initialized) begin
            return SCEMI_NOT_INITIALIZED;
        end

        if (num_bytes > MAX_PAYLOAD_BYTES) begin
            $error("[SCEMI Output Pipe '%s'] Payload too large: %0d > %0d bytes",
                   PIPE_NAME, num_bytes, MAX_PAYLOAD_BYTES);
            return SCEMI_INVALID_PARAM;
        end

        // Try to send data (non-blocking)
        dpi_status = scemi_dpi_output_pipe_try_send(
            pipe_handle,
            data,
            num_bytes
        );

        return scemi_status_t'(dpi_status);
    endfunction

    // =========================================================================
    // Flush Operations
    // =========================================================================

    // Blocking flush - waits until pipe is empty
    task automatic flush(output scemi_status_t status);
        int dpi_status;

        if (!initialized) begin
            status = SCEMI_NOT_INITIALIZED;
            return;
        end

        // Poll until pipe is empty
        while (1) begin
            dpi_status = scemi_dpi_pipe_try_flush(pipe_handle);

            if (dpi_status == SCEMI_OK) begin
                // Pipe is empty
                status = SCEMI_OK;
                return;
            end

            // Wait before polling again
            #(POLL_INTERVAL_NS * 1ns);
        end
    endtask

    // Non-blocking flush - returns immediately
    function automatic scemi_status_t try_flush();
        int dpi_status;

        if (!initialized) begin
            return SCEMI_NOT_INITIALIZED;
        end

        dpi_status = scemi_dpi_pipe_try_flush(pipe_handle);
        return scemi_status_t'(dpi_status);
    endfunction

    // =========================================================================
    // Query Functions
    // =========================================================================

    function automatic bit can_send();
        if (!initialized) return 0;
        return scemi_dpi_output_pipe_can_send(pipe_handle) ? 1'b1 : 1'b0;
    endfunction

    function automatic int get_depth();
        if (!initialized) return -1;
        return scemi_dpi_pipe_get_depth(pipe_handle);
    endfunction

    function automatic bit is_empty();
        if (!initialized) return 1;
        return scemi_dpi_pipe_is_empty(pipe_handle) ? 1'b1 : 1'b0;
    endfunction

    function automatic bit is_full();
        if (!initialized) return 0;
        return scemi_dpi_pipe_is_full(pipe_handle) ? 1'b1 : 1'b0;
    endfunction

    // =========================================================================
    // Debug and Monitoring
    // =========================================================================

    `ifdef SCEMI_DEBUG
    always @(posedge clk) begin
        if (initialized) begin
            $display("[SCEMI Output Pipe '%s'] depth=%0d/%0d, can_send=%0b",
                     PIPE_NAME, get_depth(), PIPE_DEPTH, can_send());
        end
    end
    `endif

endmodule
