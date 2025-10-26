// =============================================================================
// SCEMI OOP Testbench - Dynamic Pipe Creation Example
// =============================================================================
// This testbench demonstrates the object-oriented API with dynamic pipe
// creation using chandle.
//
// Key Features:
// - Pipes created dynamically with 'new' keyword
// - C-side resources allocated when SV object is instantiated
// - Clean, intuitive API matching SCEMI 2.4 specification
// - Proper resource cleanup with destroy() method
// =============================================================================

`timescale 1ns/1ps

module scemi_oop_tb;

    import scemi_pipe_pkg::*;

    // =========================================================================
    // Test Configuration
    // =========================================================================
    parameter int CLK_PERIOD_NS = 10;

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
        $display("[%0t] Reset deasserted", $time);
    end

    // =========================================================================
    // Test Process: Dynamic Pipe Creation
    // =========================================================================

    initial begin
        scemi_dynamic_input_pipe  input_pipe;
        scemi_dynamic_output_pipe output_pipe;
        byte unsigned data[];
        int num_bytes;
        scemi_status_t status;

        // Wait for reset
        wait(rst_n);
        #(CLK_PERIOD_NS * 10);

        $display("\n========================================");
        $display("SCEMI OOP Dynamic Pipe Creation Test");
        $display("========================================\n");

        // =====================================================================
        // Test 1: Create input pipe dynamically
        // =====================================================================
        $display("[%0t] Test 1: Creating input pipe dynamically...", $time);

        input_pipe = new("my_input_pipe", 16, 1024);

        if (input_pipe == null) begin
            $fatal("[%0t] Failed to create input pipe", $time);
        end

        $display("[%0t] Input pipe created successfully!", $time);
        $display("  - Name: %s", input_pipe.get_name());
        $display("  - Depth: %0d", input_pipe.get_depth());
        $display("  - Empty: %0b", input_pipe.is_empty());

        // =====================================================================
        // Test 2: Create output pipe dynamically
        // =====================================================================
        $display("\n[%0t] Test 2: Creating output pipe dynamically...", $time);

        output_pipe = new("my_output_pipe", 8, 512, 50);  // Custom poll interval

        if (output_pipe == null) begin
            $fatal("[%0t] Failed to create output pipe", $time);
        end

        $display("[%0t] Output pipe created successfully!", $time);
        $display("  - Name: %s", output_pipe.get_name());
        $display("  - Can send: %0b", output_pipe.can_send());

        // =====================================================================
        // Test 3: Use input pipe with non-blocking API
        // =====================================================================
        $display("\n[%0t] Test 3: Testing input pipe (non-blocking)...", $time);

        // Try to receive (should be empty initially)
        status = input_pipe.try_receive(data, num_bytes);
        $display("[%0t] Try receive result: %s", $time, scemi_status_to_string(status));

        if (status != SCEMI_PIPE_EMPTY) begin
            $warning("[%0t] Expected SCEMI_PIPE_EMPTY but got %s",
                     $time, scemi_status_to_string(status));
        end

        // =====================================================================
        // Test 4: Use output pipe to send data
        // =====================================================================
        $display("\n[%0t] Test 4: Sending data via output pipe...", $time);

        data = new[5];
        data = '{8'h11, 8'h22, 8'h33, 8'h44, 8'h55};

        status = output_pipe.try_send(data, 5);
        $display("[%0t] Try send result: %s", $time, scemi_status_to_string(status));

        if (status == SCEMI_OK) begin
            $display("[%0t] Successfully sent 5 bytes", $time);
            $display("  - Pipe depth: %0d", output_pipe.get_depth());
        end

        // Send more data
        for (int i = 0; i < 3; i++) begin
            data = new[4];
            for (int j = 0; j < 4; j++) begin
                data[j] = 8'(i * 16 + j);
            end

            status = output_pipe.try_send(data, 4);
            $display("[%0t] Send packet %0d: %s (depth=%0d)",
                     $time, i, scemi_status_to_string(status),
                     output_pipe.get_depth());

            #(CLK_PERIOD_NS * 5);
        end

        // =====================================================================
        // Test 5: Query pipe status
        // =====================================================================
        $display("\n[%0t] Test 5: Querying pipe status...", $time);

        $display("Input Pipe:");
        $display("  - Name: %s", input_pipe.get_name());
        $display("  - Depth: %0d", input_pipe.get_depth());
        $display("  - Empty: %0b", input_pipe.is_empty());
        $display("  - Can receive: %0b", input_pipe.can_receive());

        $display("Output Pipe:");
        $display("  - Name: %s", output_pipe.get_name());
        $display("  - Depth: %0d", output_pipe.get_depth());
        $display("  - Empty: %0b", output_pipe.is_empty());
        $display("  - Full: %0b", output_pipe.is_full());
        $display("  - Can send: %0b", output_pipe.can_send());

        // =====================================================================
        // Test 6: Multiple pipes (demonstrating scalability)
        // =====================================================================
        $display("\n[%0t] Test 6: Creating multiple pipes dynamically...", $time);

        begin
            scemi_dynamic_input_pipe pipe_array[4];

            for (int i = 0; i < 4; i++) begin
                string pipe_name = $sformatf("pipe_%0d", i);
                pipe_array[i] = new(pipe_name, 4, 128);
                $display("[%0t] Created %s", $time, pipe_array[i].get_name());
            end

            $display("[%0t] Successfully created %0d pipes!", $time, 4);

            // Cleanup
            for (int i = 0; i < 4; i++) begin
                pipe_array[i].destroy();
            end
            $display("[%0t] Destroyed all temporary pipes", $time);
        end

        // =====================================================================
        // Test 7: Flush operation
        // =====================================================================
        $display("\n[%0t] Test 7: Testing flush operation...", $time);

        status = output_pipe.try_flush();
        if (status == SCEMI_OK) begin
            $display("[%0t] Pipe is already empty", $time);
        end else begin
            $display("[%0t] Pipe not empty (has %0d elements), flushing...",
                     $time, output_pipe.get_depth());
            // Note: Blocking flush would wait until empty
        end

        // =====================================================================
        // Cleanup
        // =====================================================================
        $display("\n[%0t] Cleaning up pipes...", $time);

        input_pipe.destroy();
        output_pipe.destroy();

        $display("[%0t] All pipes destroyed", $time);

        #(CLK_PERIOD_NS * 20);

        $display("\n========================================");
        $display("Test Complete!");
        $display("========================================");
        $finish;
    end

    // =========================================================================
    // Test Process: Concurrent pipe usage
    // =========================================================================

    initial begin
        scemi_dynamic_input_pipe concurrent_pipe;
        byte unsigned recv_data[];
        int recv_bytes;

        wait(rst_n);
        #(CLK_PERIOD_NS * 100);

        $display("\n[%0t] === Concurrent Test: Creating pipe in parallel thread ===", $time);

        concurrent_pipe = new("concurrent_pipe", 32, 2048, 200);

        // Attempt non-blocking receives periodically
        repeat(5) begin
            #(CLK_PERIOD_NS * 50);

            if (concurrent_pipe.can_receive()) begin
                scemi_status_t status = concurrent_pipe.try_receive(recv_data, recv_bytes);
                if (status == SCEMI_OK) begin
                    $display("[%0t] Concurrent pipe received %0d bytes", $time, recv_bytes);
                end
            end else begin
                $display("[%0t] Concurrent pipe: no data available", $time);
            end
        end

        concurrent_pipe.destroy();
        $display("[%0t] Concurrent pipe destroyed", $time);
    end

    // =========================================================================
    // Waveform Dump
    // =========================================================================

    initial begin
        `ifdef DUMP_VCD
        $dumpfile("scemi_oop_tb.vcd");
        $dumpvars(0, scemi_oop_tb);
        `endif
    end

endmodule
