#include "../code_generator.hpp"

llvm::Value* CodeGenerator::GenerateNull(NullNode* Node) {
    return llvm::ConstantInt::get(llvm::Type::getInt8Ty(Context), 0);
}

llvm::Value* CodeGenerator::GenerateNumber(NumberNode* Node) {
    if (Node->BitWidth > 0) {
        return llvm::ConstantInt::get(llvm::Type::getIntNTy(Context, Node->BitWidth), Node->IntegerValue);
    }
    return llvm::ConstantInt::get(GetLLVMType("int32_t", 0, false), Node->Value);
}

llvm::Value* CodeGenerator::GenerateCharacter(CharacterNode* Node) {
    return llvm::ConstantInt::get(llvm::Type::getInt8Ty(Context), (uint8_t)Node->Value);
}

llvm::Value* CodeGenerator::GenerateString(StringNode* Node) {
    llvm::Constant* StringConstant{llvm::ConstantDataArray::getString(Context, Node->Value, true)};
    auto* GlobalString{new llvm::GlobalVariable(*Module, StringConstant->getType(), true, llvm::GlobalValue::PrivateLinkage, StringConstant, ".str")};
    llvm::Value* DataPointer{Builder.CreateGEP(StringConstant->getType(), GlobalString, {Builder.getInt32(0), Builder.getInt32(0)}, "strptr")};
    llvm::Value* Length{Builder.getInt64(Node->Value.length())};
    llvm::Value* StringStructure{llvm::UndefValue::get(llvm::StructType::get(Context, {PointerType, Integer64Type}))};
    StringStructure = Builder.CreateInsertValue(StringStructure, DataPointer, 0);
    StringStructure = Builder.CreateInsertValue(StringStructure, Length, 1);
    return StringStructure;
}

llvm::Value* CodeGenerator::GenerateSizeCast(SizeCastNode* Node) {
    llvm::Value* Value{Generate(Node->Value.get())};
    llvm::Type* TargetType{GetLLVMType(Node->TargetType, 0, false)};
    if (Value->getType() == TargetType) return Value;
    if (Value->getType()->isIntegerTy() && TargetType->isIntegerTy()) {
        unsigned int SourceBits{Value->getType()->getIntegerBitWidth()};
        unsigned int DestinationBits{TargetType->getIntegerBitWidth()};
        if (DestinationBits > SourceBits) return Builder.CreateZExt(Value, TargetType, "zext");
        if (DestinationBits < SourceBits) return Builder.CreateTrunc(Value, TargetType, "trunc");
    }
    throw std::runtime_error("size_cast: unsupported conversion");
}

llvm::Value* CodeGenerator::GenerateBitCast(BitCastNode* Node) {
    llvm::Value* Source{Generate(Node->Expression.get())};
    llvm::Type* DestinationType{GetLLVMType(Node->TargetType, 0, false)};
    uint64_t SourceBits{Module->getDataLayout().getTypeSizeInBits(Source->getType())};
    uint64_t DestinationBits{Module->getDataLayout().getTypeSizeInBits(DestinationType)};
    if (SourceBits != DestinationBits) {
        throw std::runtime_error("bit_cast: unsupported conversion\nnote: bit width of source and destination types must be identical\nspecial comment: addr_t is the general term for an integer pointer");
    }
    if (Source->getType() == DestinationType) return Source;
    return Builder.CreateBitCast(Source, DestinationType, "bitcast");
}

llvm::Value* CodeGenerator::GenerateAddrCast(AddrCastNode* Node) {
    llvm::Value* Source{Generate(Node->Expression.get())};
    llvm::Type* DestinationType{GetLLVMType(Node->TargetType, 0, false)};
    if (Source->getType()->isIntegerTy(64) && DestinationType->isPointerTy()) {
        return Builder.CreateIntToPtr(Source, DestinationType, "addrtoptr");
    }
    if (Source->getType()->isPointerTy() && DestinationType->isIntegerTy(64)) {
        return Builder.CreatePtrToInt(Source, DestinationType, "ptrtoaddr");
    }
    if (Source->getType()->isIntegerTy() && DestinationType->isIntegerTy(64)) {
        return Builder.CreateZExtOrTrunc(Source, DestinationType, "toaddr");
    }
    if (Source->getType()->isIntegerTy(64) && DestinationType->isIntegerTy()) {
        return Builder.CreateTrunc(Source, DestinationType, "fromaddr");
    }
    throw std::runtime_error("addr_t: unsupported conversion\nnote: permitted for exclusive use between integers and integer pointers");
}

llvm::Value* CodeGenerator::GenerateIdT(IdTNode* Node) {
    if (dynamic_cast<NullNode*>(Node->Value.get())) {
        throw std::runtime_error("nil cannot initialise an id_t constant '" + Node->Name + "'");
    }
    llvm::Value* Value{Generate(Node->Value.get())};
    auto* Constant{llvm::dyn_cast<llvm::Constant>(Value)};
    if (!Constant) throw std::runtime_error("id_t value must be a compile-time constant");
    NamedConstants[Node->Name] = Constant;
    return nullptr;
}

llvm::Value* CodeGenerator::GenerateDefine(DefineNode* Node) {
    if (!NamedConstants.count(Node->IdTName)) {
        throw std::runtime_error("define: unknown id_t '" + Node->IdTName + "'");
    }
    llvm::Constant* Value{NamedConstants[Node->IdTName]};
    llvm::Type* Type{Value->getType()};
    if (Type->isIntegerTy(8)) DefinedTypes[Node->NewTypeName] = "uint8_t";
    else if (Type->isIntegerTy(16)) DefinedTypes[Node->NewTypeName] = "uint16_t";
    else if (Type->isIntegerTy(32)) DefinedTypes[Node->NewTypeName] = "uint32_t";
    else if (Type->isIntegerTy(64)) DefinedTypes[Node->NewTypeName] = "uint64_t";
    else throw std::runtime_error("define: unsupported underlying type");
    return nullptr;
}

