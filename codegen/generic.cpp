#include "../code_generator.hpp"

llvm::Type* CodeGenerator::TryInstantiateGeneric(const std::string& TypeName) {
    if (!GenericInstantiations.count(TypeName)) return nullptr;
    const std::vector<std::string>& TypeArguments{GenericInstantiations.at(TypeName)};
    const std::string& GenericName{GenericBaseNames.at(TypeName)};
    if (Instantiating.count(TypeName)) return nullptr;
    Instantiating.insert(TypeName);

    auto StructIt{GenericStructs.find(GenericName)};
    if (StructIt != GenericStructs.end()) {
        StructNode* Generic{StructIt->second};
        if (Generic->TypeParameters.size() + Generic->ValueParameters.size() != TypeArguments.size()) {
            Instantiating.erase(TypeName);
            throw std::runtime_error("generic " + GenericName + " expects " + std::to_string(Generic->TypeParameters.size() + Generic->ValueParameters.size()) + " arguments, got " + std::to_string(TypeArguments.size()));
        }
        auto SavedSubstitution{CurrentTypeSubstitution};
        auto SavedValueSubstuition{CurrentValueSubstitution};
        for (size_t I{0}; I < Generic->TypeParameters.size(); I++) {
            CurrentTypeSubstitution[Generic->TypeParameters[I]] = TypeArguments[I];
        }
        for (size_t I{0}; I < Generic->ValueParameters.size(); I++) {
            size_t ArgumentIndex{Generic->TypeParameters.size() + I};
            if (ArgumentIndex >= TypeArguments.size()) {
                throw std::runtime_error("generic" + GenericName + " expects more arguments");
            }
            CurrentValueSubstitution[Generic->ValueParameters[I].second] = std::stoll(TypeArguments[ArgumentIndex]);
        }
        std::vector<llvm::Type*> FieldTypes{};
        std::vector<std::string> FieldNames{};
        for (auto& F : Generic->Fields) {
            size_t Bound{0};
            if (!F.Bound.empty()) {
                if (CurrentValueSubstitution.count(F.Bound)) {
                    Bound = static_cast<size_t>(CurrentValueSubstitution[F.Bound]);
                } else {
                    Bound = std::stoull(F.Bound);
                }
            }
            FieldTypes.push_back(GetLLVMType(F.Type, Bound, false));
            FieldNames.push_back(F.Name);
        }
        llvm::StructType* Concrete{llvm::StructType::create(Context, FieldTypes, TypeName, Generic->IsPacked)};
        NamedStructs[TypeName] = Concrete;
        StructFieldNames[TypeName] = FieldNames;
        StructAlignments[TypeName] = Generic->Alignment;
        Instantiating.erase(TypeName);
        CurrentTypeSubstitution = SavedSubstitution;
        CurrentValueSubstitution = SavedValueSubstuition;
        return Concrete;
    }

    auto ClassIt{GenericClasses.find(GenericName)};
    if (ClassIt != GenericClasses.end()) {
        ClassNode* Generic{ClassIt->second};
        if (Generic->TypeParameters.size() + Generic->ValueParameters.size() != TypeArguments.size()) {
            Instantiating.erase(TypeName);
            throw std::runtime_error("generic " + GenericName + " expects " + std::to_string(Generic->TypeParameters.size() + Generic->ValueParameters.size()) + " arguments, got " + std::to_string(TypeArguments.size()));
        }
        auto SavedSubstitution{CurrentTypeSubstitution};
        auto SavedValueSubstuition{CurrentValueSubstitution};
        auto SavedScopes{ScopeStack};
        for (size_t I{0}; I < Generic->TypeParameters.size(); I++) {
            CurrentTypeSubstitution[Generic->TypeParameters[I]] = TypeArguments[I];
        }
        for (size_t I{0}; I < Generic->ValueParameters.size(); I++) {
            size_t ArgumentIndex{Generic->TypeParameters.size() + I};
            if (ArgumentIndex >= TypeArguments.size()) {
                throw std::runtime_error("generic" + GenericName + " expects more arguments");
            }
            CurrentValueSubstitution[Generic->ValueParameters[I].second] = std::stoll(TypeArguments[ArgumentIndex]);
        }
        std::vector<llvm::Type*> FieldTypes{};
        std::vector<std::string> FieldNames{};
        for (auto& F : Generic->Fields) {
            size_t Bound{0};
            if (!F.Bound.empty()) {
                if (CurrentValueSubstitution.count(F.Bound)) {
                    Bound = static_cast<size_t>(CurrentValueSubstitution[F.Bound]);
                } else {
                    Bound = std::stoull(F.Bound);
                }   
            }
            FieldTypes.push_back(GetLLVMType(F.Type, Bound, false));
            FieldNames.push_back(F.Name);
        }
        llvm::StructType* Concrete{llvm::StructType::create(Context, FieldTypes, TypeName, Generic->IsPacked)};
        NamedStructs[TypeName] = Concrete;
        StructFieldNames[TypeName] = FieldNames;
        StructAlignments[TypeName] = Generic->Alignment;

        llvm::FunctionType* ConstructorType{llvm::FunctionType::get(VoidType, {PointerType}, false)};
        llvm::Function* Constructor{llvm::Function::Create(ConstructorType, llvm::Function::ExternalLinkage, TypeName + "_ctor", Module.get())};
        Constructors[TypeName] = Constructor;
        llvm::BasicBlock* ConstructorBasicBlock{llvm::BasicBlock::Create(Context, "entry", Constructor)};
        Builder.SetInsertPoint(ConstructorBasicBlock);
        llvm::Value* This{Constructor->arg_begin()};
        This->setName("this");
        CurrentClass = TypeName;
        for (size_t I{0}; I < FieldNames.size(); I++) {
            llvm::Value* FieldPointer{Builder.CreateStructGEP(Concrete, This, I, FieldNames[I] + "_ptr")};
            CurrentFields[FieldNames[I]] = {FieldPointer, FieldTypes[I]};
        }
        PushScope();
        for (auto& STMT : Generic->Constructor->Body) Generate(STMT.get());
        PopScope();
        Builder.CreateRetVoid();
        CurrentClass = "";

        llvm::FunctionType* DestructorType{llvm::FunctionType::get(VoidType, {PointerType}, false)};
        llvm::Function* Destructor{llvm::Function::Create(DestructorType, llvm::Function::ExternalLinkage, TypeName + "_dtor", Module.get())};
        Destructors[TypeName] = Destructor;
        llvm::BasicBlock* DestructorBasicBlock{llvm::BasicBlock::Create(Context, "entry", Destructor)};
        Builder.SetInsertPoint(DestructorBasicBlock);
        This = Destructor->arg_begin();
        for (size_t I{0}; I < FieldNames.size(); I++) {
            llvm::Value* FieldPointer{Builder.CreateStructGEP(Concrete, This, I, FieldNames[I] + "_ptr")};
            CurrentFields[FieldNames[I]] = {FieldPointer, FieldTypes[I]};
        }
        PushScope();
        for (auto& STMT : Generic->Destructor->Body) Generate(STMT.get());
        PopScope();
        Builder.CreateRetVoid();
        CurrentFields.clear();
        ArrayParameterTypes.clear();

        for (auto& MethodPointer : Generic->Methods) {
            FunctionNode* Method{MethodPointer.get()};
            for (size_t I{0}; I < Generic->TypeParameters.size(); I++) {
                CurrentTypeSubstitution[Generic->TypeParameters[I]] = TypeArguments[I];
            }
            std::vector<llvm::Type*> ParameterTypes{};
            ParameterTypes.push_back(PointerType);
            for (auto& P : Method->Parameters) {
                auto* Parameter{dynamic_cast<ParameterNode*>(P.get())};
                if (Parameter->ArrayBound > 0) {
                    ArrayParameterTypes[Parameter->ParameterName] = GetLLVMType(Parameter->TypeName, Parameter->ArrayBound, false);
                }
                ParameterTypes.push_back(GetLLVMType(Parameter->TypeName, Parameter->ArrayBound, true));
            }
            llvm::Type* ReturnLLVM{GetLLVMType(Method->ReturnType, 0, false)};
            llvm::FunctionType* FunctionType{llvm::FunctionType::get(ReturnLLVM, ParameterTypes, false)};
            std::string MethodFullName{TypeName + "_" + Method->Name};
            llvm::Function* Function{llvm::Function::Create(FunctionType, llvm::Function::ExternalLinkage, MethodFullName, Module.get())};
            Methods[TypeName + "." + Method->Name] = Function;
            llvm::BasicBlock* MethodBasicBlock{llvm::BasicBlock::Create(Context, "entry", Function)};
            Builder.SetInsertPoint(MethodBasicBlock);
            auto ArgumentIt{Function->arg_begin()};
            This = &*ArgumentIt;
            This->setName("this");
            ArgumentIt++;
            CurrentClass = TypeName;
            for (size_t I{0}; I < FieldNames.size(); I++) {
                llvm::Value* FieldPointer{Builder.CreateStructGEP(Concrete, This, I, FieldNames[I] + "_ptr")};
                CurrentFields[FieldNames[I]] = {FieldPointer, FieldTypes[I]};
            }
            PushScope();
            for (auto& P : Method->Parameters) {
                auto* Parameter{dynamic_cast<ParameterNode*>(P.get())};
                ArgumentIt->setName(Parameter->ParameterName);
                llvm::AllocaInst* Alloca{Builder.CreateAlloca(GetLLVMType(Parameter->TypeName, Parameter->ArrayBound, true), nullptr, Parameter->ParameterName)};
                Builder.CreateStore(&*ArgumentIt, Alloca);
                DeclareVariable(Parameter->ParameterName, Alloca);
                ArgumentIt++;
            }
            for (auto& STMT : Method->Body) Generate(STMT.get());
            PopScope();
            if (!Builder.GetInsertBlock()->hasTerminator()) {
                if (ReturnLLVM->isVoidTy()) Builder.CreateRetVoid();
                else Builder.CreateRet(llvm::ConstantInt::get(ReturnLLVM, 0));
            }
            CurrentClass = "";
            CurrentFields.clear();
            ArrayParameterTypes.clear();
            ScopeStack.clear();
            PushScope();
        }

        ScopeStack = SavedScopes;
        CurrentTypeSubstitution = SavedSubstitution;
        CurrentValueSubstitution = SavedValueSubstuition;
        Instantiating.erase(TypeName);
        return Concrete;
    }

    Instantiating.erase(TypeName);
    return nullptr;
}