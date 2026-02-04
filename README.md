# LLVM Backend for Sampo 16-bit RISC CPU

This repository contains an LLVM backend for the [Sampo](https://github.com/ajokela/sampo) 16-bit RISC CPU, enabling compilation of Rust, C, and other LLVM-based languages for custom Sampo hardware.

## Overview

Sampo is a custom 16-bit RISC processor designed with clean RISC principles and Z80-inspired features. This LLVM backend provides:

- **GlobalISel-based instruction selection** - Modern, modular code generation
- **Complete type legalization** - Handles 8/16/32/64-bit operations on 16-bit hardware
- **Rust support** - Full `libcore` and `liballoc` compilation
- **Calling convention** - R4-R7 for arguments, R1 for return address

## Architecture

```
Rust/C Source
      ↓
   Frontend (rustc/clang)
      ↓
   LLVM IR
      ↓
   GlobalISel (this backend)
      ↓
   Sampo Assembly
      ↓
   sasm Assembler
      ↓
   Binary → semu Emulator / FPGA
```

## Quick Start

### Building LLVM with Sampo Support

```bash
# Clone LLVM
git clone https://github.com/llvm/llvm-project.git
cd llvm-project

# Copy Sampo backend
cp -r /path/to/llvm-sampo/llvm/lib/Target/Sampo llvm/lib/Target/

# Add to CMakeLists.txt
echo 'set(LLVM_ALL_TARGETS "${LLVM_ALL_TARGETS};Sampo")' >> llvm/CMakeLists.txt

# Build
mkdir build && cd build
cmake -G Ninja \
  -DLLVM_ENABLE_PROJECTS="clang" \
  -DLLVM_TARGETS_TO_BUILD="Sampo" \
  -DCMAKE_BUILD_TYPE=Release \
  ../llvm
ninja
```

### Building Rust for Sampo

```bash
# Clone Rust (use the fork with Sampo support or add the target spec)
git clone https://github.com/rust-lang/rust.git rust-sampo
cd rust-sampo

# Copy target spec
cp /path/to/llvm-sampo/rust-target/sampo_unknown_none.rs \
   compiler/rustc_target/src/spec/targets/

# Configure to use custom LLVM
cat > config.toml << 'TOML'
[llvm]
download-ci-llvm = false

[build]
target = ["x86_64-unknown-linux-gnu", "sampo-unknown-none"]

[target.x86_64-unknown-linux-gnu]
llvm-config = "/path/to/llvm-sampo/build/bin/llvm-config"
TOML

# Build
./x.py build --stage 1 library --target sampo-unknown-none
```

### Hello World in Rust

```rust
#![no_std]
#![no_main]

extern "C" {
    fn putc(c: u8);
}

#[no_mangle]
pub extern "C" fn _start() {
    unsafe {
        putc(b'H');
        putc(b'i');
        putc(b'!');
        putc(b'\n');
    }
    loop {}
}

#[panic_handler]
fn panic(_: &core::panic::PanicInfo) -> ! {
    loop {}
}
```

Compile with:

```bash
rustc --target sampo-unknown-none \
      --sysroot /path/to/sysroot \
      -C opt-level=1 \
      --emit=asm \
      hello.rs
```

Output:

```asm
_start:
    LIX  R4, 72       ; 'H'
    JALX putc
    LIX  R4, 105      ; 'i'
    JALX putc
    LIX  R4, 33       ; '!'
    JALX putc
    LIX  R4, 10       ; '\n'
    JALX putc
.loop:
    J    .loop
```

## File Structure

```
llvm/lib/Target/Sampo/
├── Sampo.td                    # Top-level TableGen
├── SampoInstrInfo.td           # Instruction definitions
├── SampoRegisterInfo.td        # Register definitions
├── SampoCallingConv.td         # Calling convention
├── SampoCallLowering.cpp       # GlobalISel call lowering
├── SampoLegalizerInfo.cpp      # Type legalization rules
├── SampoInstructionSelector.cpp # Instruction selection
├── SampoAsmPrinter.cpp         # Assembly generation
├── MCTargetDesc/               # MC layer (encoding, printing)
└── TargetInfo/                 # Target registration
```

## Sampo Calling Convention

| Register | Alias | Purpose |
|----------|-------|---------|
| R0 | ZERO | Always 0 |
| R1 | RA | Return address |
| R2 | SP | Stack pointer |
| R3 | GP | Global pointer |
| R4-R7 | A0-A3 | Arguments / Return values |
| R8-R11 | T0-T3 | Temporaries (caller-saved) |
| R12-R15 | S0-S3 | Saved (callee-saved) |

## Related Projects

- [Sampo CPU](https://github.com/ajokela/sampo) - Architecture, assembler, emulator, FPGA RTL
- [tinycomputers.io](https://tinycomputers.io) - Blog series on Sampo development

## License

This project is licensed under the Apache License 2.0 with LLVM Exceptions, consistent with the LLVM project.

## Acknowledgments

This backend was developed with assistance from Claude Code (Anthropic). The iterative development process demonstrates how AI-assisted development can tackle complex compiler engineering challenges.
