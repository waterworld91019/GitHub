// =============================================================================
// SCEMI Dynamic Pipes - Object-Oriented Package with chandle
// =============================================================================
// This package provides class-based SCEMI pipes using chandle for dynamic
// memory management on the C side.
//
// Key Features:
// - chandle-based handle management (opaque C pointers)
// - Dynamic creation: C resources created when SV object is instantiated
// - Automatic cleanup: C resources freed when SV object is destroyed
// - Object-oriented API matching SCEMI 2.4 specification
//
// Usage Example:
//   scemi_dynamic_input_pipe in_pipe = new("my_pipe", 16, 1024);
//   in_pipe.receive(data, num_bytes);
//   in_pipe.destroy();  // Explicit cleanup
// =============================================================================

package scemi_pipe_pkg;

    `include "scemi_types.svh"

    // =========================================================================
    // DPI Imports for chandle-based API
    // =========================================================================

    // Create pipe and return chandle (opaque C pointer)
    import "DPI-C" function chandle scemi_dpi_create_input_pipe(
        input string name,
        input int depth,
        input int max_payload_bytes
    );

    import "DPI-C" function chandle scemi_dpi_create_output_pipe(
        input string name,
        input int depth,
        input int max_payload_bytes
    );

    // Destroy pipe and free C resources
    import "DPI-C" function void scemi_dpi_destroy_pipe(
        input chandle handle
    );

    // Input pipe operations with chandle
    import "DPI-C" function int scemi_dpi_input_receive(
        input chandle handle,
        output byte unsigned data[],
        input int max_bytes,
        output int num_bytes_received
    );

    import "DPI-C" function int scemi_dpi_input_try_receive(
        input chandle handle,
        output byte unsigned data[],
        input int max_bytes,
        output int num_bytes_received
    );

    import "DPI-C" function int scemi_dpi_input_can_receive(
        input chandle handle
    );

    // Output pipe operations with chandle
    import "DPI-C" function int scemi_dpi_output_send(
        input chandle handle,
        input byte unsigned data[],
        input int num_bytes
    );

    import "DPI-C" function int scemi_dpi_output_try_send(
        input chandle handle,
        input byte unsigned data[],
        input int num_bytes
    );

    import "DPI-C" function int scemi_dpi_output_can_send(
        input chandle handle
    );

    import "DPI-C" function int scemi_dpi_output_flush(
        input chandle handle
    );

    // Query functions
    import "DPI-C" function int scemi_dpi_get_depth(
        input chandle handle
    );

    import "DPI-C" function int scemi_dpi_is_empty(
        input chandle handle
    );

    import "DPI-C" function int scemi_dpi_is_full(
        input chandle handle
    );

    // =========================================================================
    // SCEMI Dynamic Input Pipe Class (C/HVL → HDL)
    // =========================================================================

    class scemi_dynamic_input_pipe;

        // Private members
        local chandle       m_handle;           // C-side opaque pointer
        local string        m_name;
        local int           m_depth;
        local int           m_max_payload_bytes;
        local int           m_poll_interval_ns;

        // Constructor - dynamically creates C-side resources
        function new(
            string name = "input_pipe",
            int depth = 16,
            int max_payload_bytes = 1024,
            int poll_interval_ns = 100
        );
            m_name = name;
            m_depth = depth;
            m_max_payload_bytes = max_payload_bytes;
            m_poll_interval_ns = poll_interval_ns;

            // Create C-side FIFO dynamically
            m_handle = scemi_dpi_create_input_pipe(name, depth, max_payload_bytes);

            if (m_handle == null) begin
                $error("[SCEMI Input Pipe] Failed to create pipe '%s'", name);
            end else begin
                $display("[SCEMI Input Pipe] Created '%s' (handle=%p, depth=%0d, max_bytes=%0d)",
                         name, m_handle, depth, max_payload_bytes);
            end
        endfunction

        // Destructor - explicitly destroy C-side resources
        function void destroy();
            if (m_handle != null) begin
                $display("[SCEMI Input Pipe] Destroying '%s' (handle=%p)", m_name, m_handle);
                scemi_dpi_destroy_pipe(m_handle);
                m_handle = null;
            end
        endfunction

        // Blocking receive (SCEMI standard API)
        task receive(
            output byte unsigned data[],
            output int num_bytes
        );
            scemi_status_t status;
            receive_status(data, num_bytes, status);

            if (status != SCEMI_OK) begin
                $error("[SCEMI Input Pipe '%s'] Receive failed: %s",
                       m_name, scemi_status_to_string(status));
            end
        endtask

        // Blocking receive with status return
        task receive_status(
            output byte unsigned data[],
            output int num_bytes,
            output scemi_status_t status
        );
            byte unsigned temp_data[];
            int temp_bytes;
            int dpi_status;

            if (m_handle == null) begin
                status = SCEMI_NOT_INITIALIZED;
                num_bytes = 0;
                return;
            end

            temp_data = new[m_max_payload_bytes];

            // Polling loop for blocking behavior
            forever begin
                if (scemi_dpi_input_can_receive(m_handle)) begin
                    dpi_status = scemi_dpi_input_try_receive(
                        m_handle, temp_data, m_max_payload_bytes, temp_bytes
                    );

                    if (dpi_status == SCEMI_OK) begin
                        // Success - allocate exact size and copy
                        data = new[temp_bytes];
                        for (int i = 0; i < temp_bytes; i++) begin
                            data[i] = temp_data[i];
                        end
                        num_bytes = temp_bytes;
                        status = SCEMI_OK;
                        return;
                    end else if (dpi_status != SCEMI_PIPE_EMPTY) begin
                        status = scemi_status_t'(dpi_status);
                        num_bytes = 0;
                        return;
                    end
                end

                #(m_poll_interval_ns * 1ns);
            end
        endtask

        // Non-blocking try_receive (SCEMI standard API)
        function scemi_status_t try_receive(
            output byte unsigned data[],
            output int num_bytes
        );
            byte unsigned temp_data[];
            int temp_bytes;
            int dpi_status;

            if (m_handle == null) begin
                num_bytes = 0;
                return SCEMI_NOT_INITIALIZED;
            end

            temp_data = new[m_max_payload_bytes];

            dpi_status = scemi_dpi_input_try_receive(
                m_handle, temp_data, m_max_payload_bytes, temp_bytes
            );

            if (dpi_status == SCEMI_OK) begin
                data = new[temp_bytes];
                for (int i = 0; i < temp_bytes; i++) begin
                    data[i] = temp_data[i];
                end
                num_bytes = temp_bytes;
            end else begin
                num_bytes = 0;
            end

            return scemi_status_t'(dpi_status);
        endfunction

        // Query functions (SCEMI standard API)
        function bit can_receive();
            if (m_handle == null) return 0;
            return scemi_dpi_input_can_receive(m_handle) ? 1'b1 : 1'b0;
        endfunction

        function int get_depth();
            if (m_handle == null) return -1;
            return scemi_dpi_get_depth(m_handle);
        endfunction

        function bit is_empty();
            if (m_handle == null) return 1;
            return scemi_dpi_is_empty(m_handle) ? 1'b1 : 1'b0;
        endfunction

        function string get_name();
            return m_name;
        endfunction

    endclass : scemi_dynamic_input_pipe

    // =========================================================================
    // SCEMI Dynamic Output Pipe Class (HDL → C/HVL)
    // =========================================================================

    class scemi_dynamic_output_pipe;

        // Private members
        local chandle       m_handle;
        local string        m_name;
        local int           m_depth;
        local int           m_max_payload_bytes;
        local int           m_poll_interval_ns;

        // Constructor - dynamically creates C-side resources
        function new(
            string name = "output_pipe",
            int depth = 16,
            int max_payload_bytes = 1024,
            int poll_interval_ns = 100
        );
            m_name = name;
            m_depth = depth;
            m_max_payload_bytes = max_payload_bytes;
            m_poll_interval_ns = poll_interval_ns;

            // Create C-side FIFO dynamically
            m_handle = scemi_dpi_create_output_pipe(name, depth, max_payload_bytes);

            if (m_handle == null) begin
                $error("[SCEMI Output Pipe] Failed to create pipe '%s'", name);
            end else begin
                $display("[SCEMI Output Pipe] Created '%s' (handle=%p, depth=%0d, max_bytes=%0d)",
                         name, m_handle, depth, max_payload_bytes);
            end
        endfunction

        // Destructor
        function void destroy();
            if (m_handle != null) begin
                $display("[SCEMI Output Pipe] Destroying '%s' (handle=%p)", m_name, m_handle);
                scemi_dpi_destroy_pipe(m_handle);
                m_handle = null;
            end
        endfunction

        // Blocking send (SCEMI standard API)
        task send(
            input byte unsigned data[],
            input int num_bytes
        );
            scemi_status_t status;
            send_status(data, num_bytes, status);

            if (status != SCEMI_OK) begin
                $error("[SCEMI Output Pipe '%s'] Send failed: %s",
                       m_name, scemi_status_to_string(status));
            end
        endtask

        // Blocking send with status
        task send_status(
            input byte unsigned data[],
            input int num_bytes,
            output scemi_status_t status
        );
            int dpi_status;

            if (m_handle == null) begin
                status = SCEMI_NOT_INITIALIZED;
                return;
            end

            if (num_bytes > m_max_payload_bytes) begin
                status = SCEMI_INVALID_PARAM;
                $error("[SCEMI Output Pipe '%s'] Payload too large: %0d > %0d",
                       m_name, num_bytes, m_max_payload_bytes);
                return;
            end

            // Polling loop for blocking behavior
            forever begin
                if (scemi_dpi_output_can_send(m_handle)) begin
                    dpi_status = scemi_dpi_output_try_send(m_handle, data, num_bytes);

                    if (dpi_status == SCEMI_OK) begin
                        status = SCEMI_OK;
                        return;
                    end else if (dpi_status != SCEMI_PIPE_FULL) begin
                        status = scemi_status_t'(dpi_status);
                        return;
                    end
                end

                #(m_poll_interval_ns * 1ns);
            end
        endtask

        // Non-blocking try_send (SCEMI standard API)
        function scemi_status_t try_send(
            input byte unsigned data[],
            input int num_bytes
        );
            int dpi_status;

            if (m_handle == null) begin
                return SCEMI_NOT_INITIALIZED;
            end

            if (num_bytes > m_max_payload_bytes) begin
                $error("[SCEMI Output Pipe '%s'] Payload too large", m_name);
                return SCEMI_INVALID_PARAM;
            end

            dpi_status = scemi_dpi_output_try_send(m_handle, data, num_bytes);
            return scemi_status_t'(dpi_status);
        endfunction

        // Flush operations (SCEMI standard API)
        task flush();
            scemi_status_t status;

            if (m_handle == null) return;

            forever begin
                int dpi_status = scemi_dpi_output_flush(m_handle);
                if (dpi_status == SCEMI_OK) return;
                #(m_poll_interval_ns * 1ns);
            end
        endtask

        function scemi_status_t try_flush();
            if (m_handle == null) return SCEMI_NOT_INITIALIZED;
            return scemi_status_t'(scemi_dpi_output_flush(m_handle));
        endfunction

        // Query functions
        function bit can_send();
            if (m_handle == null) return 0;
            return scemi_dpi_output_can_send(m_handle) ? 1'b1 : 1'b0;
        endfunction

        function int get_depth();
            if (m_handle == null) return -1;
            return scemi_dpi_get_depth(m_handle);
        endfunction

        function bit is_empty();
            if (m_handle == null) return 1;
            return scemi_dpi_is_empty(m_handle) ? 1'b1 : 1'b0;
        endfunction

        function bit is_full();
            if (m_handle == null) return 0;
            return scemi_dpi_is_full(m_handle) ? 1'b1 : 1'b0;
        endfunction

        function string get_name();
            return m_name;
        endfunction

    endclass : scemi_dynamic_output_pipe

endpackage : scemi_pipe_pkg