llvm::Value* CodeGenerator::GenerateVariable(VariableNode* Node) {
    if (CurrentValueSubstitution.count(Node->Name)) {
        return llvm::ConstantInt::get(llvm::Type::getInt32Ty(Context), CurrentValueSubstitution[Node->Name]);
    }
    if (NamedConstants.count(Node->Name)) return NamedConstants[Node->Name];
    if (CurrentFields.count(Node->Name)) {
        auto [FieldPointer, FieldType]{CurrentFields[Node->Name]};
        return Builder.CreateLoad(FieldType, FieldPointer, Node->Name);
    }
    if (ImportedSymbols.count(Node->Name)) {
        std::string Mangled{ImportedSymbols[Node->Name]};
        if (NamedConstants.count(Mangled)) return NamedConstants[Mangled];
        if (auto* Alloca{LookupVariable(Mangled)}) {
            return Builder.CreateLoad(Alloca->getAllocatedType(), Alloca, Mangled);
        }
        throw std::runtime_error("unknown imported variable: " + Mangled);
    }
    if (CapturedThreadVariables.count(Node->Name)) {
        llvm::Value* Pointer{CapturedThreadVariables[Node->Name]};
        llvm::AllocaInst* OriginalAlloca{LookupVariable(Node->Name)};
        return Builder.CreateLoad(OriginalAlloca->getAllocatedType(), Pointer, Node->Name);
    }
    auto* Alloca{LookupVariable(Node->Name)};
    if (!Alloca) throw std::runtime_error("unknown variable: " + Node->Name);
    if (Alloca->getAllocatedType()->isStructTy() && Alloca->getAllocatedType()->getStructName() == "thread") {
        llvm::StructType* ThreadType{llvm::cast<llvm::StructType>(Alloca->getAllocatedType())};
        llvm::Value* HandlePointer{Builder.CreateStructGEP(ThreadType, Alloca, 0, "handleptr")};
        llvm::Value* ActivePointer{Builder.CreateStructGEP(ThreadType, Alloca, 1, "activeptr")};
        llvm::Value* Handle{Builder.CreateLoad(PointerType, HandlePointer, "handle")};
        llvm::LoadInst* Active{Builder.CreateLoad(Integer8Type, ActivePointer, "active")};
        Active->setOrdering(llvm::AtomicOrdering::Acquire);
        Active->setAlignment(llvm::Align(1));
        llvm::Value* ThreadStructure{llvm::UndefValue::get(ThreadType)};
        ThreadStructure = Builder.CreateInsertValue(ThreadStructure, Handle, 0);
        ThreadStructure = Builder.CreateInsertValue(ThreadStructure, Active, 1);
        return ThreadStructure;
    }
    if (NoCopyParameterTypes.count(Node->Name)) {
        llvm::Value* LoadedPointer{Builder.CreateLoad(PointerType, Alloca)};
        return Builder.CreateLoad(NoCopyParameterTypes[Node->Name], LoadedPointer, Node->Name);
    }
    return Builder.CreateLoad(Alloca->getAllocatedType(), Alloca, Node->Name);
}

