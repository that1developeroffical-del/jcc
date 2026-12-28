// code_generator.cpp
#include "code_generator.hpp"
#include <typeinfo>

llvm::AllocaInst* CodeGenerator::LookupVariable(const std::string& Name) {
    for (auto It{ScopeStack.rbegin()}; It != ScopeStack.rend(); ++It) {
        auto Found{It->find(Name)};
        if (Found != It->end()) return Found->second;
    }
    return nullptr;
}

void CodeGenerator::DeclareVariable(const std::string& Name, llvm::AllocaInst* Alloca) {
    if (ScopeStack.empty()) ScopeStack.emplace_back();
    ScopeStack.back()[Name] = Alloca;
}

void CodeGenerator::CollectVariables(ASTNode* Node, std::set<std::string>& Out) {
    if (auto* Variable{dynamic_cast<VariableNode*>(Node)}) {
        Out.insert(Variable->Name);
    } else if (auto* Binary{dynamic_cast<BinaryOperationNode*>(Node)}) {
        CollectVariables(Binary->Left.get(), Out);
        CollectVariables(Binary->Right.get(), Out);
    } else if (auto* Unary{dynamic_cast<UnaryOperationNode*>(Node)}) {
        CollectVariables(Unary->Operand.get(), Out);
    } else if (auto* Member{dynamic_cast<MemberAccessNode*>(Node)}) {
        CollectVariables(Member->Object.get(), Out);
    } else if (auto* Array{dynamic_cast<ArrayAccessNode*>(Node)}) {
        CollectVariables(Array->Object.get(), Out);
        CollectVariables(Array->Index.get(), Out);
    } else if (auto* Call{dynamic_cast<MethodCallNode*>(Node)}) {
        CollectVariables(Call->Object.get(), Out);
        for (auto& Argument : Call->Arguments) {
            CollectVariables(Argument.get(), Out);
        }
    } else if (auto* Call{dynamic_cast<CallNode*>(Node)}) {
        for (auto& Argument : Call->Arguments) {
            CollectVariables(Argument.get(), Out);
        }
    } else if (auto* Assign{dynamic_cast<AssignmentNode*>(Node)}) {
        CollectVariables(Assign->Target.get(), Out);
        CollectVariables(Assign->Value.get(), Out);
    } else if (auto* If{dynamic_cast<IfNode*>(Node)}) {
        CollectVariables(If->Condition.get(), Out);
        for (auto& STMT : If->ThenBody) CollectVariables(STMT.get(), Out);
        for (auto& STMT : If->ElseBody) CollectVariables(STMT.get(), Out);
    } else if (auto* While{dynamic_cast<WhileNode*>(Node)}) {
        CollectVariables(While->Condition.get(), Out);
        for (auto& STMT : While->Body) CollectVariables(STMT.get(), Out);
    } else if (auto* For{dynamic_cast<ForNode*>(Node)}) {
        if (For->InitialValue) CollectVariables(For->InitialValue.get(), Out);
        if (For->Condition) CollectVariables(For->Condition.get(), Out);
        if (For->Increment) CollectVariables(For->Increment.get(), Out);
        for (auto& STMT : For->Body) CollectVariables(STMT.get(), Out);
    } else if (auto* Block{dynamic_cast<BlockNode*>(Node)}) {
        for (auto& STMT : Block->Body) CollectVariables(STMT.get(), Out);
    } else if (auto* Stream{dynamic_cast<StreamNode*>(Node)}) {
        for (auto& STMT : Stream->Segments) CollectVariables(STMT.get(), Out);
    } else if (auto* Return{dynamic_cast<ReturnNode*>(Node)}) {
        if (Return->Value) CollectVariables(Return->Value.get(), Out);
    } else if (auto* Returnval{dynamic_cast<ReturnValNode*>(Node)}) {
        if (Returnval->Value) CollectVariables(Returnval->Value.get(), Out);
    }
}

std::string CodeGenerator::TypeNameFromLLVM(llvm::Type* Type) {
    if (Type->isIntegerTy(32)) return "int";
    if (Type->isIntegerTy(8)) return "char";
    if (Type->isIntegerTy(16)) return "int16_t";
    if (Type->isIntegerTy(64)) return "int64_t";
    if (Type->isFloatTy()) return "float";
    if (Type->isDoubleTy()) return "double";
    if (Type->isStructTy()) return Type->getStructName().str();
    if (Type->isPointerTy()) return "ptr";
    throw std::runtime_error("cannot infer type name from LLVM type");
}

