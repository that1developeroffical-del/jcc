# JinX C

**JinX C** is a systems programming language built for deterministic memory management and zero overhead abstractions. Programmers can directly manipulate the hardware. There is no garbage collection, hidden allocations, or runtime bloat.

## Main Features
* **Lifecycle Guarantees** Explicit stack allocation using `new` and deterministic destruction via `delete`; accessing a deleted variable is caught at compile-time
* **No Pointers, Just References** Passing large structures and containers by reference without creating hidden copies or pointer aliasing bugs, enforced by using `nocopy` in function parameters
* **Contracts** Inline contract verification evaluated at compile-time for `pre()`, `static_assert()`, and `post()`, with configurable failure actions such as 'escape' or alternative function calls
* **Standard Function Containers**
    * `variant<T, ...>`: tagged union with automatic 8-byte alignment and deterministic destructor cleanup
    * `reserve<T>`: chunked, pass-by-reference file/stream reader
* **Threading** Stack-allocated thread contexts with built-in atomic state synchronisation
* **Hardware** Types allow abstractions of hardware (`monitor_t`, `kb_t`, `sport_t`, `pport_t`, `pstore_t`, `sstore_t`, `spk_t`, `mouse_t`, `nic_t`, `mic_t`, `camera_t`), including direct MMIO address binding using the `<<` operator
* **Explicitly Low-Level** Includes hex literals, binary literals,`addr_t`, casting, and voluntary inline LLVM IR through `--import-inline-ir`
* **Freestanding** Compiles directly to `aarch64-none-elf` with zero C runtime dependencies

## Build Instructions

### Prerequisites
* **C++20 compiler** (`clang++`, `msvc` or `g++`)
* **LLVM 23.1.7** (`brew install llvm`)
* **CMake + Ninja** (`brew install cmake ninja`)

### Optional
* **Emulation Software** QEMU + LLD (`brew install qemu lld`)

### Installation
```bash
cmake -B build -G Ninja
cmake --build build
sudo cp ./build/jcc /usr/local/bin/jcc
```

## Compiler Flags

### This section is AI generated, for informative purposes only. It is not recommended to use --module-path or --import-stdfn during the alpha release.

| Flag | Description |
| :--- | :--- |
| `-o <file>` | Specify output executable or ELF binary path |
| `--emit-ir` | Print generated LLVM IR to stdout |
| `--freestanding` | Compile without `jinx_runtime.c` or host standard library (`-ffreestanding -nostdlib`) |
| `--target <triple>` | Cross-compile to target triple (e.g. `aarch64-none-elf`) |
| `--linker-script <ld>` | Pass custom linker script to `lld` |
| `--import-stdfn` | Enable hosted `reserve<T>` file streaming intrinsics |
| `--import-inline-ir` | Enable `volatile llvm(...)` inline LLVM IR blocks |
| `--enable-contracts` | Emit runtime checks for `pre`, `static_assert`, and `post` contracts |
| `--module-path <dir>` | Add directory search path for `.jcm` modules |