llvm::Value* CodeGenerator::GenerateBinaryOperation(BinaryOperationNode* Node) {
    if (Node->Operation == "<<") {
        LValue TargetDevice{GenerateLValue(Node->Left.get())};
        if (TargetDevice.Type->isStructTy()) {
            std::string DeviceName{TargetDevice.Type->getStructName().str()};
            if (DeviceName == "monitor_t" || DeviceName == "kb_t" || DeviceName == "sport_t" || DeviceName == "pport_t" || DeviceName == "nic_t" || DeviceName == "spk_t" || DeviceName == "mic_t" || DeviceName == "camera_t" || DeviceName == "mouse_t" || DeviceName == "pstore_t" || DeviceName == "sstore_t") {
                llvm::Value* AddressValue{Generate(Node->Right.get())};
                llvm::Value* PointerValue{AddressValue->getType()->isPointerTy() ? AddressValue : Builder.CreateIntToPtr(AddressValue, PointerType, "mmioptr")};
                llvm::StructType* DeviceStructure{llvm::cast<llvm::StructType>(TargetDevice.Type)};
                llvm::Value* BaseSlot{Builder.CreateStructGEP(DeviceStructure, TargetDevice.Pointer, 0, "baseptr")};
                return Builder.CreateStore(PointerValue, BaseSlot);
            }
        }
    }
    if (Node->Operation == "&&" || Node->Operation == "||") {
        bool IsAnd{Node->Operation == "&&"};
        llvm::Type* Integer32Type{llvm::Type::getInt32Ty(Context)};
        llvm::Value* Left{Generate(Node->Left.get())};
        if (Left->getType() != Integer32Type) {
            throw std::runtime_error("left operand of '" + Node->Operation + "' does not evaluate to 'int'\nnote: 'int' is always i32 in LLVM IR\nreason: this is not implementation-defined, it is required by the standard");
        }
        llvm::Value* LHSBoolean{Builder.CreateICmpNE(Left, Builder.getInt32(0), IsAnd ? "and_lhs" : "or_lhs")};
        llvm::Function* TheFunction{Builder.GetInsertBlock()->getParent()};
        llvm::BasicBlock* StartBlock{Builder.GetInsertBlock()};
        llvm::BasicBlock* RHSBlock{llvm::BasicBlock::Create(Context, IsAnd ? "and_rhs" : "or_rhs", TheFunction)};
        llvm::BasicBlock* MergeBlock{llvm::BasicBlock::Create(Context, IsAnd ? "and_merge" : "or_merge", TheFunction)};

        if (IsAnd) {
            Builder.CreateCondBr(LHSBoolean, RHSBlock, MergeBlock);
        } else {
            Builder.CreateCondBr(LHSBoolean, MergeBlock, RHSBlock);
        }

        Builder.SetInsertPoint(RHSBlock);
        llvm::Value* Right{Generate(Node->Right.get())};
        if (Right->getType() != Integer32Type) {
            throw std::runtime_error("right operand of '" + Node->Operation + "' does not evaluate to 'int'\nnote: 'int' is always i32 in LLVM IR\nreason: this is not implementation-defined, it is required by the standard");
        }
        llvm::Value* RHSBoolean{Builder.CreateICmpNE(Right, Builder.getInt32(0), IsAnd ? "and_rhs_val" : "or_rhs_val")};
        llvm::Value* RHSInteger32{Builder.CreateZExt(RHSBoolean, Integer32Type, IsAnd ? "and_rhs_i32" : "or_rhs_i32")};
        llvm::BasicBlock* RHSEndBlock{Builder.GetInsertBlock()};
        Builder.CreateBr(MergeBlock);
        Builder.SetInsertPoint(MergeBlock);
        llvm::PHINode* Phi{Builder.CreatePHI(Integer32Type, 2, IsAnd ? "andtmp" : "ortmp")};
        Phi->addIncoming(Builder.getInt32(IsAnd ? 0 : 1), StartBlock);
        Phi->addIncoming(RHSInteger32, RHSEndBlock);
        return Phi;
    }
    llvm::Type* Integer32Type{llvm::Type::getInt32Ty(Context)};
    if (dynamic_cast<NullNode*>(Node->Right.get())) {
        llvm::Value* Left{Generate(Node->Left.get())};
        llvm::Value* Right{llvm::Constant::getNullValue(Left->getType())};
        if (Node->Operation == "==") return Builder.CreateZExt(Builder.CreateICmpEQ(Left, Right, "eqtmp"), Integer32Type, "eqi32");
        if (Node->Operation == "!=") return Builder.CreateZExt(Builder.CreateICmpNE(Left, Right, "netmp"), Integer32Type, "nei32");
        throw std::runtime_error("right hand nil comparison must be '==' or '!='");
    }
    if (dynamic_cast<NullNode*>(Node->Left.get())) {
        llvm::Value* Right{Generate(Node->Right.get())};
        llvm::Value* Left{llvm::Constant::getNullValue(Right->getType())};
        if (Node->Operation == "==") return Builder.CreateZExt(Builder.CreateICmpEQ(Left, Right, "eqtmp"), Integer32Type, "eqi32");
        if (Node->Operation == "!=") return Builder.CreateZExt(Builder.CreateICmpNE(Left, Right, "netmp"), Integer32Type, "nei32");
        throw std::runtime_error("left hand nil comparison must be '==' or '!='");
    }
    llvm::Value* Left{Generate(Node->Left.get())};
    llvm::Value* Right{Generate(Node->Right.get())};
    if (Left->getType() != Right->getType()) {
        throw std::runtime_error("binary operation '" + Node->Operation + "' operands have different types");
    }
    if (Node->Operation == "+") return Builder.CreateAdd(Left, Right, "addtmp");
    if (Node->Operation == "-") return Builder.CreateSub(Left, Right, "subtmp");
    if (Node->Operation == "*") return Builder.CreateMul(Left, Right, "multmp");
    if (Node->Operation == "/") return Builder.CreateSDiv(Left, Right, "divtmp");
    if (Node->Operation == "%")  return Builder.CreateSRem(Left, Right, "remtmp");
    if (Node->Operation == "&")  return Builder.CreateAnd(Left, Right, "bitandtmp");
    if (Node->Operation == "|")  return Builder.CreateOr(Left, Right, "bitortmp");
    if (Node->Operation == "^")  return Builder.CreateXor(Left, Right, "bitxortmp");
    if (Node->Operation == "<<") return Builder.CreateShl(Left, Right, "shltmp");
    if (Node->Operation == ">>") return Builder.CreateAShr(Left, Right, "ashrtmp");
    if (Node->Operation == "==") return Builder.CreateZExt(Builder.CreateICmpEQ(Left, Right, "eqtmp"), Integer32Type, "eqi32");
    if (Node->Operation == "!=") return Builder.CreateZExt(Builder.CreateICmpNE(Left, Right, "netmp"), Integer32Type, "nei32");
    if (Node->Operation == "<")  return Builder.CreateZExt(Builder.CreateICmpSLT(Left, Right, "lttmp"), Integer32Type, "lti32");
    if (Node->Operation == ">")  return Builder.CreateZExt(Builder.CreateICmpSGT(Left, Right, "gttmp"), Integer32Type, "gti32");
    if (Node->Operation == "<=") return Builder.CreateZExt(Builder.CreateICmpSLE(Left, Right, "letmp"), Integer32Type, "lei32");
    if (Node->Operation == ">=") return Builder.CreateZExt(Builder.CreateICmpSGE(Left, Right, "getmp"), Integer32Type, "gei32");
    throw std::runtime_error("unknown binary operator: " + Node->Operation);
}

llvm::Value* CodeGenerator::GenerateUnaryOperation(UnaryOperationNode* Node) {
    llvm::Value* Operand{Generate(Node->Operand.get())};
    llvm::Type* Integer32Type{llvm::Type::getInt32Ty(Context)};
    if (Node->Operation == "-") {
        if (!Operand->getType()->isIntegerTy()) {
            throw std::runtime_error("unary '-' requires an integer operand");
        }
        return Builder.CreateNeg(Operand, "negtmp");
    }
    if (Node->Operation == "!") {
        if (Operand->getType()->isStructTy() && Operand->getType()->getStructName() == "thread") {
            llvm::Value* Active{Builder.CreateExtractValue(Operand, 1, "thread_active")};
            llvm::Value* IsIdle{Builder.CreateICmpEQ(Active, Builder.getInt8(0), "thread_idle")};
            return Builder.CreateZExt(IsIdle, Integer32Type, "thread_idle_i32");
        }
        if (Operand->getType() != Integer32Type) {
            throw std::runtime_error("unary '!' requires 'int' or 'thread'\nnote: 'int' is always i32 in LLVM IR");
        }
        llvm::Value* IsZero{Builder.CreateICmpEQ(Operand, Builder.getInt32(0), "nottmp")};
        return Builder.CreateZExt(IsZero, Integer32Type, "noti32");
    }
    throw std::runtime_error("unknown unary operator: " + Node->Operation);
}