llvm::Function* CodeGenerator::InstantiateGenericFunction(FunctionNode* Generic, const std::string& Mangled, const std::map<std::string, std::string>& Inferred) {
    llvm::BasicBlock* SavedBlock{Builder.GetInsertBlock()};
    llvm::BasicBlock::iterator SavedPoint{Builder.GetInsertPoint()};
    auto Saved{CurrentTypeSubstitution};
    for (auto& [TP, Concrete] : Inferred) {
        CurrentTypeSubstitution[TP] = Concrete;
    }
    std::vector<std::string> SavedParameters{Generic->TypeParameters};
    Generic->TypeParameters.clear();
    std::string OldName{Generic->Name};
    Generic->Name = Mangled;
    GenerateFunction(Generic);
    Generic->Name = OldName;
    Generic->TypeParameters = SavedParameters;
    CurrentTypeSubstitution = Saved;
    if (SavedBlock) Builder.SetInsertPoint(SavedBlock, SavedPoint);
    return Module->getFunction(Mangled);
}

void CodeGenerator::EmitContractCheck(ContractNode* Contract) {
    if (!ContractsEnabled) return;
    llvm::Value* Condition{Generate(Contract->Condition.get())};
    if (Condition->getType()->isIntegerTy(32)) {
        Condition = Builder.CreateICmpNE(Condition, llvm::ConstantInt::get(Condition->getType(), 0), "contractcond");
    }
    llvm::Function* TheFunction{Builder.GetInsertBlock()->getParent()};
    llvm::BasicBlock* PassBasicBlock{llvm::BasicBlock::Create(Context, "contract_pass", TheFunction)};
    llvm::BasicBlock* FailBasicBlock{llvm::BasicBlock::Create(Context, "contract_fail", TheFunction)};
    Builder.CreateCondBr(Condition, PassBasicBlock, FailBasicBlock);
    Builder.SetInsertPoint(FailBasicBlock);
    llvm::Function* PrintError{Module->getFunction("jinx_contract_fail")};
    if (!PrintError) {
        llvm::FunctionType* FunctionType{llvm::FunctionType::get(VoidType, {PointerType, Integer64Type}, false)};
        PrintError = llvm::Function::Create(FunctionType, llvm::Function::ExternalLinkage, "jinx_contract_fail", Module.get());
    }
    llvm::Value* MessagePointer{Builder.CreateGlobalString(Contract->Message)};
    llvm::Value* MessageLength{Builder.getInt64(Contract->Message.length())};
    Builder.CreateCall(PrintError, {MessagePointer, MessageLength});
    if (Contract->Action == "escape") {
        llvm::Function* AbortFunction{Module->getFunction("abort")};
        if (!AbortFunction) {
            llvm::FunctionType* AbortType{llvm::FunctionType::get(VoidType, false)};
            AbortFunction = llvm::Function::Create(AbortType, llvm::Function::ExternalLinkage, "abort", Module.get());
        }
        Builder.CreateCall(AbortFunction);
        Builder.CreateUnreachable();
    } else {
        llvm::Function* ActionFunction{Module->getFunction(Contract->Action)};
        if (!ActionFunction) throw std::runtime_error("unknown contract action: " + Contract->Action);
        Builder.CreateCall(ActionFunction);
        Builder.CreateBr(PassBasicBlock);
    }
    Builder.SetInsertPoint(PassBasicBlock);
}

