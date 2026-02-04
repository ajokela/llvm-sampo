# Sampo LLVM Backend

This is an LLVM backend for the Sampo 16-bit RISC CPU.

## Architecture Overview

Sampo is a 16-bit RISC processor with:
- 16 general-purpose registers (R0-R15)
- 16-bit word size and address space (64KB)
- Fixed-width instructions (16-bit standard, 32-bit extended)
- Load/store architecture
- Little-endian byte order

### Registers

| Register | ABI Name | Purpose |
|----------|----------|---------|
| R0 | zero | Hardwired zero |
| R1 | ra | Return address |
| R2 | sp | Stack pointer |
| R3 | gp | Global pointer |
| R4-R7 | a0-a3 | Arguments / Return values |
| R8-R11 | t0-t3 | Temporaries (caller-saved) |
| R12-R15 | s0-s3 | Saved (callee-saved) |

### Instruction Formats

- **Format R**: Register-register operations (16-bit)
- **Format I**: Immediate operations with 8-bit immediate (16-bit)
- **Format S**: Store operations (16-bit)
- **Format B**: Branch operations with 8-bit offset (16-bit)
- **Format J**: Jump operations with 12-bit offset (16-bit)
- **Format X**: Extended operations with 16-bit immediate (32-bit)

## Building

### Configure LLVM with Sampo target

```bash
mkdir build && cd build
cmake -G Ninja ../llvm \
    -DCMAKE_BUILD_TYPE=Release \
    -DLLVM_TARGETS_TO_BUILD="Sampo" \
    -DLLVM_ENABLE_PROJECTS="clang;lld"
ninja
```

### Build only the Sampo backend (faster for development)

```bash
cmake -G Ninja ../llvm \
    -DCMAKE_BUILD_TYPE=Debug \
    -DLLVM_TARGETS_TO_BUILD="Sampo" \
    -DLLVM_ENABLE_ASSERTIONS=ON
ninja
```

## Usage

### Compile C code

```bash
# Compile to assembly
clang --target=sampo-unknown-none -S -O2 hello.c -o hello.s

# Compile to object file
clang --target=sampo-unknown-none -c -O2 hello.c -o hello.o

# Link
ld.lld -T sampo.ld hello.o -o hello.elf
```

### Compile LLVM IR

```bash
# Compile IR to assembly
llc -mtriple=sampo-unknown-none -O2 hello.ll -o hello.s

# Compile IR to object file
llc -mtriple=sampo-unknown-none -O2 -filetype=obj hello.ll -o hello.o
```

### Assemble

```bash
llvm-mc -triple=sampo-unknown-none -filetype=obj hello.s -o hello.o
```

### Disassemble

```bash
llvm-objdump -d hello.o
```

## Testing

```bash
# Run all Sampo tests
llvm-lit llvm/test/CodeGen/Sampo/
llvm-lit llvm/test/MC/Sampo/
```

## Target Features

- `mul` - Hardware multiply/divide support
- `blockops` - Block memory operations (LDIR, LDDR, etc.)
- `altregs` - Alternate register set (EXX instruction)

Enable features with `-mattr=+mul,+blockops`.

## Calling Convention

- Arguments: R4, R5, R6, R7 (excess on stack)
- Return value: R4 (and R5 for 32-bit)
- Caller-saved: R1, R4-R11
- Callee-saved: R12-R15
- Stack pointer: R2 (grows downward)
- Frame pointer: Not used (framepointer elimination enabled)

## Files

```
Sampo/
├── Sampo.td                      # Top-level TableGen
├── SampoRegisterInfo.td          # Register definitions
├── SampoInstrFormats.td          # Instruction formats
├── SampoInstrInfo.td             # Instruction definitions
├── SampoCallingConv.td           # Calling conventions
├── SampoRegisterBanks.td         # GlobalISel register banks
├── SampoTargetMachine.cpp/h      # Target machine
├── SampoSubtarget.cpp/h          # Subtarget features
├── SampoFrameLowering.cpp/h      # Stack frame handling
├── SampoInstrInfo.cpp/h          # Instruction info
├── SampoRegisterInfo.cpp/h       # Register info
├── SampoISelLowering.cpp/h       # SelectionDAG lowering
├── SampoCallLowering.cpp/h       # GlobalISel call lowering
├── SampoLegalizerInfo.cpp/h      # GlobalISel type legalization
├── SampoRegisterBankInfo.cpp/h   # GlobalISel register banks
├── SampoInstructionSelector.cpp  # GlobalISel instruction selection
├── AsmParser/                    # Assembly parser
├── Disassembler/                 # Disassembler
├── MCTargetDesc/                 # MC layer (encoding, ELF)
└── TargetInfo/                   # Target registration
```

## References

- Sampo ISA Reference: `/Users/alexjokela/projects/sampo/sampo-reference.md`
- Sampo Emulator: `/Users/alexjokela/projects/sampo/semu/`
- Sampo Assembler: `/Users/alexjokela/projects/sampo/sasm/`