LValue CodeGenerator::GenerateLValue(ASTNode* Node) {
    if (auto* Variable{dynamic_cast<VariableNode*>(Node)}) {
        if (CapturedThreadVariables.count(Variable->Name)) {
            llvm::Value* Pointer{CapturedThreadVariables[Variable->Name]};
            llvm::AllocaInst* OriginalAlloca{LookupVariable(Variable->Name)};
            return {Pointer, OriginalAlloca->getAllocatedType()};
        }
        if (CurrentFields.count(Variable->Name)) {
            auto [FieldPointer, FieldType]{CurrentFields[Variable->Name]};
            return {FieldPointer, FieldType};
        }
        if (ImportedSymbols.count(Variable->Name)) {
            if (auto* Alloca{LookupVariable(ImportedSymbols[Variable->Name])}) {
                return {Alloca, Alloca->getAllocatedType()};
            }
            throw std::runtime_error("unknown imported variable: " + ImportedSymbols[Variable->Name]);
        }
        if (auto* Alloca{LookupVariable(Variable->Name)}) {
            if (ArrayParameterTypes.count(Variable->Name)) {
                llvm::Value* LoadedPointer{Builder.CreateLoad(PointerType, Alloca)};
                return {LoadedPointer, ArrayParameterTypes[Variable->Name]};
            }
            if (NoCopyParameterTypes.count(Variable->Name)) {
                llvm::Value* LoadedPointer{Builder.CreateLoad(PointerType, Alloca)};
                return {LoadedPointer, NoCopyParameterTypes[Variable->Name]};
            }
            return {Alloca, Alloca->getAllocatedType()};
        }
        throw std::runtime_error("unknown variable: " + Variable->Name);
    }
    if (auto* Member{dynamic_cast<MemberAccessNode*>(Node)}) {
        LValue Object{GenerateLValue(Member->Object.get())};
        llvm::StructType* StructureType{llvm::cast<llvm::StructType>(Object.Type)};
        std::string StructureName{StructureType->getName().str()};
        auto& FieldNames{StructFieldNames[StructureName]};
        unsigned int FieldIndex{0};
        bool Found{false};
        for (const auto& N : FieldNames) {
            if (N == Member->FieldName) {
                Found = true;
                break;
            }
            FieldIndex++;
        }
        if (!Found) throw std::runtime_error("unknown field: " + Member->FieldName);
        llvm::Type* FieldType{StructureType->getElementType(FieldIndex)};
        llvm::Value* FieldPointer{Builder.CreateStructGEP(StructureType, Object.Pointer, FieldIndex, "fieldptr")};
        return {FieldPointer, FieldType};
    }
    if (auto* MethodCall{dynamic_cast<MethodCallNode*>(Node)}) {
        llvm::Value* Value{Generate(Node)};
        llvm::AllocaInst* Temporary{Builder.CreateAlloca(Value->getType())};
        Builder.CreateStore(Value, Temporary);
        return {Temporary, Value->getType()};
    }
    if (auto* Array{dynamic_cast<ArrayAccessNode*>(Node)}) {
        LValue SomeArray{GenerateLValue(Array->Object.get())};
        llvm::Type* ArrayType{SomeArray.Type};
        llvm::Value* Index{Generate(Array->Index.get())};
        llvm::Type* ElementType{ArrayType->getArrayElementType()};
        llvm::Value* ElementPointer{Builder.CreateGEP(ElementType, SomeArray.Pointer, {Index}, "arrayidx")};
        return {ElementPointer, ElementType};
    }
    throw std::runtime_error("invalid lvalue");
}

llvm::Value* CodeGenerator::GenerateConstDeclaration(ConstDeclarationNode* Node) {
    llvm::Type* ConstantType{NamedStructs.count(Node->TypeName) ? NamedStructs[Node->TypeName] : GetLLVMType(Node->TypeName, Node->ArraySize, false)};
    if (dynamic_cast<NullNode*>(Node->Initialiser.get())) {
        throw std::runtime_error("nil cannot initialise a constant '" + Node->Name + "'");
    }
    if (!Node->IsModDefined) {
        if (Node->ArraySize > 0) {
            throw std::runtime_error("array const declarations must be mod-defined\nnote: use 'new const' to slience the issue");
        }
        llvm::Value* Value{Generate(Node->Initialiser.get())};
        auto* Constant{llvm::dyn_cast<llvm::Constant>(Value)};
        if (!Constant) {
            throw std::runtime_error("const declaration '" + Node->Name + "' requires a compile-time constant initialiser");
        }
        if (Constant->getType() != ConstantType) {
            if (Constant->getType()->isIntegerTy() && ConstantType->isIntegerTy()) {
                throw std::runtime_error("integer size of const initialiser does not match declared type");
            }
            throw std::runtime_error("const initialiser type does not match declared type");
        }
        NamedConstants[Node->Name] = Constant;
        ConstNames.insert(Node->Name);
        return nullptr;
    }
    llvm::AllocaInst* Alloca{Builder.CreateAlloca(ConstantType, nullptr, Node->Name)};
    if (StructAlignments.count(Node->TypeName) && StructAlignments[Node->TypeName] > 0) {
        Alloca->setAlignment(llvm::Align(StructAlignments[Node->TypeName]));
    }
    if (auto* ArrayInitialiser{dynamic_cast<ArrayInitialiserNode*>(Node->Initialiser.get())}) {
        if (ArrayInitialiser->IsZeroFilled) {
            llvm::Value* DataPointer{Builder.CreateGEP(ConstantType, Alloca, {Builder.getInt32(0), Builder.getInt32(0)})};
            uint64_t Size{Module->getDataLayout().getTypeAllocSize(ConstantType)};
            Builder.CreateMemSet(DataPointer, Builder.getInt8(0), Size, llvm::MaybeAlign());
        } else if (!ArrayInitialiser->StringValue.empty()) {
            for (size_t I{0}; I < ArrayInitialiser->StringValue.size(); I++) {
                llvm::Value* Index{Builder.getInt32(I)};
                llvm::Value* CharacterPointer{Builder.CreateGEP(ConstantType, Alloca, {Builder.getInt32(0), Index})};
                Builder.CreateStore(Builder.getInt8(ArrayInitialiser->StringValue[I]), CharacterPointer);
            }
            if (ArrayInitialiser->StringValue.size() < Node->ArraySize) {
                llvm::Value* Remaining{Builder.getInt64(Node->ArraySize - ArrayInitialiser->StringValue.size())};
                llvm::Value* StartPointer{Builder.CreateGEP(ConstantType, Alloca, {Builder.getInt32(0), Builder.getInt32(ArrayInitialiser->StringValue.size())})};
                Builder.CreateMemSet(StartPointer, Builder.getInt8(0), Remaining, llvm::MaybeAlign());
            }
        } else {
            for (size_t I{0}; I < ArrayInitialiser->Elements.size(); I++) {
                llvm::Value* Element{Generate(ArrayInitialiser->Elements[I].get())};
                llvm::Value* Index{Builder.getInt32(I)};
                llvm::Value* ElementPointer{Builder.CreateGEP(ConstantType, Alloca, {Builder.getInt32(0), Index})};
                Builder.CreateStore(Element, ElementPointer);
            }
            if (ArrayInitialiser->Elements.size() < Node->ArraySize) {
                llvm::Value* Remaining{Builder.getInt64(Node->ArraySize - ArrayInitialiser->Elements.size())};
                llvm::Value* StartPointer{Builder.CreateGEP(ConstantType, Alloca, {Builder.getInt32(0), Builder.getInt32(ArrayInitialiser->Elements.size())})};
                Builder.CreateMemSet(StartPointer, Builder.getInt8(0), Remaining, llvm::MaybeAlign());
            }
        }
    } else {
        llvm::Value* Value{Generate(Node->Initialiser.get())};
        if (Value->getType() != ConstantType) {
            if (Value->getType()->isIntegerTy() && ConstantType->isIntegerTy()) {
                throw std::runtime_error("integer size of const initialiser does not match declared type");
            }
            throw std::runtime_error("const initialiser type does not match declared type");
        }
        Builder.CreateStore(Value, Alloca);
    }
    DeclareVariable(Node->Name, Alloca);
    ConstNames.insert(Node->Name);
    return Alloca;
}