llvm::Type* CodeGenerator::GetLLVMType(const std::string& TypeName, size_t ArrayBound, bool IsParameter) {
    std::string EffectiveName{TypeName};
    if (CurrentTypeSubstitution.count(EffectiveName)) {
        EffectiveName = CurrentTypeSubstitution[EffectiveName];
    }
    if (DefinedTypes.count(EffectiveName)) {
        return GetLLVMType(DefinedTypes[EffectiveName], ArrayBound, IsParameter);
    }
    if (NamedStructs.count(EffectiveName)) {
        llvm::Type* Base{NamedStructs[EffectiveName]};
        if (ArrayBound > 0) return IsParameter ? PointerType : llvm::ArrayType::get(Base, ArrayBound);
        return Base;
    }
    if (EffectiveName.rfind("reserve_", 0) == 0) {
        if (Freestanding) throw std::runtime_error("compiler extension --freestanding disables the use of reserve<T>\nnote: intrinsic container name is also reserved, use an alternative identifier for custom allocators");
        if (!ImportStdFn) throw std::runtime_error("reserve<T> requires compiler extension --import-stdfn");
        std::string ElementName{EffectiveName.substr(8)};
        llvm::Type* ElementType{GetLLVMType(ElementName, 0, false)};
        uint64_t ElementSize{Module->getDataLayout().getTypeAllocSize(ElementType)};
        uint64_t Count{16384 / ElementSize};
        llvm::Type* ChunkType{llvm::ArrayType::get(ElementType, Count)};
        llvm::StructType* ResolutionType{llvm::StructType::create(Context, {PointerType, Integer64Type, Integer64Type, ChunkType}, EffectiveName)};
        NamedStructs[EffectiveName] = ResolutionType;
        StructFieldNames[EffectiveName] = {"Handle", "Position", "Valid", "Chunk"};
        return ResolutionType;
    }
    if (EffectiveName.rfind("variant_", 0) == 0) {
        if (!ImportStdFn) throw std::runtime_error("variant <T, U> requires compiler extension --import-stdfn");
        if (NamedStructs.count(EffectiveName)) return NamedStructs[EffectiveName];
        auto& Arguments{GenericInstantiations[EffectiveName]};
        if (Arguments.size() < 2) throw std::runtime_error("variant expects at least two arguments");
        uint64_t MaxSize{0};
        llvm::Align MaxAlign(1);
        std::set<llvm::Type*> SeenTypes{};
        for (const auto& Argument : Arguments) {
            llvm::Type* Type{GetLLVMType(Argument, 0, false)};
            if (!SeenTypes.insert(Type).second) {
                throw std::runtime_error("variant cannot contain duplicate type '" + Argument + "'");
            }
            uint64_t Size{Module->getDataLayout().getTypeAllocSize(Type)};
            llvm::Align Align{Module->getDataLayout().getPrefTypeAlign(Type)};
            if (Size > MaxSize) MaxSize = Size;
            if (Align > MaxAlign) MaxAlign = Align;
        }
        llvm::Type* StorageElementType{llvm::Type::getIntNTy(Context, MaxAlign.value() * 8)};
        uint64_t ElementCount{(MaxSize + MaxAlign.value() - 1) / MaxAlign.value()};
        llvm::Type* Blob{llvm::ArrayType::get(StorageElementType, ElementCount)};
        llvm::StructType* VariantType{llvm::StructType::create(Context, {Blob, llvm::Type::getInt8Ty(Context)}, EffectiveName)};
        NamedStructs[EffectiveName] = VariantType;
        StructFieldNames[EffectiveName] = {"Storage", "Tag"};
        StructAlignments[EffectiveName] = MaxAlign.value();
        return VariantType;
    }
    if (EffectiveName == "thread") {
        if (NamedStructs.count("thread")) return NamedStructs["thread"];
        llvm::StructType* ThreadType{llvm::StructType::create(Context, {PointerType, Integer8Type}, "thread")};
        NamedStructs["thread"] = ThreadType;
        StructFieldNames["thread"] = {"Handle", "Active"};
        return ThreadType;
    } else if (EffectiveName == "monitor_t") {
        if (NamedStructs.count("monitor_t")) return NamedStructs["monitor_t"];
        llvm::Type* Int32{llvm::Type::getInt32Ty(Context)};
        llvm::StructType* Type{llvm::StructType::create(Context, {PointerType, Int32, Int32, Int32, Int32}, "monitor_t")};
        NamedStructs["monitor_t"] = Type;
        StructFieldNames["monitor_t"] = {"Base", "Width", "Height", "CursorX", "CursorY"};
        return Type;
    } else if (EffectiveName == "kb_t") {
        if (NamedStructs.count("kb_t")) return NamedStructs["kb_t"];
        llvm::StructType* Type{llvm::StructType::create(Context, {PointerType, Integer8Type, Integer8Type}, "kb_t")};
        NamedStructs["kb_t"] = Type;
        StructFieldNames["kb_t"] = {"Base", "Modifiers", "LastKey"};
        return Type;
    } else if (EffectiveName == "sport_t") {
        if (NamedStructs.count("sport_t")) return NamedStructs["sport_t"];
        llvm::Type* Int32{llvm::Type::getInt32Ty(Context)};
        llvm::StructType* Type{llvm::StructType::create(Context, {PointerType, Int32}, "sport_t")};
        NamedStructs["sport_t"] = Type;
        StructFieldNames["sport_t"] = {"Base", "BaudRate"};
        return Type;
    } else if (EffectiveName == "pstore_t") {
        if (NamedStructs.count("pstore_t")) return NamedStructs["pstore_t"];
        llvm::StructType* Type{llvm::StructType::create(Context, {PointerType, Integer64Type}, "pstore_t")};
        NamedStructs["pstore_t"] = Type;
        StructFieldNames["pstore_t"] = {"Base", "SizeBytes"};
        return Type;
    } else if (EffectiveName == "sstore_t") {
        if (NamedStructs.count("sstore_t")) return NamedStructs["sstore_t"];
        llvm::StructType* Type{llvm::StructType::create(Context, {PointerType, Integer64Type, llvm::Type::getInt32Ty(Context)}, "sstore_t")};
        NamedStructs["sstore_t"] = Type;
        StructFieldNames["sstore_t"] = {"Base", "SectorCount", "SectorSize"};
        return Type;
    } else if (EffectiveName == "spk_t") {
        if (NamedStructs.count("spk_t")) return NamedStructs["spk_t"];
        llvm::StructType* Type{llvm::StructType::create(Context, {PointerType, llvm::Type::getInt32Ty(Context), Integer8Type}, "spk_t")};
        NamedStructs["spk_t"] = Type;
        StructFieldNames["spk_t"] = {"Base", "SampleRate", "Channels"};
        return Type;
    } else if (EffectiveName == "mouse_t") {
        if (NamedStructs.count("mouse_t")) return NamedStructs["mouse_t"];
        llvm::Type* Int32{llvm::Type::getInt32Ty(Context)};
        llvm::StructType* Type{llvm::StructType::create(Context, {PointerType, Int32, Int32, Integer8Type}, "mouse_t")};
        NamedStructs["mouse_t"] = Type;
        StructFieldNames["mouse_t"] = {"Base", "X", "Y", "Buttons"};
        return Type;
    } else if (EffectiveName == "nic_t") {
        if (NamedStructs.count("nic_t")) return NamedStructs["nic_t"];
        llvm::StructType* Type{llvm::StructType::create(Context, {PointerType, Integer64Type, Integer8Type}, "nic_t")};
        NamedStructs["nic_t"] = Type;
        StructFieldNames["nic_t"] = {"Base", "MACAddr", "LinkUp"};
        return Type;
    } else if (EffectiveName == "pport_t") {
        if (NamedStructs.count("pport_t")) return NamedStructs["pport_t"];
        llvm::StructType* Type{llvm::StructType::create(Context, {PointerType, llvm::Type::getInt32Ty(Context)}, "pport_t")};
        NamedStructs["pport_t"] = Type;
        StructFieldNames["pport_t"] = {"Base", "WidthBits"};
        return Type;
    } else if (EffectiveName == "mic_t") {
        if (NamedStructs.count("mic_t")) return NamedStructs["mic_t"];
        llvm::StructType* Type{llvm::StructType::create(Context, {PointerType, llvm::Type::getInt32Ty(Context)}, "mic_t")};
        NamedStructs["mic_t"] = Type;
        StructFieldNames["mic_t"] = {"Base", "SampleRate"};
        return Type;
    } else if (EffectiveName == "camera_t") {
        if (NamedStructs.count("camera_t")) return NamedStructs["camera_t"];
        llvm::Type* Int32{llvm::Type::getInt32Ty(Context)};
        llvm::StructType* Type{llvm::StructType::create(Context, {PointerType, Int32, Int32}, "camera_t")};
        NamedStructs["camera_t"] = Type;
        StructFieldNames["camera_t"] = {"Base", "Width", "Height"};
        return Type;
    }
    llvm::BasicBlock* SavedBlock{Builder.GetInsertBlock()};
    llvm::BasicBlock::iterator SavedPoint{Builder.GetInsertPoint()};
    if (auto* Instance{TryInstantiateGeneric(EffectiveName)}) {
        if (SavedBlock) {
            Builder.SetInsertPoint(SavedBlock, SavedPoint);
        }
        if (ArrayBound > 0) return IsParameter ? PointerType : llvm::ArrayType::get(Instance, ArrayBound);
        return Instance;
    }
    if (SavedBlock) {
        Builder.SetInsertPoint(SavedBlock, SavedPoint);
    }
    llvm::Type* BaseType{};
    if (EffectiveName == "void") BaseType = llvm::Type::getVoidTy(Context);
    else if (EffectiveName == "int" || EffectiveName == "id_t" || EffectiveName == "int32_t") BaseType = llvm::Type::getInt32Ty(Context);
    else if (EffectiveName == "char" || EffectiveName == "int8_t") BaseType = llvm::Type::getInt8Ty(Context);
    else if (EffectiveName == "int16_t") BaseType = llvm::Type::getInt16Ty(Context);
    else if (EffectiveName == "int64_t") BaseType = llvm::Type::getInt64Ty(Context);
    else if (EffectiveName == "uint8_t") BaseType = llvm::Type::getInt8Ty(Context);
    else if (EffectiveName == "uint16_t") BaseType = llvm::Type::getInt16Ty(Context);
    else if (EffectiveName == "uint32_t") BaseType = llvm::Type::getInt32Ty(Context);
    else if (EffectiveName == "uint64_t") BaseType = llvm::Type::getInt64Ty(Context);
    else if (EffectiveName == "float") BaseType = llvm::Type::getFloatTy(Context);
    else if (EffectiveName == "double") BaseType = llvm::Type::getDoubleTy(Context);
    else if (EffectiveName == "addr_t") BaseType = llvm::Type::getInt64Ty(Context);
    else if (EffectiveName == "ostream" || EffectiveName == "istream") BaseType = PointerType;
    else throw std::runtime_error("unknown type: " + EffectiveName);
    if (ArrayBound > 0) {
        if (IsParameter) return PointerType;
        return llvm::ArrayType::get(BaseType, ArrayBound);
    }
    return BaseType;
}

