#include "../code_generator.hpp"

void CodeGenerator::DeclareStdFn() {
    if (Freestanding) return;
    if (Module->getFunction("jinx_reserve_open")) return;
    llvm::FunctionType* OpenType{llvm::FunctionType::get(PointerType, {PointerType, Integer64Type}, false)};
    llvm::Function::Create(OpenType, llvm::Function::ExternalLinkage, "jinx_reserve_open", Module.get());
    llvm::FunctionType* RefillType{llvm::FunctionType::get(Integer64Type, {PointerType, PointerType, Integer64Type}, false)};
    llvm::Function::Create(RefillType, llvm::Function::ExternalLinkage, "jinx_reserve_refill", Module.get());
    llvm::FunctionType* CloseType{llvm::FunctionType::get(VoidType, {PointerType}, false)};
    llvm::Function::Create(CloseType, llvm::Function::ExternalLinkage, "jinx_reserve_close", Module.get());
}