llvm::Value* CodeGenerator::GenerateVariableDeclaration(VariableDeclarationNode* Node) {
    llvm::Type* VariableType{NamedStructs.count(Node->TypeName) ? NamedStructs[Node->TypeName] : GetLLVMType(Node->TypeName, Node->ArraySize, false)};

    llvm::AllocaInst* Alloca{Builder.CreateAlloca(VariableType, nullptr, Node->VariableName)};
    if (StructAlignments.count(Node->TypeName) && StructAlignments[Node->TypeName] > 0) {
        Alloca->setAlignment(llvm::Align(StructAlignments[Node->TypeName]));
    }

    if (Node->Initialiser) {
        auto* Initialiser{Node->Initialiser.get()};
        if (auto* ArrayInitialiser{dynamic_cast<ArrayInitialiserNode*>(Initialiser)}) {
            if (ArrayInitialiser->IsZeroFilled) {
                llvm::Value* DataPointer{Builder.CreateGEP(VariableType, Alloca, {Builder.getInt32(0), Builder.getInt32(0)})};
                uint64_t Size{Module->getDataLayout().getTypeAllocSize(VariableType)};
                Builder.CreateMemSet(DataPointer, Builder.getInt8(0), Size, llvm::MaybeAlign());
            } else if (!ArrayInitialiser->StringValue.empty()) {
                for (size_t I{0}; I < ArrayInitialiser->StringValue.size(); I++) {
                    llvm::Value* Index{Builder.getInt32(I)};
                    llvm::Value* CharacterPointer{Builder.CreateGEP(VariableType, Alloca, {Builder.getInt32(0), Index})};
                    Builder.CreateStore(Builder.getInt8(ArrayInitialiser->StringValue[I]), CharacterPointer);
                }
                if (ArrayInitialiser->StringValue.size() < Node->ArraySize) {
                    llvm::Value* Remaining{Builder.getInt64(Node->ArraySize - ArrayInitialiser->StringValue.size())};
                    llvm::Value* StartPointer{Builder.CreateGEP(VariableType, Alloca, {Builder.getInt32(0), Builder.getInt32(ArrayInitialiser->StringValue.size())})};
                    Builder.CreateMemSet(StartPointer, Builder.getInt8(0), Remaining, llvm::MaybeAlign());
                }
            } else {
                for (size_t I{0}; I < ArrayInitialiser->Elements.size(); I++) {
                    llvm::Value* Element{Generate(ArrayInitialiser->Elements[I].get())};
                    llvm::Value* Index{Builder.getInt32(I)};
                    llvm::Value* ElementPointer{Builder.CreateGEP(VariableType, Alloca, {Builder.getInt32(0), Index})};
                    Builder.CreateStore(Element, ElementPointer);
                }
                if (ArrayInitialiser->Elements.size() < Node->ArraySize) {
                    llvm::Value* Remaining{Builder.getInt64(Node->ArraySize - ArrayInitialiser->Elements.size())};
                    llvm::Value* StartPointer{Builder.CreateGEP(VariableType, Alloca, {Builder.getInt32(0), Builder.getInt32(ArrayInitialiser->Elements.size())})};
                    Builder.CreateMemSet(StartPointer, Builder.getInt8(0), Remaining, llvm::MaybeAlign());
                }
            }
        } else {
            llvm::Value* InitialiserValue{GenerateTyped(Node->Initialiser.get(), VariableType)};
            Builder.CreateStore(InitialiserValue, Alloca);
        }
    }
    DeclareVariable(Node->VariableName, Alloca);
    return Alloca;
}