llvm::Value* CodeGenerator::GenerateTyped(ASTNode* Node, llvm::Type* Expected) {
    if (dynamic_cast<NullNode*>(Node)) {
        return llvm::Constant::getNullValue(Expected);
    }
    llvm::Value* Value{Generate(Node)};
    if (Value->getType() != Expected) {
        std::string GotString{}, ExpectedString{};
        llvm::raw_string_ostream GotOS(GotString), ExpectedOS(ExpectedString);
        Value->getType()->print(GotOS);
        Expected->print(ExpectedOS);
        if (Value->getType()->isIntegerTy() && Expected->isIntegerTy()) {
            throw std::runtime_error("integer size of initialiser does not match expected type");
        }
        std::string Extra{};
        if (auto* Binary{dynamic_cast<BinaryOperationNode*>(Node)}) Extra = " op='" + Binary->Operation + "'";
        throw std::runtime_error("initialiser type (" + GotOS.str() + ") does not match expected type (" + ExpectedOS.str() + ") for node: " + typeid(*Node).name() + Extra);
    }
    return Value;
}

llvm::Value* CodeGenerator::Generate(ASTNode* Node) {
    if (auto* N{dynamic_cast<NullNode*>(Node)}) return GenerateNull(N);
    if (auto* N{dynamic_cast<NumberNode*>(Node)}) return GenerateNumber(N);
    if (auto* N{dynamic_cast<CharacterNode*>(Node)}) return GenerateCharacter(N);
    if (auto* N{dynamic_cast<StringNode*>(Node)}) return GenerateString(N);
    if (auto* N{dynamic_cast<SizeCastNode*>(Node)}) return GenerateSizeCast(N);
    if (auto* N{dynamic_cast<BitCastNode*>(Node)}) return GenerateBitCast(N);
    if (auto* N{dynamic_cast<AddrCastNode*>(Node)}) return GenerateAddrCast(N);
    if (auto* N{dynamic_cast<IdTNode*>(Node)}) return GenerateIdT(N);
    if (auto* N{dynamic_cast<DefineNode*>(Node)}) return GenerateDefine(N);
    if (auto* N{dynamic_cast<VariableNode*>(Node)}) return GenerateVariable(N);
    if (auto* N{dynamic_cast<BinaryOperationNode*>(Node)}) return GenerateBinaryOperation(N);
    if (auto* N{dynamic_cast<UnaryOperationNode*>(Node)}) return GenerateUnaryOperation(N);
    if (auto* N{dynamic_cast<ConstDeclarationNode*>(Node)}) return GenerateConstDeclaration(N);
    if (auto* N{dynamic_cast<VariableDeclarationNode*>(Node)}) return GenerateVariableDeclaration(N);
    if (auto* N{dynamic_cast<ArrayAccessNode*>(Node)}) return GenerateArrayAccess(N);
    if (auto* N{dynamic_cast<AssignmentNode*>(Node)}) return GenerateAssignment(N);
    if (auto* N{dynamic_cast<DeleteNode*>(Node)}) return GenerateDelete(N);
    if (auto* N{dynamic_cast<ContractNode*>(Node)}) return GenerateContract(N);
    if (auto* N{dynamic_cast<IfNode*>(Node)}) return GenerateIf(N);
    if (auto* N{dynamic_cast<ForNode*>(Node)}) return GenerateFor(N);
    if (auto* N{dynamic_cast<WhileNode*>(Node)}) return GenerateWhile(N);
    if (auto* N{dynamic_cast<BreakNode*>(Node)}) return GenerateBreak(N);
    if (auto* N{dynamic_cast<SwitchNode*>(Node)}) return GenerateSwitch(N);
    if (auto* N{dynamic_cast<ReturnNode*>(Node)}) return GenerateReturn(N);
    if (auto* N{dynamic_cast<ReturnValNode*>(Node)}) return GenerateReturnVal(N);
    if (auto* N{dynamic_cast<FunctionNode*>(Node)}) return GenerateFunction(N);
    if (auto* N{dynamic_cast<CallNode*>(Node)}) return GenerateCall(N);
    if (auto* N{dynamic_cast<StructNode*>(Node)}) return GenerateStruct(N);
    if (auto* N{dynamic_cast<ClassNode*>(Node)}) return GenerateClass(N);
    if (auto* N{dynamic_cast<ClassInstantiationNode*>(Node)}) return GenerateClassInstantiation(N);
    if (auto* N{dynamic_cast<MemberAccessNode*>(Node)}) return GenerateMemberAccess(N);
    if (auto* N{dynamic_cast<MethodCallNode*>(Node)}) return GenerateMethodCall(N);
    if (auto* N{dynamic_cast<VolatileLLVMNode*>(Node)}) return GenerateVolatileLLVM(N);
    if (auto* N{dynamic_cast<StreamNode*>(Node)}) return GenerateStream(N);
    if (auto* N{dynamic_cast<BlockNode*>(Node)}) return GenerateBlock(N);
    if (auto* N{dynamic_cast<NamespaceNode*>(Node)}) return GenerateNamespace(N);
    if (auto* N{dynamic_cast<QualifiedNameNode*>(Node)}) return GenerateQualifiedName(N);
    if (auto* N{dynamic_cast<ThreadBlockNode*>(Node)}) return GenerateThreadBlock(N);
    if (auto* N{dynamic_cast<SpawnNode*>(Node)}) return GenerateSpawn(N);
    if (auto* N{dynamic_cast<EscapeNode*>(Node)}) return GenerateEscape(N);

    throw std::runtime_error("unknown AST node");
}

void CodeGenerator::PrintIR() {
    Module->print(llvm::outs(), nullptr);
}

void CodeGenerator::PrintIR(std::ostream& Out) {
    std::string IRString{};
    llvm::raw_string_ostream OutputStream(IRString);
    Module->print(OutputStream, nullptr);
    Out << IRString;
}

bool CodeGenerator::Verify() {
    return !llvm::verifyModule(*Module, &llvm::errs());
}