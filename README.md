# SCEMI Dynamic Pipes Implementation with DPI

A complete implementation of SCEMI 2.4 (Standard Co-Emulation Modeling Interface) Dynamic Pipes using SystemVerilog DPI (Direct Programming Interface).

## Overview

This project provides a production-ready implementation of SCEMI Transaction Pipes with dynamic byte array payloads, enabling efficient communication between Hardware Description Language (HDL) and High-Level Verification (HVL/C) environments.

### Key Features

- **SCEMI 2.4 Compliant**: Full implementation following the SCEMI specification
- **Dynamic Payloads**: Support for variable-length byte arrays
- **Bidirectional Communication**:
  - Input Pipes (C/HVL → HDL)
  - Output Pipes (HDL → C/HVL)
- **Blocking & Non-Blocking Operations**: Both task-based blocking and function-based non-blocking APIs
- **Thread-Safe**: C++ backend with mutex-protected FIFO operations
- **Configurable**: Parameterizable pipe depth, payload size, and polling intervals
- **Comprehensive Testing**: Includes testbenches and example programs

## Architecture

```
┌─────────────────────────────────────────────────────────────┐
│                    C/HVL Environment                        │
│  ┌──────────────────────────────────────────────────────┐  │
│  │  Application Layer (Test Programs, Drivers)          │  │
│  └─────────────────┬────────────────────────────────────┘  │
│                    │                                        │
│  ┌─────────────────▼────────────────────────────────────┐  │
│  │  SCEMI Pipe Manager (C++)                           │  │
│  │  - Dynamic FIFO Management                           │  │
│  │  - Thread-safe Operations                            │  │
│  │  - Notification Callbacks                            │  │
│  └─────────────────┬────────────────────────────────────┘  │
└────────────────────┼────────────────────────────────────────┘
                     │
              ┌──────▼──────┐
              │  DPI Layer  │
              │  (svdpi.h)  │
              └──────┬──────┘
                     │
┌────────────────────▼────────────────────────────────────────┐
│                    HDL Environment                          │
│  ┌──────────────────────────────────────────────────────┐  │
│  │  scemi_input_pipe  │  scemi_output_pipe             │  │
│  │  - receive()       │  - send()                       │  │
│  │  - try_receive()   │  - try_send()                   │  │
│  │  - can_receive()   │  - flush()                      │  │
│  └─────────────────┬────────────────┬───────────────────┘  │
│                    │                │                       │
│  ┌─────────────────▼────────────────▼───────────────────┐  │
│  │         HDL Design Under Test (DUT)                  │  │
│  └──────────────────────────────────────────────────────┘  │
└─────────────────────────────────────────────────────────────┘
```

## Directory Structure

```
.
├── README.md                      # This file
├── rtl/                           # SystemVerilog RTL files
│   ├── scemi/
│   │   ├── scemi_types.svh        # Type definitions and constants
│   │   ├── scemi_input_pipe.sv    # Input pipe (C→HDL) implementation
│   │   └── scemi_output_pipe.sv   # Output pipe (HDL→C) implementation
│   └── tb/
│       └── scemi_tb.sv            # Testbench
├── src/                           # C/C++ source files
│   ├── include/
│   │   ├── scemi_types.h          # C type definitions
│   │   └── scemi_dpi.h            # DPI function declarations
│   └── dpi/
│       └── scemi_pipe_manager.cpp # DPI implementation with FIFO
├── examples/
│   └── scemi_test_c.cpp           # C++ test program
├── docs/
│   ├── SCEMI_Design_Overview.md   # Architecture and design
│   └── API_Reference.md           # API documentation
└── build/                         # Build output directory
```

## Getting Started

### Prerequisites

- SystemVerilog simulator with DPI support (e.g., ModelSim, VCS, Xcelium, Verilator)
- C++11 or later compiler
- Make or CMake (for building)

### Building the C++ Library

```bash
# Using g++
cd src/dpi
g++ -std=c++11 -fPIC -shared -o libscemi_dpi.so \
    -I../include \
    scemi_pipe_manager.cpp

# Or build the standalone test
cd examples
g++ -std=c++11 -o scemi_test \
    -I../src/include \
    scemi_test_c.cpp \
    ../src/dpi/scemi_pipe_manager.cpp \
    -lpthread
```

### Running the Testbench

```bash
# Example with QuestaSim/ModelSim
cd rtl/tb

# Compile
vlog -sv +incdir+../scemi ../scemi/*.sv scemi_tb.sv
vlog -dpiheader dpiheader.h ../scemi/*.sv

# Compile C++ DPI
g++ -std=c++11 -fPIC -shared -o libscemi_dpi.so \
    -I../../src/include \
    -I$(MODEL_TECH)/../include \
    ../../src/dpi/scemi_pipe_manager.cpp

# Simulate
vsim -c -sv_lib libscemi_dpi scemi_tb -do "run -all; quit"
```

## API Reference

### Input Pipe (C/HVL → HDL)

#### C/HVL Side (Producer)