llvm::Value* CodeGenerator::GenerateArrayAccess(ArrayAccessNode* Node) {
    LValue Array{GenerateLValue(Node->Object.get())};
    llvm::Type* ArrayType{Array.Type};
    llvm::Value* Index{Generate(Node->Index.get())};
    llvm::Type* ElementType{ArrayType->getArrayElementType()};
    llvm::Value* Result{};
    if (auto* ConstIndex{llvm::dyn_cast<llvm::ConstantInt>(Index)}) {
        uint64_t Number{ArrayType->getArrayNumElements()};
        if (ConstIndex->getZExtValue() < Number) {
            llvm::Value* ElementPointer{Builder.CreateGEP(ElementType, Array.Pointer, {Index}, "arrayidx")};
            Result = Builder.CreateLoad(ElementType, ElementPointer, "arrayload");
        } else {
            Result = llvm::Constant::getNullValue(ElementType);
        }
    } else {
        llvm::Value* Size{Builder.getInt32(ArrayType->getArrayNumElements())};
        llvm::Value* InBounds{Builder.CreateICmpULT(Index, Size, "inbounds")};
        llvm::Function* TheFunction{Builder.GetInsertBlock()->getParent()};
        llvm::BasicBlock* InBoundsBasicBlock{llvm::BasicBlock::Create(Context, "inbounds", TheFunction)};
        llvm::BasicBlock* OutOfBoundsBasicBlock{llvm::BasicBlock::Create(Context, "oob", TheFunction)};
        llvm::BasicBlock* MergeBasicBlock{llvm::BasicBlock::Create(Context, "after", TheFunction)};
        Builder.CreateCondBr(InBounds, InBoundsBasicBlock, OutOfBoundsBasicBlock);
        Builder.SetInsertPoint(InBoundsBasicBlock);
        llvm::Value* ElementPointer{Builder.CreateGEP(ElementType, Array.Pointer, {Index}, "arrayidx")};
        llvm::Value* Loaded{Builder.CreateLoad(ElementType, ElementPointer, "arrayload")};
        Builder.CreateBr(MergeBasicBlock);
        Builder.SetInsertPoint(OutOfBoundsBasicBlock);
        llvm::Value* OutOfBoundsValue{llvm::Constant::getNullValue(ElementType)};
        Builder.CreateBr(MergeBasicBlock);
        Builder.SetInsertPoint(MergeBasicBlock);
        llvm::PHINode* Phi{Builder.CreatePHI(ElementType, 2, "arrayresult")};
        Phi->addIncoming(Loaded, InBoundsBasicBlock);
        Phi->addIncoming(OutOfBoundsValue, OutOfBoundsBasicBlock);
        Result = Phi;
    }
    return Result;
}

llvm::Value* CodeGenerator::GenerateAssignment(AssignmentNode* Node) {
    if (auto* Variable{dynamic_cast<VariableNode*>(Node->Target.get())}) {
        llvm::Type* TargetType{nullptr};
        llvm::Value* TargetPointer{nullptr};
        if (CapturedThreadVariables.count(Variable->Name)) {
            auto* Alloca{LookupVariable(Variable->Name)};
            if (!Alloca) throw std::runtime_error("unknown captured variable: "  + Variable->Name);
            TargetPointer = CapturedThreadVariables[Variable->Name];
            TargetType = Alloca->getAllocatedType();
        } else if (CurrentFields.count(Variable->Name)) {
            auto [FieldPointer, FieldType]{CurrentFields[Variable->Name]};
            TargetPointer = FieldPointer;
            TargetType = FieldType;
        } else if (ImportedSymbols.count(Variable->Name)) {
            auto* Alloca{LookupVariable(ImportedSymbols[Variable->Name])};
            if (!Alloca) throw std::runtime_error("unknown imported variable: " + ImportedSymbols[Variable->Name]);
            TargetPointer = Alloca;
            TargetType = Alloca->getAllocatedType();
        } else {
            auto* Alloca{LookupVariable(Variable->Name)};
            if (!Alloca) throw std::runtime_error("unknown variable: " + Variable->Name);
            if (NoCopyParameterTypes.count(Variable->Name)) {
                TargetPointer = Builder.CreateLoad(PointerType, Alloca, Variable->Name + "_ptr");
                TargetType = NoCopyParameterTypes[Variable->Name];
            } else {
                TargetPointer = Alloca;
                TargetType = Alloca->getAllocatedType();
            }
        }
        if (ConstNames.count(Variable->Name)) {
            throw std::runtime_error("cannot assign to constant '" + Variable->Name + "'");
        }
        llvm::Value* Value{GenerateTyped(Node->Value.get(), TargetType)};
        return Builder.CreateStore(Value, TargetPointer);
    }
    if (auto* Member{dynamic_cast<MemberAccessNode*>(Node->Target.get())}) {
        LValue Object{GenerateLValue(Member->Object.get())};
        llvm::StructType* StructureType{llvm::cast<llvm::StructType>(Object.Type)};
        std::string StructName{StructureType->getName().str()};
        auto& FieldNames{StructFieldNames[StructName]};
        unsigned int FieldIndex{0};
        bool Found{false};
        for (const auto& Name : FieldNames) {
            if (Name == Member->FieldName) { 
                Found = true; 
                break; 
            }
            FieldIndex++;
        }
        if (!Found) throw std::runtime_error("unknown field: " + Member->FieldName);
        if (auto* BaseVariable{dynamic_cast<VariableNode*>(Member->Object.get())}) {
            if (ConstNames.count(BaseVariable->Name)) {
                throw std::runtime_error("cannot modify field of 'const'" + BaseVariable->Name + "'");
            }
        }
        llvm::Type* FieldType{StructureType->getElementType(FieldIndex)};
        llvm::Value* Value{GenerateTyped(Node->Value.get(), FieldType)};
        if (Value->getType() != FieldType) {
            if (Value->getType()->isIntegerTy() && FieldType->isIntegerTy()) {
                throw std::runtime_error("integer size of assigned value does not match field type");
            }
            throw std::runtime_error("assigned value type does not match field type");
        }
        llvm::Value* FieldPointer{Builder.CreateStructGEP(StructureType, Object.Pointer, FieldIndex, "fieldptr")};
        return Builder.CreateStore(Value, FieldPointer);
    }

    if (auto* ArrayAccess{dynamic_cast<ArrayAccessNode*>(Node->Target.get())}) {
        LValue Array{GenerateLValue(ArrayAccess->Object.get())};
        llvm::Type* ArrayType{Array.Type};
        llvm::Value* Index{Generate(ArrayAccess->Index.get())};
        llvm::Type* ElementType{ArrayType->getArrayElementType()};
        if (auto* ConstIndex{llvm::dyn_cast<llvm::ConstantInt>(Index)}) {
            if (ConstIndex->getZExtValue() < ArrayType->getArrayNumElements()) {
                llvm::Value* ElementPointer{Builder.CreateGEP(ElementType, Array.Pointer, {Index}, "arrayidx")};
                llvm::Value* Value{GenerateTyped(Node->Value.get(), ElementType)};
                Builder.CreateStore(Value, ElementPointer);
            }
            return nullptr;
        }
        if (auto* BaseVariable{dynamic_cast<VariableNode*>(ArrayAccess->Object.get())}) {
            if (ConstNames.count(BaseVariable->Name)) {
                throw std::runtime_error("cannot modify field of 'const'" + BaseVariable->Name + "'");
            }
        }
        llvm::Value* Size{Builder.getInt32(ArrayType->getArrayNumElements())};
        llvm::Value* InBounds{Builder.CreateICmpULT(Index, Size, "inbounds")};
        llvm::Function* TheFunction{Builder.GetInsertBlock()->getParent()};
        llvm::BasicBlock* InBoundsBasicBlock{llvm::BasicBlock::Create(Context, "inbounds", TheFunction)};
        llvm::BasicBlock* OutOfBoundsBasicBlock{llvm::BasicBlock::Create(Context, "oob", TheFunction)};
        llvm::BasicBlock* MergeBasicBlock{llvm::BasicBlock::Create(Context, "after", TheFunction)};
        Builder.CreateCondBr(InBounds, InBoundsBasicBlock, OutOfBoundsBasicBlock);
        Builder.SetInsertPoint(InBoundsBasicBlock);
        llvm::Value* ElementPointer{Builder.CreateGEP(ElementType, Array.Pointer, {Index}, "arrayidx")};
        llvm::Value* Value{GenerateTyped(Node->Value.get(), ElementType)};
        Builder.CreateStore(Value, ElementPointer);
        Builder.CreateBr(MergeBasicBlock);
        Builder.SetInsertPoint(OutOfBoundsBasicBlock);
        Builder.CreateBr(MergeBasicBlock);
        Builder.SetInsertPoint(MergeBasicBlock);
        return nullptr;
    }
    throw std::runtime_error("invalid assignment target");
}

