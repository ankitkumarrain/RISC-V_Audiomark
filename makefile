# Makefile for Q15 AXPY RVV Challenge
# Supports RV32 and RV64 builds with and without standard library

# Toolchain configuration
RV64_PREFIX ?= riscv64-unknown-elf-
RV32_PREFIX ?= riscv32-unknown-elf-

# Compiler flags
CFLAGS_COMMON = -O2 -g -Wall -Wextra
CFLAGS_RV64 = -march=rv64gcv -mabi=lp64d
CFLAGS_RV32 = -march=rv32gcv -mabi=ilp32d
CFLAGS_BARE = -DNO_STDIO -nostdlib -static

# Source files
SRCS = q15_axpy_scalar.c q15_axpy_rvv.c main.c
HDRS = q15_axpy.h

# Output binaries
BIN_RV64 = q15_axpy_rv64.elf
BIN_RV64_BARE = q15_axpy_rv64_bare.elf
BIN_RV32 = q15_axpy_rv32.elf
BIN_RV32_BARE = q15_axpy_rv32_bare.elf

# Default target
.PHONY: all
all: rv64 rv64_bare rv32 rv32_bare

# RV64 targets
.PHONY: rv64
rv64: $(BIN_RV64)

$(BIN_RV64): $(SRCS) $(HDRS)
	$(RV64_PREFIX)gcc $(CFLAGS_COMMON) $(CFLAGS_RV64) $(SRCS) -o $@
	@echo "Built: $@"

.PHONY: rv64_bare
rv64_bare: $(BIN_RV64_BARE)

$(BIN_RV64_BARE): $(SRCS) $(HDRS)
	$(RV64_PREFIX)gcc $(CFLAGS_COMMON) $(CFLAGS_RV64) $(CFLAGS_BARE) $(SRCS) -o $@
	@echo "Built: $@"

# RV32 targets
.PHONY: rv32
rv32: $(BIN_RV32)

$(BIN_RV32): $(SRCS) $(HDRS)
	$(RV32_PREFIX)gcc $(CFLAGS_COMMON) $(CFLAGS_RV32) $(SRCS) -o $@
	@echo "Built: $@"

.PHONY: rv32_bare
rv32_bare: $(BIN_RV32_BARE)

$(BIN_RV32_BARE): $(SRCS) $(HDRS)
	$(RV32_PREFIX)gcc $(CFLAGS_COMMON) $(CFLAGS_RV32) $(CFLAGS_BARE) $(SRCS) -o $@
	@echo "Built: $@"

# Test targets
.PHONY: test_qemu_rv64
test_qemu_rv64: $(BIN_RV64_BARE)
	@echo "Running on QEMU RV64..."
	qemu-riscv64 -cpu rv64,v=true,vlen=256,vext_spec=v1.0 $(BIN_RV64_BARE)

.PHONY: test_qemu_rv32
test_qemu_rv32: $(BIN_RV32_BARE)
	@echo "Running on QEMU RV32..."
	qemu-riscv32 -cpu rv32,v=true,vlen=256,vext_spec=v1.0 $(BIN_RV32_BARE)

.PHONY: test_qemu
test_qemu: test_qemu_rv64

.PHONY: test_spike_rv64
test_spike_rv64: $(BIN_RV64)
	@echo "Running on Spike RV64..."
	spike --isa=rv64gcv --varch=vlen:256,elen:64 \
		$(shell which pk) $(BIN_RV64)

.PHONY: test_spike
test_spike: test_spike_rv64

# Disassembly targets
.PHONY: disasm_rv64
disasm_rv64: $(BIN_RV64)
	$(RV64_PREFIX)objdump -d $(BIN_RV64) > $(BIN_RV64:.elf=.asm)
	@echo "Disassembly saved to $(BIN_RV64:.elf=.asm)"

.PHONY: disasm_rv32
disasm_rv32: $(BIN_RV32)
	$(RV32_PREFIX)objdump -d $(BIN_RV32) > $(BIN_RV32:.elf=.asm)
	@echo "Disassembly saved to $(BIN_RV32:.elf=.asm)"

# Size analysis
.PHONY: size
size: $(BIN_RV64) $(BIN_RV32)
	@echo "=== RV64 Binary Size ==="
	$(RV64_PREFIX)size $(BIN_RV64)
	@echo ""
	@echo "=== RV32 Binary Size ==="
	$(RV32_PREFIX)size $(BIN_RV32)

# Clean
.PHONY: clean
clean:
	rm -f $(BIN_RV64) $(BIN_RV64_BARE) $(BIN_RV32) $(BIN_RV32_BARE)
	rm -f *.asm *.o
	@echo "Cleaned all build artifacts"

# Help
.PHONY: help
help:
	@echo "Q15 AXPY RVV Challenge - Makefile"
	@echo ""
	@echo "Targets:"
	@echo "  all           - Build all versions (default)"
	@echo "  rv64          - Build RV64 with stdio"
	@echo "  rv64_bare     - Build RV64 bare-metal"
	@echo "  rv32          - Build RV32 with stdio"
	@echo "  rv32_bare     - Build RV32 bare-metal"
	@echo "  test_qemu     - Run on QEMU (RV64)"
	@echo "  test_spike    - Run on Spike (RV64)"
	@echo "  disasm_rv64   - Generate disassembly for RV64"
	@echo "  disasm_rv32   - Generate disassembly for RV32"
	@echo "  size          - Show binary sizes"
	@echo "  clean         - Remove all build artifacts"
	@echo "  help          - Show this help"
	@echo ""
	@echo "Variables:"
	@echo "  RV64_PREFIX   - Toolchain prefix for RV64 (default: riscv64-unknown-elf-)"
	@echo "  RV32_PREFIX   - Toolchain prefix for RV32 (default: riscv32-unknown-elf-)"