```c
// Initialize pipe
scemi_pipe_handle_t handle = scemi_dpi_pipe_init(
    "my_input_pipe",      // Name
    SCEMI_INPUT_PIPE,     // Direction
    16,                   // Depth
    1024                  // Max payload bytes
);

// Send data (blocking)
uint8_t data[] = {0x01, 0x02, 0x03, 0x04};
scemi_dpi_input_pipe_send(handle, data, 4);

// Send data (non-blocking)
int status = scemi_dpi_input_pipe_try_send(handle, data, 4);
if (status == SCEMI_PIPE_FULL) {
    // Handle full pipe
}
```

#### HDL Side (Consumer)

```systemverilog
// Instantiate pipe
scemi_input_pipe #(
    .PIPE_NAME("my_input_pipe"),
    .PIPE_DEPTH(16),
    .MAX_PAYLOAD_BYTES(1024)
) input_pipe (
    .clk(clk),
    .rst_n(rst_n)
);

// Receive data (blocking)
byte unsigned recv_data[];
int recv_bytes;
scemi_status_t status;
input_pipe.receive(recv_data, recv_bytes, status);

// Receive data (non-blocking)
status = input_pipe.try_receive(recv_data, recv_bytes);
if (status == SCEMI_PIPE_EMPTY) begin
    // No data available
end
```

### Output Pipe (HDL → C/HVL)

#### HDL Side (Producer)

```systemverilog
// Instantiate pipe
scemi_output_pipe #(
    .PIPE_NAME("my_output_pipe"),
    .PIPE_DEPTH(16),
    .MAX_PAYLOAD_BYTES(1024)
) output_pipe (
    .clk(clk),
    .rst_n(rst_n)
);

// Send data (blocking)
byte unsigned send_data[] = '{8'h10, 8'h20, 8'h30, 8'h40};
scemi_status_t status;
output_pipe.send(send_data, 4, status);

// Send data (non-blocking)
status = output_pipe.try_send(send_data, 4);
if (status == SCEMI_PIPE_FULL) begin
    // Pipe is full
end

// Flush pipe
output_pipe.flush(status);
```

#### C/HVL Side (Consumer)

```c
// Receive data (blocking)
uint8_t buffer[1024];
int num_received;
scemi_dpi_output_pipe_receive(handle, buffer, 1024, &num_received);

// Receive data (non-blocking)
int status = scemi_dpi_output_pipe_try_receive(
    handle, buffer, 1024, &num_received
);
if (status == SCEMI_PIPE_EMPTY) {
    // No data available
}
```

## Key Concepts

### Pipe Direction

- **Input Pipe**: Data flows from C/HVL (Producer) to HDL (Consumer)
- **Output Pipe**: Data flows from HDL (Producer) to C/HVL (Consumer)

### Blocking vs Non-Blocking

- **Blocking Operations** (`send()`, `receive()`): Wait until operation can complete
  - Implemented as `task` in SystemVerilog
  - Use polling internally with configurable intervals

- **Non-Blocking Operations** (`try_send()`, `try_receive()`): Return immediately
  - Implemented as `function` in SystemVerilog
  - Return `SCEMI_PIPE_FULL` or `SCEMI_PIPE_EMPTY` if operation cannot complete

### Dynamic Payloads

- Payloads are variable-length byte arrays
- Each transaction can have different payload size
- Maximum payload size is configurable per pipe
- Efficient memory management with C++ `std::vector`

## Performance Considerations

### Polling Interval

The `POLL_INTERVAL_NS` parameter controls how often blocking operations check for pipe state changes:
- Smaller values: Lower latency, higher CPU usage
- Larger values: Higher latency, lower CPU usage
- Default: 100ns (recommended for most cases)

### Pipe Depth

Configure pipe depth based on:
- Expected burst sizes
- Producer/consumer rate mismatch
- Memory constraints

### Thread Safety

The C++ implementation uses mutexes and condition variables for thread-safe operations, allowing:
- Multiple threads to access different pipes concurrently
- Safe blocking/waking of threads waiting on pipe state changes

## Troubleshooting

### Pipe Initialization Fails

- Ensure DPI library is properly linked
- Check that pipe names are unique
- Verify parameters are within valid ranges

### Data Not Transferring

- Verify both sides are using the same pipe name
- Check that pipes are initialized on both sides
- Use debug prints to verify send/receive calls

### Compilation Errors

- Ensure `svdpi.h` is in include path (usually in simulator's include directory)
- Verify C++11 or later is being used
- Check that all source files are included in build

## Contributing

Contributions are welcome! Please follow these guidelines:
- Follow the existing code style
- Add tests for new features
- Update documentation as needed
- Ensure all tests pass before submitting

## License

This implementation is provided for educational and commercial use. Please refer to the SCEMI specification for standard compliance details.

## References

- [SCEMI 2.4 Specification](https://www.accellera.org/downloads/standards/scemi)
- SystemVerilog DPI Documentation
- IEEE 1800-2017 (SystemVerilog Language Reference)

## Authors

- Implementation based on SCEMI 2.4 specification
- DPI architecture and dynamic memory management

## Acknowledgments

- SCEMI Working Group at Accellera
- SystemVerilog DPI specification authors
