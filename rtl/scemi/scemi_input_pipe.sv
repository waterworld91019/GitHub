// =============================================================================
// SCEMI Dynamic Input Pipe - HDL Side Implementation
// =============================================================================
// This module implements the HDL Consumer side of a SCEMI Dynamic Input Pipe.
// Data flows: C/HVL (Producer) -> DPI -> HDL (Consumer)
//
// Features:
// - Blocking receive() task
// - Non-blocking try_receive() function
// - Dynamic byte array payloads
// - DPI-based communication with C/HVL side
//
// Specification: SCEMI 2.4 (Standard Co-Emulation Modeling Interface)
// =============================================================================

`include "scemi_types.svh"

module scemi_input_pipe #(
    parameter string       PIPE_NAME          = "default_input_pipe",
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

    import "DPI-C" function int scemi_dpi_input_pipe_receive(
        input int handle,
        output byte unsigned data[],
        input int max_bytes,
        output int num_bytes_received
    );

    import "DPI-C" function int scemi_dpi_input_pipe_try_receive(
        input int handle,
        output byte unsigned data[],
        input int max_bytes,
        output int num_bytes_received
    );

    import "DPI-C" function int scemi_dpi_input_pipe_can_receive(
        input int handle
    );

    import "DPI-C" function int scemi_dpi_pipe_get_depth(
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
            int'(SCEMI_INPUT_PIPE),
            PIPE_DEPTH,
            MAX_PAYLOAD_BYTES
        );

        if (pipe_handle == SCEMI_INVALID_HANDLE) begin
            $error("[SCEMI Input Pipe] Failed to initialize pipe '%s'", PIPE_NAME);
        end else begin
            $display("[SCEMI Input Pipe] Initialized pipe '%s' (handle=%0d)",
                     PIPE_NAME, pipe_handle);
            initialized = 1;
        end
    end

    // =========================================================================
    // Blocking Receive Task
    // =========================================================================
    // Receives data from the pipe (blocks until data is available)
    // This is called from HDL testbench/consumer side

    task automatic receive(
        output byte unsigned data[],
        output int num_bytes,
        output scemi_status_t status
    );
        byte unsigned temp_data[];
        int temp_bytes;
        int dpi_status;

        if (!initialized) begin
            status = SCEMI_NOT_INITIALIZED;
            num_bytes = 0;
            return;
        end

        // Allocate temporary buffer
        temp_data = new[MAX_PAYLOAD_BYTES];

        // Poll until data is available (blocking behavior)
        while (1) begin
            // Check if data is available
            if (scemi_dpi_input_pipe_can_receive(pipe_handle)) begin
                // Try to receive data
                dpi_status = scemi_dpi_input_pipe_try_receive(
                    pipe_handle,
                    temp_data,
                    MAX_PAYLOAD_BYTES,
                    temp_bytes
                );

                if (dpi_status == SCEMI_OK) begin
                    // Success - copy data to output
                    data = new[temp_bytes];
                    for (int i = 0; i < temp_bytes; i++) begin
                        data[i] = temp_data[i];
                    end
                    num_bytes = temp_bytes;
                    status = SCEMI_OK;
                    return;
                end else if (dpi_status != SCEMI_PIPE_EMPTY) begin
                    // Error occurred
                    status = scemi_status_t'(dpi_status);
                    num_bytes = 0;
                    return;
                end
            end

            // Wait before polling again
            #(POLL_INTERVAL_NS * 1ns);
        end
    endtask

    // =========================================================================
    // Non-Blocking Try Receive Function
    // =========================================================================
    // Attempts to receive data from the pipe (returns immediately)
    // Returns SCEMI_OK if successful, SCEMI_PIPE_EMPTY if no data available

    function automatic scemi_status_t try_receive(
        output byte unsigned data[],
        output int num_bytes
    );
        byte unsigned temp_data[];
        int temp_bytes;
        int dpi_status;

        if (!initialized) begin
            num_bytes = 0;
            return SCEMI_NOT_INITIALIZED;
        end

        // Allocate temporary buffer
        temp_data = new[MAX_PAYLOAD_BYTES];

        // Try to receive data (non-blocking)
        dpi_status = scemi_dpi_input_pipe_try_receive(
            pipe_handle,
            temp_data,
            MAX_PAYLOAD_BYTES,
            temp_bytes
        );

        if (dpi_status == SCEMI_OK) begin
            // Success - copy data to output
            data = new[temp_bytes];
            for (int i = 0; i < temp_bytes; i++) begin
                data[i] = temp_data[i];
            end
            num_bytes = temp_bytes;
            return SCEMI_OK;
        end else begin
            // Failed or empty
            num_bytes = 0;
            return scemi_status_t'(dpi_status);
        end
    endfunction

    // =========================================================================
    // Query Functions
    // =========================================================================

    function automatic bit can_receive();
        if (!initialized) return 0;
        return scemi_dpi_input_pipe_can_receive(pipe_handle) ? 1'b1 : 1'b0;
    endfunction

    function automatic int get_depth();
        if (!initialized) return -1;
        return scemi_dpi_pipe_get_depth(pipe_handle);
    endfunction

    function automatic bit is_empty();
        if (!initialized) return 1;
        return scemi_dpi_pipe_is_empty(pipe_handle) ? 1'b1 : 1'b0;
    endfunction

    // =========================================================================
    // Debug and Monitoring
    // =========================================================================

    `ifdef SCEMI_DEBUG
    always @(posedge clk) begin
        if (initialized && can_receive()) begin
            $display("[SCEMI Input Pipe '%s'] Data available (depth=%0d)",
                     PIPE_NAME, get_depth());
        end
    end
    `endif

endmodule