llvm::Value* CodeGenerator::GenerateDelete(DeleteNode* Node) {
    for (auto It{ScopeStack.rbegin()}; It != ScopeStack.rend(); ++It) {
        auto Found{It->find(Node->VariableName)};
        if (Found != It->end()) {
            llvm::AllocaInst* Alloca{Found->second};
            llvm::Type* Type{Alloca->getAllocatedType()};
            std::string TypeName{Type->isStructTy() ? Type->getStructName().str() : ""};
            if (TypeName.rfind("reserve_", 0) == 0) {
                llvm::StructType* ResolutionType{llvm::cast<llvm::StructType>(Type)};
                llvm::Value* HandlePointer{Builder.CreateStructGEP(ResolutionType, Alloca, 0, "handleptr")};
                llvm::Value* Handle{Builder.CreateLoad(PointerType, HandlePointer, "handle")};
                llvm::Function* CloseFunction{Module->getFunction("jinx_reserve_close")};
                if (!CloseFunction) throw std::runtime_error("missing jinx_reserve_close\nnote: add compiler extension --import-std to slience the issue");
                Builder.CreateCall(CloseFunction, {Handle});
            } else if (TypeName.rfind("variant_", 0) == 0) {
                llvm::StructType* VariantType{llvm::cast<llvm::StructType>(Type)};
                EmitVariantCleanup(VariantType, Alloca, TypeName);
            } else if (TypeName == "thread") {
                llvm::StructType* ThreadType{llvm::cast<llvm::StructType>(Type)};
                llvm::Value* HandlePointer{Builder.CreateStructGEP(ThreadType, Alloca, 0, "handleptr")};
                llvm::Value* Handle{Builder.CreateLoad(PointerType, HandlePointer, "handle")};
                llvm::Function* JoinFunction{Module->getFunction("jinx_thread_join")};
                if (!JoinFunction) {
                    llvm::FunctionType* JoinType{llvm::FunctionType::get(VoidType, {PointerType}, false)};
                    JoinFunction = llvm::Function::Create(JoinType, llvm::Function::ExternalLinkage, "jinx_thread_join", Module.get());
                }
                Builder.CreateCall(JoinFunction, {Handle});
            } else if (TypeName == "pstore_t") {
                if (!Freestanding) {
                    llvm::Function* FreeFunction{Module->getFunction("jinx_pstore_free")};
                    if (!FreeFunction) FreeFunction = llvm::Function::Create(llvm::FunctionType::get(VoidType, {PointerType}, false), llvm::Function::ExternalLinkage, "jinx_pstore_free", Module.get());
                    Builder.CreateCall(FreeFunction, {Alloca});
                }
            } else if (TypeName == "sstore_t") {
                if (!Freestanding) {
                    llvm::Function* FreeFunction{Module->getFunction("jinx_sstore_free")};
                    if (!FreeFunction) FreeFunction = llvm::Function::Create(llvm::FunctionType::get(VoidType, {PointerType}, false), llvm::Function::ExternalLinkage, "jinx_sstore_free", Module.get());
                    Builder.CreateCall(FreeFunction, {Alloca});
                }
            } else if (Type->isStructTy()) {
                std::string ClassName{Type->getStructName().str()};
                if (Destructors.count(ClassName)) {
                    Builder.CreateCall(Destructors[ClassName], {Alloca});
                }
            }
            It->erase(Found);
            break;
        }
    }
    return nullptr;
}

llvm::Value* CodeGenerator::GenerateContract(ContractNode* Node) {
    EmitContractCheck(Node);
    return nullptr;
}

