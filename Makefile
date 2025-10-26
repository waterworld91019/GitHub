# =============================================================================
# SCEMI Dynamic Pipes - Makefile
# =============================================================================
# This Makefile provides targets for building and testing the SCEMI Dynamic
# Pipes implementation.
#
# Usage:
#   make all          - Build everything
#   make lib          - Build C++ DPI library
#   make test_cpp     - Build C++ standalone test
#   make sim          - Run SystemVerilog simulation (requires simulator)
#   make clean        - Clean build artifacts
# =============================================================================

# -----------------------------------------------------------------------------
# Configuration
# -----------------------------------------------------------------------------

# C++ compiler
CXX         := g++
CXXFLAGS    := -std=c++11 -Wall -Wextra -O2 -fPIC
CXXLIBS     := -lpthread

# Directories
SRC_DIR     := src
INC_DIR     := $(SRC_DIR)/include
DPI_DIR     := $(SRC_DIR)/dpi
BUILD_DIR   := build
EXAMPLES    := examples
RTL_DIR     := rtl
TB_DIR      := $(RTL_DIR)/tb

# Source files
DPI_SRC     := $(DPI_DIR)/scemi_pipe_manager.cpp
DPI_HDR     := $(INC_DIR)/scemi_dpi.h $(INC_DIR)/scemi_types.h
TEST_SRC    := $(EXAMPLES)/scemi_test_c.cpp

# Output files
DPI_LIB     := $(BUILD_DIR)/libscemi_dpi.so
TEST_EXE    := $(BUILD_DIR)/scemi_test

# SystemVerilog simulator (can be overridden)
# Options: vcs, questa, xcelium, verilator
SIM         ?= questa

# Simulator-specific settings
ifeq ($(SIM),questa)
    VLOG    := vlog
    VSIM    := vsim
    VFLAGS  := -sv +incdir+$(RTL_DIR)/scemi
    SFLAGS  := -c -do "run -all; quit"
endif

ifeq ($(SIM),vcs)
    VLOG    := vlogan
    VSIM    := vcs
    VFLAGS  := -sverilog +incdir+$(RTL_DIR)/scemi
    SFLAGS  := -R
endif

# -----------------------------------------------------------------------------
# Targets
# -----------------------------------------------------------------------------

.PHONY: all lib test_cpp sim clean help

# Default target
all: lib test_cpp

# Build DPI shared library
lib: $(DPI_LIB)

$(DPI_LIB): $(DPI_SRC) $(DPI_HDR) | $(BUILD_DIR)
	@echo "Building DPI library..."
	$(CXX) $(CXXFLAGS) -shared -o $@ \
		-I$(INC_DIR) \
		$(DPI_SRC) \
		$(CXXLIBS)
	@echo "DPI library built: $@"

# Build C++ standalone test
test_cpp: $(TEST_EXE)

$(TEST_EXE): $(TEST_SRC) $(DPI_SRC) $(DPI_HDR) | $(BUILD_DIR)
	@echo "Building C++ test program..."
	$(CXX) $(CXXFLAGS) -o $@ \
		-I$(INC_DIR) \
		$(TEST_SRC) \
		$(DPI_SRC) \
		$(CXXLIBS)
	@echo "Test program built: $@"

# Run C++ standalone test
run_cpp: $(TEST_EXE)
	@echo "Running C++ test..."
	$(TEST_EXE)

# Compile SystemVerilog with DPI
compile_sv: $(DPI_LIB)
	@echo "Compiling SystemVerilog with $(SIM)..."
ifeq ($(SIM),questa)
	cd $(BUILD_DIR) && \
	$(VLOG) $(VFLAGS) \
		../$(RTL_DIR)/scemi/scemi_types.svh \
		../$(RTL_DIR)/scemi/scemi_input_pipe.sv \
		../$(RTL_DIR)/scemi/scemi_output_pipe.sv \
		../$(RTL_DIR)/tb/scemi_tb.sv
	@echo "Compilation complete"
endif

# Run simulation
sim: compile_sv
	@echo "Running simulation with $(SIM)..."
ifeq ($(SIM),questa)
	cd $(BUILD_DIR) && \
	$(VSIM) -sv_lib $(DPI_LIB:$(BUILD_DIR)/lib%.so=%) \
		scemi_tb $(SFLAGS)
endif

# Create build directory
$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR)

# Clean build artifacts
clean:
	@echo "Cleaning build artifacts..."
	rm -rf $(BUILD_DIR)
	rm -f *.vcd *.log transcript vsim.wlf
	rm -rf work csrc simv* *.daidir
	@echo "Clean complete"

# Help target
help:
	@echo "SCEMI Dynamic Pipes - Makefile"
	@echo ""
	@echo "Targets:"
	@echo "  all          - Build C++ library and test (default)"
	@echo "  lib          - Build DPI shared library"
	@echo "  test_cpp     - Build C++ standalone test"
	@echo "  run_cpp      - Run C++ standalone test"
	@echo "  compile_sv   - Compile SystemVerilog with DPI"
	@echo "  sim          - Run SystemVerilog simulation"
	@echo "  clean        - Remove build artifacts"
	@echo "  help         - Show this help message"
	@echo ""
	@echo "Variables:"
	@echo "  SIM          - Simulator to use (questa, vcs, xcelium)"
	@echo "                 Default: questa"
	@echo ""
	@echo "Examples:"
	@echo "  make all                 # Build everything"
	@echo "  make run_cpp             # Run C++ test"
	@echo "  make sim SIM=questa      # Run with QuestaSim"
	@echo "  make sim SIM=vcs         # Run with VCS"

# -----------------------------------------------------------------------------
# Development Targets
# -----------------------------------------------------------------------------

.PHONY: format check

# Format code (requires clang-format)
format:
	@echo "Formatting C++ code..."
	find $(SRC_DIR) $(EXAMPLES) -name "*.cpp" -o -name "*.h" | \
		xargs clang-format -i -style=file
	@echo "Format complete"

# Run static analysis (requires cppcheck)
check:
	@echo "Running static analysis..."
	cppcheck --enable=all --inconclusive \
		-I$(INC_DIR) \
		$(DPI_DIR) $(EXAMPLES)
	@echo "Analysis complete"

# -----------------------------------------------------------------------------
# Installation (optional)
# -----------------------------------------------------------------------------

PREFIX ?= /usr/local

.PHONY: install uninstall

install: lib
	@echo "Installing SCEMI DPI library..."
	install -d $(PREFIX)/lib
	install -m 755 $(DPI_LIB) $(PREFIX)/lib/
	install -d $(PREFIX)/include/scemi
	install -m 644 $(INC_DIR)/*.h $(PREFIX)/include/scemi/
	@echo "Installation complete"

uninstall:
	@echo "Uninstalling SCEMI DPI library..."
	rm -f $(PREFIX)/lib/libscemi_dpi.so
	rm -rf $(PREFIX)/include/scemi
	@echo "Uninstall complete"
