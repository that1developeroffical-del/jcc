#include "../code_generator.hpp"

llvm::Value* CodeGenerator::GenerateFunction(FunctionNode* Node) {
    if (!Node->TypeParameters.empty()) {
        GenericFunctions[Node->Name] = Node;
        return nullptr;
    }
    llvm::Type* ReturnType{GetLLVMType(Node->ReturnType, 0, false)};
    std::vector<llvm::Type*> ParameterTypes{};
    std::vector<uint8_t> MutableNoCopyFlags{};
    for (auto& P : Node->Parameters) {
        auto* Parameter{dynamic_cast<ParameterNode*>(P.get())};
        std::string EffectiveType{Parameter->TypeName};
        if (CurrentTypeSubstitution.count(EffectiveType)) {
            EffectiveType = CurrentTypeSubstitution[EffectiveType];
        }
        if (NamedStructs.count(EffectiveType) && !Parameter->IsNoCopy) {
            throw std::runtime_error("parameter '" + Parameter->ParameterName + "' of class / struct type must be marked 'nocopy'");
        }
        MutableNoCopyFlags.push_back(static_cast<uint8_t>(Parameter->IsNoCopy && !Parameter->IsConst));
        if (Parameter->IsNoCopy && Parameter->ArrayBound == 0) {
            ParameterTypes.push_back(PointerType);
        } else {
            ParameterTypes.push_back(GetLLVMType(Parameter->TypeName, Parameter->ArrayBound, true));
        }
        MutableNoCopyParameters[Node->Name] = MutableNoCopyFlags;
    }
    llvm::FunctionType* SomeFunctionType{llvm::FunctionType::get(ReturnType, ParameterTypes, false)};
    llvm::Function* SomeFunction{llvm::Function::Create(SomeFunctionType, llvm::Function::ExternalLinkage, Node->Name, Module.get())};
    llvm::BasicBlock* SomeBasicBlock{llvm::BasicBlock::Create(Context, "entry", SomeFunction)};
    Builder.SetInsertPoint(SomeBasicBlock);
    ScopeStack.clear();
    PushScope();
    CurrentFields.clear();
    ArrayParameterTypes.clear();
    NoCopyParameterTypes.clear();
    std::vector<std::string> ConstParameters{};
    auto ArgumentIt{SomeFunction->arg_begin()};
    for (auto& P : Node->Parameters) {
        auto* Parameter{dynamic_cast<ParameterNode*>(P.get())};
        if (Parameter->IsConst) {
            ConstNames.insert(Parameter->ParameterName);
            ConstParameters.push_back(Parameter->ParameterName);
        }
        if (Parameter->ArrayBound > 0) {
            ArrayParameterTypes[Parameter->ParameterName] = GetLLVMType(Parameter->TypeName, Parameter->ArrayBound, false);
            ArgumentIt->setName(Parameter->ParameterName);
            llvm::AllocaInst* Alloca{Builder.CreateAlloca(PointerType, nullptr, Parameter->ParameterName)};
            Builder.CreateStore(&*ArgumentIt, Alloca);
            DeclareVariable(Parameter->ParameterName, Alloca);
        } else if (Parameter->IsNoCopy) {
            NoCopyParameterTypes[Parameter->ParameterName] = GetLLVMType(Parameter->TypeName, 0, false);
            ArgumentIt->setName(Parameter->ParameterName);
            llvm::AllocaInst* Alloca{Builder.CreateAlloca(PointerType, nullptr, Parameter->ParameterName)};
            Builder.CreateStore(&*ArgumentIt, Alloca);
            DeclareVariable(Parameter->ParameterName, Alloca);
        } else {
            ArgumentIt->setName(Parameter->ParameterName);
            llvm::AllocaInst* Alloca{Builder.CreateAlloca(GetLLVMType(Parameter->TypeName, Parameter->ArrayBound, true), nullptr, Parameter->ParameterName)};
            Builder.CreateStore(&*ArgumentIt, Alloca);
            DeclareVariable(Parameter->ParameterName, Alloca);
        }
        ArgumentIt++;
    }
    for (auto& Contract : Node->PreConditions) EmitContractCheck(Contract.get());
    for (auto& STMT : Node->Body) Generate(STMT.get());
    PopScope();
    for (const auto& ConstParameter : ConstParameters) ConstNames.erase(ConstParameter);
    for (auto& Contract : Node->PostConditions) EmitContractCheck(Contract.get());
    for (auto& BB : *SomeFunction) {
        if (!BB.hasTerminator()) {
            Builder.SetInsertPoint(&BB);
            if (ReturnType->isVoidTy()) Builder.CreateRetVoid();
            else Builder.CreateRet(llvm::ConstantInt::get(ReturnType, 0));
        }
    }
    llvm::verifyFunction(*SomeFunction);
    return SomeFunction;
}