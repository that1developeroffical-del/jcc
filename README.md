# JinX C (https://github.com/that1developeroffical-del/jxcc)

**JinX C** is a systems programming language built for deterministic memory management and zero overhead abstractions. Programmers can directly manipulate the hardware. There is no garbage collection, hidden allocations, or runtime bloat.

## Main Features
* **Lifecycle Guarantees** Explicit stack allocation using `new` and deterministic destruction via `delete`; accessing a deleted variable is caught at compile-time
* **No Pointers, Just References** Passing large structures and containers by reference without creating hidden copies or pointer aliasing bugs, enforced by using `nocopy` in function parameters
* **Contracts** Inline contract verification evaluated at compile-time for `pre()`, `contract_assert()`, and `post()`, with configurable failure actions such as 'escape' or alternative function calls
* **Standard Function Containers**
    * `variant<T, ...>`: tagged union with automatic 8-byte alignment and deterministic destructor cleanup
    * `reserve<T>`: chunked, pass-by-reference file/stream reader
* **Threading** Stack-allocated thread contexts with built-in atomic state synchronisation
* **Hardware** Types allow abstractions of hardware (`monitor_t`, `kb_t`, `sport_t`, `pport_t`, `pstore_t`, `sstore_t`, `spk_t`, `mouse_t`, `nic_t`, `mic_t`, `camera_t`), including direct MMIO address binding using the `<<` operator
* **Explicitly Low-Level** Includes hex literals, binary literals,`addr_t`, casting, and voluntary inline LLVM IR through `--import-inline-ir`
* **Freestanding** Compiles directly to `aarch64-none-elf` with zero C runtime dependencies

## Example Code
```c
void Increment(nocopy int Counter) {
   Counter = Counter + 1; // nocopy means pass by reference
}

int main() {
   new int Values[3] <- {10, 20, 30}; // initialise using '<-'
   new int Index <- 0; // arrays start at zero
   
   if (Index < 3 && Values[Index] == 10) {
      Increment(Index); // increments Index
   }

   // always remember to delete your variables
   // the line below deletes Values and Index in a "logical" order
   returnval Values[Index]; // this is a simultaneous return and delete operation
}
```

## Build Instructions

### Prerequisites
* **ARM64 CPU**
* **C++20 compiler** (`clang++`, `msvc` or `g++`)
* **LLVM 23.1.7** (`brew install llvm`)
* **CMake + Ninja** (`brew install cmake ninja`)

### Optional
* **Emulation Software** QEMU + LLD (`brew install qemu lld`)

### Installation
```bash
cmake -B build -G Ninja
cmake --build build
sudo cp ./build/jxcc /usr/local/bin/jxcc
```

## Compiler Flags

### This section is AI-generated, for informative purposes only. It is not recommended to include the experimental compiler extensions --module-path or --import-stdfn during the alpha release. Use existing stable features such as modules and compile-time generics to avoid problems.

| Flag | Description |
| :--- | :--- |
| `-o <file>` | Specify output executable or ELF binary path |
| `--emit-ir` | Print generated LLVM IR to stdout |
| `--freestanding` | Compile without `jinx_runtime.c` or host standard library (`-ffreestanding -nostdlib`) |
| `--target <triple>` | Cross-compile to target triple (e.g. `aarch64-none-elf`) |
| `--linker-script <ld>` | Pass custom linker script to `lld` |
| `--boot <file>` | Link boot assembly/object file in freestanding mode |
| `--import-stdfn` | Enable hosted `reserve<T>` file streaming intrinsics |
| `--import-inline-ir` | Enable `volatile llvm(...)` inline LLVM IR blocks |
| `--enable-contracts` | Emit runtime checks for `pre`, `contract_assert`, and `post` contracts |
| `--module-path <dir>` | Add directory search path for `.jcm` modules |
| `--version` | Print compiler version (`jc2y v0.5.3.1 alpha`) |
# that1developeroffical-del
