// =============================================================================
// SCEMI Dynamic Pipes Testbench
// =============================================================================
// This testbench demonstrates the usage of SCEMI Dynamic Pipes with DPI.
//
// Test Scenarios:
// 1. Input Pipe: HDL receives data from C/HVL
// 2. Output Pipe: HDL sends data to C/HVL
// 3. Bidirectional communication
//
// =============================================================================

`timescale 1ns/1ps

module scemi_tb;

    // =========================================================================
    // Test Configuration
    // =========================================================================
    parameter string INPUT_PIPE_NAME   = "test_input_pipe";
    parameter string OUTPUT_PIPE_NAME  = "test_output_pipe";
    parameter int    PIPE_DEPTH        = 16;
    parameter int    MAX_PAYLOAD_BYTES = 1024;
    parameter int    CLK_PERIOD_NS     = 10;

    // =========================================================================
    // Clock and Reset
    // =========================================================================
    logic clk;
    logic rst_n;

    initial begin
        clk = 0;
        forever #(CLK_PERIOD_NS/2) clk = ~clk;
    end

    initial begin
        rst_n = 0;
        #(CLK_PERIOD_NS * 5);
        rst_n = 1;
        $display("[TB] Reset deasserted at time %0t", $time);
    end

    // =========================================================================
    // Instantiate Input Pipe (C/HVL -> HDL)
    // =========================================================================
    scemi_input_pipe #(
        .PIPE_NAME(INPUT_PIPE_NAME),
        .PIPE_DEPTH(PIPE_DEPTH),
        .MAX_PAYLOAD_BYTES(MAX_PAYLOAD_BYTES),
        .POLL_INTERVAL_NS(100)
    ) input_pipe_inst (
        .clk(clk),
        .rst_n(rst_n)
    );

    // =========================================================================
    // Instantiate Output Pipe (HDL -> C/HVL)
    // =========================================================================
    scemi_output_pipe #(
        .PIPE_NAME(OUTPUT_PIPE_NAME),
        .PIPE_DEPTH(PIPE_DEPTH),
        .MAX_PAYLOAD_BYTES(MAX_PAYLOAD_BYTES),
        .POLL_INTERVAL_NS(100)
    ) output_pipe_inst (
        .clk(clk),
        .rst_n(rst_n)
    );

    // =========================================================================
    // Test Process: Input Pipe Consumer (HDL side)
    // =========================================================================
    // Receives data from C/HVL via Input Pipe

    initial begin
        byte unsigned recv_data[];
        int recv_bytes;
        scemi_status_t status;

        // Wait for initialization
        wait(rst_n);
        #(CLK_PERIOD_NS * 10);

        $display("\n=== Input Pipe Consumer Test (HDL Receives from C/HVL) ===");

        repeat(3) begin
            $display("[%0t] Waiting to receive data from input pipe...", $time);

            // Blocking receive
            input_pipe_inst.receive(recv_data, recv_bytes, status);

            if (status == SCEMI_OK) begin
                $write("[%0t] Received %0d bytes: ", $time, recv_bytes);
                for (int i = 0; i < recv_bytes; i++) begin
                    $write("%02X ", recv_data[i]);
                end
                $display("");
            end else begin
                $display("[%0t] Receive failed: %s", $time, scemi_status_to_string(status));
            end

            #(CLK_PERIOD_NS * 10);
        end

        $display("=== Input Pipe Consumer Test Complete ===\n");
    end

    // =========================================================================
    // Test Process: Output Pipe Producer (HDL side)
    // =========================================================================
    // Sends data to C/HVL via Output Pipe

    initial begin
        byte unsigned send_data[];
        scemi_status_t status;

        // Wait for initialization
        wait(rst_n);
        #(CLK_PERIOD_NS * 20);

        $display("\n=== Output Pipe Producer Test (HDL Sends to C/HVL) ===");

        // Send pattern 1: Incrementing bytes
        send_data = new[8];
        for (int i = 0; i < 8; i++) begin
            send_data[i] = 8'h10 + i;
        end

        $write("[%0t] Sending pattern 1 (%0d bytes): ", $time, send_data.size());
        for (int i = 0; i < send_data.size(); i++) begin
            $write("%02X ", send_data[i]);
        end
        $display("");

        output_pipe_inst.send(send_data, send_data.size(), status);
        if (status == SCEMI_OK) begin
            $display("[%0t]   -> Sent successfully", $time);
        end else begin
            $display("[%0t]   -> Send failed: %s", $time, scemi_status_to_string(status));
        end

        #(CLK_PERIOD_NS * 50);

        // Send pattern 2: Alternating bytes
        send_data = new[6];
        for (int i = 0; i < 6; i++) begin
            send_data[i] = (i % 2) ? 8'hAA : 8'h55;
        end

        $write("[%0t] Sending pattern 2 (%0d bytes): ", $time, send_data.size());
        for (int i = 0; i < send_data.size(); i++) begin
            $write("%02X ", send_data[i]);
        end
        $display("");

        output_pipe_inst.send(send_data, send_data.size(), status);
        if (status == SCEMI_OK) begin
            $display("[%0t]   -> Sent successfully", $time);
        end else begin
            $display("[%0t]   -> Send failed: %s", $time, scemi_status_to_string(status));
        end

        #(CLK_PERIOD_NS * 50);

        // Send pattern 3: Random-like bytes
        send_data = new[10];
        send_data = '{8'hDE, 8'hAD, 8'hBE, 8'hEF, 8'hCA, 8'hFE, 8'hBA, 8'hBE, 8'h12, 8'h34};

        $write("[%0t] Sending pattern 3 (%0d bytes): ", $time, send_data.size());
        for (int i = 0; i < send_data.size(); i++) begin
            $write("%02X ", send_data[i]);
        end
        $display("");

        output_pipe_inst.send(send_data, send_data.size(), status);
        if (status == SCEMI_OK) begin
            $display("[%0t]   -> Sent successfully", $time);
        end else begin
            $display("[%0t]   -> Send failed: %s", $time, scemi_status_to_string(status));
        end

        #(CLK_PERIOD_NS * 50);

        $display("=== Output Pipe Producer Test Complete ===\n");
    end

    // =========================================================================
    // Test Process: Non-Blocking Operations
    // =========================================================================

    initial begin
        byte unsigned try_data[];
        int try_bytes;
        scemi_status_t try_status;

        // Wait for initialization
        wait(rst_n);
        #(CLK_PERIOD_NS * 100);

        $display("\n=== Non-Blocking Operations Test ===");

        // Try receive (may fail if no data)
        for (int i = 0; i < 5; i++) begin
            try_status = input_pipe_inst.try_receive(try_data, try_bytes);

            if (try_status == SCEMI_OK) begin
                $write("[%0t] Try receive success (%0d bytes): ", $time, try_bytes);
                for (int j = 0; j < try_bytes; j++) begin
                    $write("%02X ", try_data[j]);
                end
                $display("");
            end else if (try_status == SCEMI_PIPE_EMPTY) begin
                $display("[%0t] Try receive: pipe empty", $time);
            end else begin
                $display("[%0t] Try receive failed: %s", $time, scemi_status_to_string(try_status));
            end

            #(CLK_PERIOD_NS * 20);
        end

        $display("=== Non-Blocking Operations Test Complete ===\n");
    end

    // =========================================================================
    // Test Monitor
    // =========================================================================

    initial begin
        wait(rst_n);

        forever begin
            #(CLK_PERIOD_NS * 100);

            $display("[%0t] Status:", $time);
            $display("  Input Pipe:  depth=%0d, can_recv=%0b, empty=%0b",
                     input_pipe_inst.get_depth(),
                     input_pipe_inst.can_receive(),
                     input_pipe_inst.is_empty());
            $display("  Output Pipe: depth=%0d, can_send=%0b, full=%0b, empty=%0b",
                     output_pipe_inst.get_depth(),
                     output_pipe_inst.can_send(),
                     output_pipe_inst.is_full(),
                     output_pipe_inst.is_empty());
        end
    end

    // =========================================================================
    // Simulation Control
    // =========================================================================

    initial begin
        // Dump waveforms
        `ifdef DUMP_VCD
        $dumpfile("scemi_tb.vcd");
        $dumpvars(0, scemi_tb);
        `endif

        // Run simulation for a fixed time
        #(CLK_PERIOD_NS * 2000);

        $display("\n========================================");
        $display("Simulation Complete");
        $display("========================================");
        $finish;
    end

    // =========================================================================
    // Assertions and Checks
    // =========================================================================

    // Check that pipes are properly initialized
    property pipe_initialized;
        @(posedge clk) disable iff (!rst_n)
        (rst_n) |-> ##10 (input_pipe_inst.initialized && output_pipe_inst.initialized);
    endproperty

    assert property (pipe_initialized)
        else $error("Pipes not initialized properly");

endmodule
