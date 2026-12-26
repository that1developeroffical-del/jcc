#include "../code_generator.hpp"

llvm::Value* CodeGenerator::GenerateClass(ClassNode* Node) {
    if (!Node->TypeParameters.empty()) {
        GenericClasses[Node->Name] = Node;
        return nullptr;
    }
    std::vector<llvm::Type*> FieldTypes{};
    std::vector<std::string> FieldNames{};
    for (auto& F : Node->Fields) {
        size_t Bound{0};
        if (!F.Bound.empty()) {
           if (CurrentValueSubstitution.count(F.Bound)) Bound = static_cast<size_t>(CurrentValueSubstitution[F.Bound]);
           else Bound = std::stoull(F.Bound);
        }
        FieldTypes.push_back(GetLLVMType(F.Type, Bound, false));
        FieldNames.push_back(F.Name);
    }
    llvm::StructType* StructureType{llvm::StructType::create(Context, FieldTypes, Node->Name, Node->IsPacked)};
    NamedStructs[Node->Name] = StructureType;
    StructFieldNames[Node->Name] = FieldNames;
    PrivateFields[Node->Name].clear();
    for (size_t I{0}; I < Node->Fields.size(); I++) {
        if (Node->FieldVisibility[I]) PrivateFields[Node->Name].insert(Node->Fields[I].Name);
    }
    PrivateMethods[Node->Name].clear();
    for (auto& [MethodName, IsPrivate] : Node->MethodVisibility) {
        if (IsPrivate) PrivateMethods[Node->Name].insert(MethodName);
    }

    llvm::FunctionType* ConstructorType{llvm::FunctionType::get(VoidType, {PointerType}, false)};
    llvm::Function* Constructor{llvm::Function::Create(ConstructorType, llvm::Function::ExternalLinkage, Node->Name + "_ctor", Module.get())};
    Constructors[Node->Name] = Constructor;
    CurrentClass = Node->Name;
    llvm::BasicBlock* ConstructorBasicBlock{llvm::BasicBlock::Create(Context, "entry", Constructor)};
    Builder.SetInsertPoint(ConstructorBasicBlock);
    llvm::Value* This{Constructor->arg_begin()};
    This->setName("this");
    for (size_t I{0}; I < Node->Fields.size(); I++) {
        llvm::Value* FieldPointer{Builder.CreateStructGEP(StructureType, This, I, Node->Fields[I].Name + "_ptr")};
        CurrentFields[Node->Fields[I].Name] = {FieldPointer, FieldTypes[I]};
    }
    PushScope();
    for (auto& STMT : Node->Constructor->Body) Generate(STMT.get());
    PopScope();
    Builder.CreateRetVoid();

    llvm::FunctionType* DestructorType{llvm::FunctionType::get(VoidType, {PointerType}, false)};
    llvm::Function* Destructor{llvm::Function::Create(DestructorType, llvm::Function::ExternalLinkage, Node->Name + "_dtor", Module.get())};
    Destructors[Node->Name] = Destructor;
    llvm::BasicBlock* DestructorBasicBlock{llvm::BasicBlock::Create(Context, "entry", Destructor)};
    Builder.SetInsertPoint(DestructorBasicBlock);
    This = Destructor->arg_begin();
    for (size_t I{0}; I < Node->Fields.size(); I++) {
        llvm::Value* FieldPointer{Builder.CreateStructGEP(StructureType, This, I, Node->Fields[I].Name + "_ptr")};
        CurrentFields[Node->Fields[I].Name] = {FieldPointer, FieldTypes[I]};
    }
    PushScope();
    for (auto& STMT : Node->Destructor->Body) Generate(STMT.get());
    PopScope();
    Builder.CreateRetVoid();

    ScopeStack.clear();
    PushScope();
    for (auto& MethodPointer : Node->Methods) {
        FunctionNode* Method{MethodPointer.get()};
        std::vector<llvm::Type*> ParameterTypes{};
        ParameterTypes.push_back(PointerType);
        for (auto& P : Method->Parameters) {
            auto* Parameter{dynamic_cast<ParameterNode*>(P.get())};
            ParameterTypes.push_back(GetLLVMType(Parameter->TypeName, Parameter->ArrayBound, true));
        }
        llvm::Type* ReturnType{GetLLVMType(Method->ReturnType, 0, false)};
        llvm::FunctionType* FunctionType{llvm::FunctionType::get(ReturnType, ParameterTypes, false)};
        std::string FullName{Node->Name + "_" + Method->Name};
        llvm::Function* Function{llvm::Function::Create(FunctionType, llvm::Function::ExternalLinkage, FullName, Module.get())};
        Methods[Node->Name + "." + Method->Name] = Function;
        llvm::BasicBlock* BasicBlock{llvm::BasicBlock::Create(Context, "entry", Function)};
        Builder.SetInsertPoint(BasicBlock);
        auto ArgumentIt{Function->arg_begin()};
        This = &*ArgumentIt;
        This->setName("this");
        ArgumentIt++;
        CurrentFields.clear();
        ArrayParameterTypes.clear();
        for (size_t I{0}; I < Node->Fields.size(); I++) {
            llvm::Value* FieldPointer{Builder.CreateStructGEP(StructureType, This, I, Node->Fields[I].Name + "_ptr")};
            size_t Bound{0};
            if (!Node->Fields[I].Bound.empty()) {
                if (CurrentValueSubstitution.count(Node->Fields[I].Bound)) Bound = static_cast<size_t>(CurrentValueSubstitution[Node->Fields[I].Bound]);
                else Bound = std::stoull(Node->Fields[I].Bound);
            }
            llvm::Type* FieldType{GetLLVMType(Node->Fields[I].Type, Bound, false)};
            CurrentFields[Node->Fields[I].Name] = {FieldPointer, FieldType};
        }
        PushScope();
        for (auto& P : Method->Parameters) {
            auto* Parameter{dynamic_cast<ParameterNode*>(P.get())};
            if (Parameter->ArrayBound > 0) {
                ArrayParameterTypes[Parameter->ParameterName] = GetLLVMType(Parameter->TypeName, Parameter->ArrayBound, false);
            }
            ArgumentIt->setName(Parameter->ParameterName);
            llvm::AllocaInst* Alloca{Builder.CreateAlloca(GetLLVMType(Parameter->TypeName, Parameter->ArrayBound, true), nullptr, Parameter->ParameterName)};
            Builder.CreateStore(&*ArgumentIt, Alloca);
            DeclareVariable(Parameter->ParameterName, Alloca);
            ArgumentIt++;
        }
        for (auto& STMT : Method->Body) Generate(STMT.get());
        PopScope();
        if (!Builder.GetInsertBlock()->hasTerminator()) {
            if (ReturnType->isVoidTy()) Builder.CreateRetVoid();
            else Builder.CreateRet(llvm::ConstantInt::get(ReturnType, 0));
        }
        llvm::verifyFunction(*Function);
        CurrentFields.clear();
        ArrayParameterTypes.clear();
        ScopeStack.clear();
        PushScope();
    }
    return nullptr;
}