llvm::Value* CodeGenerator::GenerateCall(CallNode* Node) {
    llvm::Function* Callee{Module->getFunction(Node->FunctionName)};
    if (!Callee && ImportedSymbols.count(Node->FunctionName)) {
        Callee = Module->getFunction(ImportedSymbols[Node->FunctionName]);
    }
    if (Callee) {
        std::vector<llvm::Value*> ArgumentVector{};
        for (size_t I{0}; I < Node->Arguments.size(); I++) {
            if (auto* VariableArgument{dynamic_cast<VariableNode*>(Node->Arguments[I].get())}) {
                bool ExpectsMutableNoCopy{MutableNoCopyParameters.count(Callee->getName().str()) && I < MutableNoCopyParameters[Callee->getName().str()].size() && MutableNoCopyParameters[Callee->getName().str()][I]};
                if (ExpectsMutableNoCopy && ConstNames.count(VariableArgument->Name)) {
                    throw std::runtime_error("cannot pass 'const' variable '" + VariableArgument->Name + "' as a mutable 'nocopy' argument\nnote: use 'const nocopy' which substitutes the variables as a read only reference");
                }
            }
            llvm::Type* ParameterType{Callee->getFunctionType()->getParamType(I)};
            if (ParameterType->isPointerTy()) {
                if (dynamic_cast<StringNode*>(Node->Arguments[I].get())) {
                    llvm::Value* SliceValue{Generate(Node->Arguments[I].get())};
                    ArgumentVector.push_back(Builder.CreateExtractValue(SliceValue, 0, "strptr"));
                    continue;
                }
                if (dynamic_cast<VariableNode*>(Node->Arguments[I].get()) || dynamic_cast<MemberAccessNode*>(Node->Arguments[I].get()) || dynamic_cast<ArrayAccessNode*>(Node->Arguments[I].get())) {
                    LValue SomeLValue{GenerateLValue(Node->Arguments[I].get())};
                    ArgumentVector.push_back(SomeLValue.Pointer);
                    continue;
                }
            }
            llvm::Value* Argument{GenerateTyped(Node->Arguments[I].get(), ParameterType)};
            ArgumentVector.push_back(Argument);
        }
        if (Callee->getReturnType()->isVoidTy()) return Builder.CreateCall(Callee, ArgumentVector);
        return Builder.CreateCall(Callee, ArgumentVector, "calltmp");
    }
    if (GenericFunctions.count(Node->FunctionName)) {
        FunctionNode* Generic{GenericFunctions[Node->FunctionName]};
        std::vector<llvm::Value*> ArgumentVector{};
        for (auto& Argument : Node->Arguments) {
            if (dynamic_cast<NullNode*>(Argument.get())) {
                throw std::runtime_error("cannot infer generic type / value parameter from nil in call to '" + Node->FunctionName + "'");
            }
            ArgumentVector.push_back(Generate(Argument.get()));
        }
        std::map<std::string, std::string> Inferred{};
        for (size_t I{0}; I < Generic->Parameters.size() && I < ArgumentVector.size(); I++) {
            auto* Parameter{dynamic_cast<ParameterNode*>(Generic->Parameters[I].get())};
            std::string ParameterType{Parameter->TypeName};
            for (const auto& TP : Generic->TypeParameters) {
                if (ParameterType == TP) {
                    Inferred[TP] = TypeNameFromLLVM(ArgumentVector[I]->getType());
                }
            }
        }

        std::string Mangled{Generic->Name};
        for (const auto& TP : Generic->TypeParameters) {
            if (!Inferred.count(TP)) {
                throw std::runtime_error("could not infer type parameter '" + TP + "' for generic function '" + Generic->Name + "'");
            }
            Mangled += "_" + Inferred[TP];
        }
        Callee = Module->getFunction(Mangled);
        if (!Callee) Callee = InstantiateGenericFunction(Generic, Mangled, Inferred);
        if (!Callee) throw std::runtime_error("unknown function: " + Node->FunctionName);
        if (Callee->arg_size() != ArgumentVector.size()) {
            throw std::runtime_error("argument count mismatch for " + Node->FunctionName);
        }
        for (size_t I{0}; I < ArgumentVector.size(); I++) {
            llvm::Type* ParameterType{Callee->getFunctionType()->getParamType(I)};
            if (ArgumentVector[I]->getType() != ParameterType) {
                if (ArgumentVector[I]->getType()->isIntegerTy() && ParameterType->isIntegerTy()) {
                    throw std::runtime_error("integer size of argument " + std::to_string(I) + " does not match parameter of " + Node->FunctionName);
                }
                throw std::runtime_error("argument type mismatch in call to " + Node->FunctionName);
            }
        }
        if (Callee->getReturnType()->isVoidTy()) {
            return Builder.CreateCall(Callee, ArgumentVector);
        }
        return Builder.CreateCall(Callee, ArgumentVector, "calltmp");
    }
    throw std::runtime_error("unknown function: " + Node->FunctionName);
}

llvm::Value* CodeGenerator::GenerateVolatileLLVM(VolatileLLVMNode* Node) {
    if (!ImportInlineIR) throw std::runtime_error("volatile llvm requires compiler extension --import-inline-ir\nnote: the compiler can no longer evaluate memory safety in the program\nreason: llvm IR bypasses safety checks");
    std::vector<llvm::Value*> ArgumentValues{};
    std::string ParameterList{};
    for (size_t I{0}; I < Node->Arguments.size(); I++) {
        llvm::Value* ArgumentValue{LookupVariable(Node->Arguments[I])};
        if (!ArgumentValue) {
            throw std::runtime_error("unknown variable in volatile llvm: " + Node->Arguments[I]);
        }
        ArgumentValues.push_back(ArgumentValue);
        if (I > 0) ParameterList += ", ";
        ParameterList += "ptr %" + std::to_string(I);
    }

    std::string WrappedIR{"define void @tmp(" + ParameterList + ") {\n" + Node->IRString + "\nret void\n}"};
    llvm::SMDiagnostic Error{};
    auto TemporaryModule{llvm::parseAssemblyString(WrappedIR, Error, Context)};
    if (!TemporaryModule) {
        Error.print("volatile llvm", llvm::errs());
        throw std::runtime_error("failed to parse inline LLVM IR");
    }
    llvm::Function* TemporaryFunction{TemporaryModule->getFunction("tmp")};
    if (!TemporaryFunction) {
        throw std::runtime_error("failed to find temp function");
    }

    llvm::ValueToValueMapTy VMap{};
    for (size_t I{0}; I < ArgumentValues.size(); I++) {
        VMap[TemporaryFunction->getArg(I)] = ArgumentValues[I];
    }

    for (auto& BasicBlock : *TemporaryFunction) {
        for (auto& It : BasicBlock) {
            if (It.isTerminator()) continue;
            llvm::Instruction* Cloned{It.clone()};
            llvm::RemapInstruction(Cloned, VMap, llvm::RF_NoModuleLevelChanges | llvm::RF_IgnoreMissingLocals);
            Builder.Insert(Cloned);
        }
    }
    return nullptr;
}