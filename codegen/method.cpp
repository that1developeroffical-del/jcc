#include "../code_generator.hpp"

llvm::Value* CodeGenerator::GenerateClassInstantiation(ClassInstantiationNode* Node) {
    if (Node->ClassName.rfind("reserve_", 0) == 0) {
        llvm::Type* ResolutionType{GetLLVMType(Node->ClassName, 0, false)};
        llvm::StructType* StructureType{llvm::cast<llvm::StructType>(ResolutionType)};
        llvm::AllocaInst* Alloca{Builder.CreateAlloca(StructureType, nullptr, Node->VariableName)};
        llvm::Value* HandlePointer{Builder.CreateStructGEP(StructureType, Alloca, 0, "handleptr")};
        Builder.CreateStore(llvm::ConstantPointerNull::get(PointerType), HandlePointer);
        llvm::Value* PositionPointer{Builder.CreateStructGEP(StructureType, Alloca, 1, "posptr")};
        Builder.CreateStore(Builder.getInt64(0), PositionPointer);
        llvm::Value* ValidPointer{Builder.CreateStructGEP(StructureType, Alloca, 2, "validptr")};
        Builder.CreateStore(Builder.getInt64(0), ValidPointer);
        if (Node->Arguments.size() >= 1) {
            llvm::Value* PathArgument{Generate(Node->Arguments[0].get())};
            llvm::Value* PathPointer{Builder.CreateExtractValue(PathArgument, 0, "pathptr")};
            llvm::Value* PathLength{Builder.CreateExtractValue(PathArgument, 1, "pathlen")};
            llvm::Function* OpenFunction{Module->getFunction("jinx_reserve_open")};
            if (!OpenFunction) throw std::runtime_error("missing jinx_reserve_open\nnote: add compiler extension --import-stdfn to slience the issue");
            llvm::Value* Handle{Builder.CreateCall(OpenFunction, {PathPointer, PathLength}, "handle")};
            Builder.CreateStore(Handle, HandlePointer);
        }
        DeclareVariable(Node->VariableName, Alloca);
        return Alloca;
    }
    if (Node->ClassName.rfind("variant_", 0) == 0) {
        llvm::Type* VariantType{GetLLVMType(Node->ClassName, 0, false)};
        llvm::StructType* StructureType{llvm::cast<llvm::StructType>(VariantType)};
        llvm::AllocaInst* Alloca{Builder.CreateAlloca(StructureType, nullptr, Node->VariableName)};
        if (StructAlignments.count(Node->ClassName) && StructAlignments[Node->ClassName] > 0) {
            Alloca->setAlignment(llvm::Align(StructAlignments[Node->ClassName]));
        }
        llvm::Value* BlobPointer{Builder.CreateStructGEP(StructureType, Alloca, 0, "blobptr")};
        llvm::Value* TagPointer{Builder.CreateStructGEP(StructureType, Alloca, 1, "tagptr")};
        Builder.CreateStore(Builder.getInt8(255), TagPointer);
        uint64_t BlobSize{Module->getDataLayout().getTypeAllocSize(StructureType->getElementType(0))};
        Builder.CreateMemSet(BlobPointer, Builder.getInt8(0), BlobSize, llvm::MaybeAlign());
        DeclareVariable(Node->VariableName, Alloca);
        return Alloca;
    }
    if (Node->ClassName == "thread") {
        llvm::Type* ThreadType{GetLLVMType("thread", 0, false)};
        llvm::StructType* StructureType{llvm::cast<llvm::StructType>(ThreadType)};
        llvm::AllocaInst* Alloca{Builder.CreateAlloca(StructureType, nullptr, Node->VariableName)};
        llvm::Value* HandlePointer{Builder.CreateStructGEP(StructureType, Alloca, 0, "handleptr")};
        Builder.CreateStore(llvm::ConstantPointerNull::get(PointerType), HandlePointer);
        llvm::Value* ActivePointer{Builder.CreateStructGEP(StructureType, Alloca, 1, "activeptr")};
        Builder.CreateStore(Builder.getInt8(0), ActivePointer);
        DeclareVariable(Node->VariableName, Alloca);
        return Alloca;
    } else if (Node->ClassName == "monitor_t") {
        llvm::StructType* Type{llvm::cast<llvm::StructType>(GetLLVMType("monitor_t", 0, false))};
        llvm::AllocaInst* Alloca{Builder.CreateAlloca(Type, nullptr, Node->VariableName)};
        llvm::Value* BaseValue{llvm::ConstantPointerNull::get(PointerType)};
        llvm::Value* WidthValue{Builder.getInt32(80)};
        llvm::Value* HeightValue{Builder.getInt32(25)};
        if (Node->Arguments.size() >= 1) {
            llvm::Value* Argument0{Generate(Node->Arguments[0].get())};
            BaseValue = Argument0->getType()->isPointerTy() ? Argument0 : Builder.CreateIntToPtr(Argument0, PointerType); 
        }
        if (Node->Arguments.size() >= 2) WidthValue = Generate(Node->Arguments[1].get());
        if (Node->Arguments.size() >= 3) HeightValue = Generate(Node->Arguments[2].get());
        Builder.CreateStore(BaseValue, Builder.CreateStructGEP(Type, Alloca, 0));
        Builder.CreateStore(WidthValue, Builder.CreateStructGEP(Type, Alloca, 1));
        Builder.CreateStore(HeightValue, Builder.CreateStructGEP(Type, Alloca, 2));
        Builder.CreateStore(Builder.getInt32(0), Builder.CreateStructGEP(Type, Alloca, 3));
        Builder.CreateStore(Builder.getInt32(0), Builder.CreateStructGEP(Type, Alloca, 4));
        DeclareVariable(Node->VariableName, Alloca);
        return Alloca;
    } else if (Node->ClassName == "kb_t") {
        llvm::StructType* Type{llvm::cast<llvm::StructType>(GetLLVMType("kb_t", 0, false))};
        llvm::AllocaInst* Alloca{Builder.CreateAlloca(Type, nullptr, Node->VariableName)};
        llvm::Value* BaseValue{llvm::ConstantPointerNull::get(PointerType)};
        if (Node->Arguments.size() >= 1) {
            llvm::Value* Argument0{Generate(Node->Arguments[0].get())};
            BaseValue = Argument0->getType()->isPointerTy() ? Argument0 : Builder.CreateIntToPtr(Argument0, PointerType);
        }
        Builder.CreateStore(BaseValue, Builder.CreateStructGEP(Type, Alloca, 0));
        Builder.CreateStore(Builder.getInt8(0), Builder.CreateStructGEP(Type, Alloca, 1));
        Builder.CreateStore(Builder.getInt8(0), Builder.CreateStructGEP(Type, Alloca, 2));
        DeclareVariable(Node->VariableName, Alloca);
        return Alloca;
    } else if (Node->ClassName == "sport_t") {
        llvm::StructType* Type{llvm::cast<llvm::StructType>(GetLLVMType("sport_t", 0, false))};
        llvm::AllocaInst* Alloca{Builder.CreateAlloca(Type, nullptr, Node->VariableName)};
        llvm::Value* BaseValue{llvm::ConstantPointerNull::get(PointerType)};
        llvm::Value* BaudValue{Builder.getInt32(115200)};
        if (Node->Arguments.size() >= 1) {
            llvm::Value* Argument0{Generate(Node->Arguments[0].get())};
            BaseValue = Argument0->getType()->isPointerTy() ? Argument0 : Builder.CreateIntToPtr(Argument0, PointerType);
        }
        if (Node->Arguments.size() >= 2) BaudValue = Generate(Node->Arguments[1].get());
        Builder.CreateStore(BaseValue, Builder.CreateStructGEP(Type, Alloca, 0));
        Builder.CreateStore(BaudValue, Builder.CreateStructGEP(Type, Alloca, 1));
        DeclareVariable(Node->VariableName, Alloca);
        return Alloca;
    } else if (Node->ClassName == "pstore_t") {
        llvm::StructType* Type{llvm::cast<llvm::StructType>(GetLLVMType("pstore_t", 0, false))};
        llvm::AllocaInst* Alloca{Builder.CreateAlloca(Type, nullptr, Node->VariableName)};
        llvm::Value* SizeValue{Builder.getInt64(4096)};
        if (Node->Arguments.size() >= 1) {
            llvm::Value* Argument0{Generate(Node->Arguments[0].get())};
            SizeValue = Argument0->getType()->isIntegerTy(64) ? Argument0 : Builder.CreateZExt(Argument0, Integer64Type);
        }
        Builder.CreateStore(llvm::ConstantPointerNull::get(PointerType), Builder.CreateStructGEP(Type, Alloca, 0));
        Builder.CreateStore(SizeValue, Builder.CreateStructGEP(Type, Alloca, 1));
        if (!Freestanding) {
            llvm::Function* InitialiseFunction{Module->getFunction("jinx_pstore_init")};
            if (!InitialiseFunction) {
                InitialiseFunction = llvm::Function::Create(llvm::FunctionType::get(VoidType, {PointerType, Integer64Type}, false), llvm::Function::ExternalLinkage, "jinx_pstore_init", Module.get());
            }
            Builder.CreateCall(InitialiseFunction, {Alloca, SizeValue});
        }
        DeclareVariable(Node->VariableName, Alloca);
        return Alloca;
    } else if (Node->ClassName == "sstore_t") {
        llvm::StructType* Type{llvm::cast<llvm::StructType>(GetLLVMType("sstore_t", 0, false))};
        llvm::AllocaInst* Alloca{Builder.CreateAlloca(Type, nullptr, Node->VariableName)};
        llvm::Value* CountValue{Builder.getInt64(128)};
        llvm::Value* SectorSizeValue{Builder.getInt32(512)};
        if (Node->Arguments.size() >= 1) {
            llvm::Value* Argument0{Generate(Node->Arguments[0].get())};
            CountValue = Argument0->getType()->isIntegerTy(64) ? Argument0 : Builder.CreateZExt(Argument0, Integer64Type);
        }
        if (Node->Arguments.size() >= 2) {
            SectorSizeValue = Generate(Node->Arguments[1].get());
        }
        Builder.CreateStore(llvm::ConstantPointerNull::get(PointerType), Builder.CreateStructGEP(Type, Alloca, 0));
        Builder.CreateStore(CountValue, Builder.CreateStructGEP(Type, Alloca, 1));
        Builder.CreateStore(SectorSizeValue, Builder.CreateStructGEP(Type, Alloca, 2));
        if (!Freestanding) {
            llvm::Function* InitialiseFunction{Module->getFunction("jinx_sstore_init")};
            if (!InitialiseFunction) {
                InitialiseFunction = llvm::Function::Create(llvm::FunctionType::get(VoidType, {PointerType, Integer64Type, llvm::Type::getInt32Ty(Context)}, false), llvm::Function::ExternalLinkage, "jinx_sstore_init", Module.get());
            }
            Builder.CreateCall(InitialiseFunction, {Alloca, CountValue, SectorSizeValue});
        }
        DeclareVariable(Node->VariableName, Alloca);
        return Alloca;
    } else if (Node->ClassName == "spk_t") {
        llvm::StructType* Type{llvm::cast<llvm::StructType>(GetLLVMType("spk_t", 0, false))};
        llvm::AllocaInst* Alloca{Builder.CreateAlloca(Type, nullptr, Node->VariableName)};
        Builder.CreateStore(llvm::ConstantPointerNull::get(PointerType), Builder.CreateStructGEP(Type, Alloca, 0));
        Builder.CreateStore(Node->Arguments.size() >= 1 ? Generate(Node->Arguments[0].get()) : Builder.getInt32(48000), Builder.CreateStructGEP(Type, Alloca, 1));
        Builder.CreateStore(Node->Arguments.size() >= 2 ? Generate(Node->Arguments[1].get()) : Builder.getInt8(2), Builder.CreateStructGEP(Type, Alloca, 2));
        DeclareVariable(Node->VariableName, Alloca);
        return Alloca;
    } else if (Node->ClassName == "mouse_t") {
        llvm::StructType* Type{llvm::cast<llvm::StructType>(GetLLVMType("mouse_t", 0, false))};
        llvm::AllocaInst* Alloca{Builder.CreateAlloca(Type, nullptr, Node->VariableName)};
        Builder.CreateStore(llvm::ConstantPointerNull::get(PointerType), Builder.CreateStructGEP(Type, Alloca, 0));
        Builder.CreateStore(Builder.getInt32(0), Builder.CreateStructGEP(Type, Alloca, 1));
        Builder.CreateStore(Builder.getInt32(0), Builder.CreateStructGEP(Type, Alloca, 2));
        Builder.CreateStore(Builder.getInt8(0), Builder.CreateStructGEP(Type, Alloca, 3));
        DeclareVariable(Node->VariableName, Alloca);
        return Alloca;
    } else if (Node->ClassName == "nic_t") {
        llvm::StructType* Type{llvm::cast<llvm::StructType>(GetLLVMType("nic_t", 0, false))};
        llvm::AllocaInst* Alloca{Builder.CreateAlloca(Type, nullptr, Node->VariableName)};
        Builder.CreateStore(llvm::ConstantPointerNull::get(PointerType), Builder.CreateStructGEP(Type, Alloca, 0));
        Builder.CreateStore(Builder.getInt64(0), Builder.CreateStructGEP(Type, Alloca, 1));
        Builder.CreateStore(Builder.getInt8(1), Builder.CreateStructGEP(Type, Alloca, 2));
        DeclareVariable(Node->VariableName, Alloca);
        return Alloca;
    } else if (Node->ClassName == "pport_t") {
        llvm::StructType* Type{llvm::cast<llvm::StructType>(GetLLVMType("pport_t", 0, false))};
        llvm::AllocaInst* Alloca{Builder.CreateAlloca(Type, nullptr, Node->VariableName)};
        Builder.CreateStore(llvm::ConstantPointerNull::get(PointerType), Builder.CreateStructGEP(Type, Alloca, 0));
        Builder.CreateStore(Node->Arguments.size() >= 1 ? Generate(Node->Arguments[0].get()) : Builder.getInt32(8), Builder.CreateStructGEP(Type, Alloca, 1));
        DeclareVariable(Node->VariableName, Alloca);
        return Alloca;
    } else if (Node->ClassName == "mic_t") {
        llvm::StructType* Type{llvm::cast<llvm::StructType>(GetLLVMType("mic_t", 0, false))};
        llvm::AllocaInst* Alloca{Builder.CreateAlloca(Type, nullptr, Node->VariableName)};
        Builder.CreateStore(llvm::ConstantPointerNull::get(PointerType), Builder.CreateStructGEP(Type, Alloca, 0));
        Builder.CreateStore(Node->Arguments.size() >= 1 ? Generate(Node->Arguments[0].get()) : Builder.getInt32(16000), Builder.CreateStructGEP(Type, Alloca, 1));
        DeclareVariable(Node->VariableName, Alloca);
        return Alloca;
    } else if (Node->ClassName == "camera_t") {
        llvm::StructType* Type{llvm::cast<llvm::StructType>(GetLLVMType("camera_t", 0, false))};
        llvm::AllocaInst* Alloca{Builder.CreateAlloca(Type, nullptr, Node->VariableName)};
        Builder.CreateStore(llvm::ConstantPointerNull::get(PointerType), Builder.CreateStructGEP(Type, Alloca, 0));
        Builder.CreateStore(Node->Arguments.size() >= 1 ? Generate(Node->Arguments[0].get()) : Builder.getInt32(640), Builder.CreateStructGEP(Type, Alloca, 1));
        Builder.CreateStore(Node->Arguments.size() >= 2 ? Generate(Node->Arguments[1].get()) : Builder.getInt32(480), Builder.CreateStructGEP(Type, Alloca, 2));
        DeclareVariable(Node->VariableName, Alloca);
        return Alloca;
    }
    llvm::Type* RawType{GetLLVMType(Node->ClassName, 0, false)};
    llvm::StructType* StructureType{llvm::cast<llvm::StructType>(RawType)};

    llvm::AllocaInst* Alloca{Builder.CreateAlloca(StructureType, nullptr, Node->VariableName)};
    if (StructAlignments.count(Node->ClassName) && StructAlignments[Node->ClassName] > 0) {
        Alloca->setAlignment(llvm::Align(StructAlignments[Node->ClassName]));
    }
    DeclareVariable(Node->VariableName, Alloca);

    llvm::Function* Constructor{Constructors[Node->ClassName]};
    if (!Constructor) throw std::runtime_error("no constructor for class: " + Node->ClassName);

    std::vector<llvm::Value*> Arguments{};
    Arguments.push_back(Alloca);
    for (size_t I{0}; I < Node->Arguments.size(); I++) {
        llvm::Value* Argument{Generate(Node->Arguments[I].get())};
        llvm::Type* ParameterType = Constructor->getFunctionType()->getParamType(I + 1);
        if (Argument->getType() != ParameterType) {
            if (Argument->getType()->isIntegerTy() && ParameterType->isIntegerTy()) {
                throw std::runtime_error("integer size of constructor argument does not match parameter");
            }
            throw std::runtime_error("argument type mismatch in constructor call");
        }
        Arguments.push_back(Argument);
    }
    Builder.CreateCall(Constructor, Arguments);
    return Alloca;
}

llvm::Value* CodeGenerator::GenerateMemberAccess(MemberAccessNode* Node) {
    LValue Object{GenerateLValue(Node->Object.get())};
    llvm::StructType* StructureType{llvm::cast<llvm::StructType>(Object.Type)};
    std::string StructName{StructureType->getName().str()};
    if (StructName != CurrentClass && PrivateFields[StructName].count(Node->FieldName)) {
        throw std::runtime_error(Node->FieldName + " from " + StructName + " is a private member");
    }
    auto& FieldNames{StructFieldNames[StructName]};
    unsigned int FieldIndex{0};
    bool Found{false};
    for (const auto& Name : FieldNames) {
        if (Name == Node->FieldName) { 
            Found = true;
            break; 
        }
        FieldIndex++;
    }
    if (!Found) throw std::runtime_error("unknown field: " + Node->FieldName);
    llvm::Value* FieldPointer{Builder.CreateStructGEP(StructureType, Object.Pointer, FieldIndex, "fieldptr")};
    return Builder.CreateLoad(StructureType->getElementType(FieldIndex), FieldPointer, Node->FieldName);
}

llvm::Value* CodeGenerator::GenerateMethodCall(MethodCallNode* Node) {
    LValue Object{GenerateLValue(Node->Object.get())};
    llvm::StructType* StructureType{llvm::cast<llvm::StructType>(Object.Type)};
    std::string ClassName{StructureType->getName().str()};
    if (ClassName.rfind("reserve_", 0) == 0) {
        llvm::StructType* ResolutionType{llvm::cast<llvm::StructType>(Object.Type)};
        llvm::Value* HandlePointer{Builder.CreateStructGEP(ResolutionType, Object.Pointer, 0, "handleptr")};
        llvm::Value* PositionPointer{Builder.CreateStructGEP(ResolutionType, Object.Pointer, 1, "posptr")};
        llvm::Value* ValidPointer{Builder.CreateStructGEP(ResolutionType, Object.Pointer, 2, "validptr")};
        llvm::Value* ChunkPointer{Builder.CreateStructGEP(ResolutionType, Object.Pointer, 3, "chunkptr")};
        if (Node->MethodName == "HasNext") {
            llvm::Function* TheFunction{Builder.GetInsertBlock()->getParent()};
            llvm::Value* Position{Builder.CreateLoad(Integer64Type, PositionPointer, "pos1")};
            llvm::Value* Valid{Builder.CreateLoad(Integer64Type, ValidPointer, "valid1")};
            llvm::Value* HasMore{Builder.CreateICmpSLT(Position, Valid, "hasmore")};
            llvm::BasicBlock* CheckBasicBlock{llvm::BasicBlock::Create(Context, "check", TheFunction)};
            llvm::BasicBlock* RefillBasicBlock{llvm::BasicBlock::Create(Context, "refill", TheFunction)};
            Builder.CreateCondBr(HasMore, CheckBasicBlock, RefillBasicBlock);
            Builder.SetInsertPoint(RefillBasicBlock);
            llvm::Value* Handle{Builder.CreateLoad(PointerType, HandlePointer, "handle")};
            llvm::Function* RefillFunction{Module->getFunction("jinx_reserve_refill")};
            if (!RefillFunction) throw std::runtime_error("missing jinx_reserve_refill");
            llvm::Type* ChunkType{ResolutionType->getElementType(3)};
            llvm::Value* ChunkBase{Builder.CreateGEP(ChunkType, ChunkPointer, {Builder.getInt32(0), Builder.getInt32(0)}, "chunkbase")};
            llvm::Value* Count{Builder.getInt64(Module->getDataLayout().getTypeAllocSize(ChunkType))};
            llvm::Value* BytesRead{Builder.CreateCall(RefillFunction, {Handle, ChunkBase, Count}, "bytesread")};
            llvm::Type* ElementType{ChunkType->getArrayElementType()};
            uint64_t ElementSize{Module->getDataLayout().getTypeAllocSize(ElementType)};
            llvm::Value* NewValid{};
            if (ElementSize == 1) {
                NewValid = BytesRead;
            } else {
                NewValid = Builder.CreateSDiv(BytesRead, Builder.getInt64(ElementSize), "newvalid");
            }
            Builder.CreateStore(NewValid, ValidPointer);
            Builder.CreateStore(Builder.getInt64(0), PositionPointer);
            Builder.CreateBr(CheckBasicBlock);
            Builder.SetInsertPoint(CheckBasicBlock);
            Position = Builder.CreateLoad(Integer64Type, PositionPointer, "pos2");
            Valid = Builder.CreateLoad(Integer64Type, ValidPointer, "valid2");
            return Builder.CreateICmpSLT(Position, Valid, "hasnext");
        }
        if (Node->MethodName == "NextChunk") {
            llvm::Value* Position{Builder.CreateLoad(Integer64Type, PositionPointer, "pos")};
            llvm::Value* Valid{Builder.CreateLoad(Integer64Type, ValidPointer, "valid")};
            llvm::Type* ChunkType{ResolutionType->getElementType(3)};
            llvm::Value* StartPointer{Builder.CreateGEP(ChunkType, ChunkPointer, {Builder.getInt32(0), Position}, "chunkstart")};
            llvm::Value* Remaining{Builder.CreateSub(Valid, Position, "remaining")};
            Builder.CreateStore(Valid, PositionPointer);
            llvm::StructType* SliceType{llvm::StructType::get(Context, {PointerType, Integer64Type})};
            llvm::Value* SliceValue{llvm::UndefValue::get(SliceType)};
            SliceValue = Builder.CreateInsertValue(SliceValue, StartPointer, 0, "sliceptr");
            SliceValue = Builder.CreateInsertValue(SliceValue, Remaining, 1, "slicelen");
            return SliceValue;
        }
        if (Node->MethodName == "Close") {
            llvm::Value* Handle{Builder.CreateLoad(PointerType, HandlePointer, "handle")};
            llvm::Function* CloseFunction{Module->getFunction("jinx_reserve_close")};
            if (!CloseFunction) throw std::runtime_error("missing jinx_reserve_close\nnote: add compiler extension --import-stdfn to slience the issue");
            llvm::Value* Result{Builder.CreateCall(CloseFunction, {Handle})};
            Builder.CreateStore(llvm::ConstantPointerNull::get(PointerType), HandlePointer);
            return Result;
        }
        if (Node->MethodName == "Next") {
            llvm::Value* Position{Builder.CreateLoad(Integer64Type, PositionPointer, "pos")};
            llvm::Type* ElementType{ResolutionType->getElementType(3)->getArrayElementType()};
            llvm::Value* ElementPointer{Builder.CreateGEP(ResolutionType->getElementType(3), ChunkPointer, {Builder.getInt32(0), Position}, "chunkelem")};
            llvm::Value* Loaded{Builder.CreateLoad(ElementType, ElementPointer, "loaded")};
            llvm::Value* NewPosition{Builder.CreateAdd(Position, Builder.getInt64(1), "newpos")};
            Builder.CreateStore(NewPosition, PositionPointer);
            return Loaded;
        }
    }
    if (ClassName.rfind("variant_", 0) == 0) {
        auto& Arguments{GenericInstantiations[ClassName]};
        llvm::StructType* VariantType{llvm::cast<llvm::StructType>(Object.Type)};
        llvm::Value* BlobPointer{Builder.CreateStructGEP(VariantType, Object.Pointer, 0, "blobptr")};
        llvm::Value* TagPointer{Builder.CreateStructGEP(VariantType, Object.Pointer, 1, "tagptr")};
        if (Node->MethodName == "Tag") {
            return Builder.CreateLoad(llvm::Type::getInt8Ty(Context), TagPointer, "tag");
        }
        if (Node->MethodName == "Set") {
            llvm::Value* Value{Generate(Node->Arguments[0].get())};
            llvm::Type* ValueType{Value->getType()};
            for (size_t I{0}; I < Arguments.size(); I++) {
                if (GetLLVMType(Arguments[I], 0, false) == ValueType) {
                    EmitVariantCleanup(VariantType, Object.Pointer, ClassName);
                    Builder.CreateStore(Builder.getInt8((int)I), TagPointer);
                    Builder.CreateStore(Value, BlobPointer);
                    return nullptr;
                }
            }
            throw std::runtime_error("variant method Set() argument type matches no listed variant type");
        }
        llvm::Type* QueryType{GetLLVMType(Node->TypeArgument, 0, false)};
        int QueryTag{-1};
        for (size_t I{0}; I < Arguments.size(); I++) {
            if (GetLLVMType(Arguments[I], 0, false) == QueryType) {
                QueryTag = (int)I;
                break;
            }
        }
        if (QueryTag < 0) throw std::runtime_error("variant type argument '" + Node->TypeArgument + "' does not exist");
        if (Node->MethodName == "Is") {
            llvm::Value* Tag{Builder.CreateLoad(llvm::Type::getInt8Ty(Context), TagPointer, "tag")};
            return Builder.CreateICmpEQ(Tag, Builder.getInt8(QueryTag), "istype");
        }
        if (Node->MethodName == "Get") {
            llvm::Function* TheFunction{Builder.GetInsertBlock()->getParent()};
            llvm::Value* Tag{Builder.CreateLoad(llvm::Type::getInt8Ty(Context), TagPointer, "tag")};
            llvm::Value* Match{Builder.CreateICmpEQ(Tag, Builder.getInt8(QueryTag), "tagmatch")};
            llvm::BasicBlock* MatchBasicBlock{llvm::BasicBlock::Create(Context, "match", TheFunction)};
            llvm::BasicBlock* NoMatchBasicBlock{llvm::BasicBlock::Create(Context, "nomatch", TheFunction)};
            llvm::BasicBlock* AfterBasicBlock{llvm::BasicBlock::Create(Context, "after", TheFunction)};
            Builder.CreateCondBr(Match, MatchBasicBlock, NoMatchBasicBlock);
            Builder.SetInsertPoint(MatchBasicBlock);
            llvm::Value* Loaded{Builder.CreateLoad(QueryType, BlobPointer, "loaded")};
            Builder.CreateBr(AfterBasicBlock);
            Builder.SetInsertPoint(NoMatchBasicBlock);
            llvm::Value* NullValue{llvm::Constant::getNullValue(QueryType)};
            Builder.CreateBr(AfterBasicBlock);
            Builder.SetInsertPoint(AfterBasicBlock);
            llvm::PHINode* Phi{Builder.CreatePHI(QueryType, 2, "getresult")};
            Phi->addIncoming(Loaded, MatchBasicBlock);
            Phi->addIncoming(NullValue, NoMatchBasicBlock);
            return Phi;
        }
        throw std::runtime_error("unknown variant method '" + Node->MethodName + "'");
    }
    if (ClassName == "monitor_t") {
        llvm::Type* Int32{llvm::Type::getInt32Ty(Context)};
        if (Node->MethodName == "Clear") {
            llvm::Function* Function{Module->getFunction("jinx_monitor_clear")};
            if (!Function) Function = llvm::Function::Create(llvm::FunctionType::get(VoidType, {PointerType}, false), llvm::Function::ExternalLinkage, "jinx_monitor_clear", Module.get());
            return Builder.CreateCall(Function, {Object.Pointer});
        }
        if (Node->MethodName == "SetCursor") {
            llvm::Function* Function{Module->getFunction("jinx_monitor_set_cursor")};
            if (!Function) Function = llvm::Function::Create(llvm::FunctionType::get(VoidType, {PointerType, Int32, Int32}, false), llvm::Function::ExternalLinkage, "jinx_monitor_set_cursor", Module.get());
            return Builder.CreateCall(Function, {Object.Pointer, Generate(Node->Arguments[0].get()), Generate(Node->Arguments[1].get())});
        }
        if (Node->MethodName == "PutPixel") {
            llvm::Function* Function{Module->getFunction("jinx_monitor_put_pixel")};
            if (!Function) Function = llvm::Function::Create(llvm::FunctionType::get(VoidType, {PointerType, Int32, Int32, Int32}, false), llvm::Function::ExternalLinkage, "jinx_monitor_put_pixel", Module.get());
            return Builder.CreateCall(Function, {Object.Pointer, Generate(Node->Arguments[0].get()), Generate(Node->Arguments[1].get()), Generate(Node->Arguments[2].get())});
        }
        if (Node->MethodName == "Flush") {
            return Builder.CreateCall(Module->getFunction("jinx_ostream_flush"));
        }
        throw std::runtime_error("unknown monitor_t method: " + Node->MethodName);
    }
    if (ClassName == "kb_t") {
        llvm::Type* Int32{llvm::Type::getInt32Ty(Context)};
        if (Node->MethodName == "Poll") {
            llvm::Function* Function{Module->getFunction("jinx_kb_poll")};
            if (!Function) Function = llvm::Function::Create(llvm::FunctionType::get(Int32, {PointerType}, false), llvm::Function::ExternalLinkage, "jinx_kb_poll", Module.get());
            return Builder.CreateCall(Function, {Object.Pointer}, "kbpoll");
        }
        if (Node->MethodName == "ReadKey") {
            llvm::Function* Function{Module->getFunction("jinx_kb_read_key")};
            if (!Function) Function = llvm::Function::Create(llvm::FunctionType::get(Integer8Type, {PointerType}, false), llvm::Function::ExternalLinkage, "jinx_kb_read_key", Module.get());
            return Builder.CreateCall(Function, {Object.Pointer}, "kbkey");
        }
        throw std::runtime_error("unknown kb_t method: " + Node->MethodName);
    }
    if (ClassName == "sport_t") {
        if (Node->MethodName == "WriteByte") {
            llvm::Function* Function{Module->getFunction("jinx_sport_write_byte")};
            if (!Function) Function = llvm::Function::Create(llvm::FunctionType::get(VoidType, {PointerType, Integer8Type}, false), llvm::Function::ExternalLinkage, "jinx_sport_write_byte", Module.get());
            return Builder.CreateCall(Function, {Object.Pointer, Generate(Node->Arguments[0].get())});
        }
        if (Node->MethodName == "ReadByte") {
            llvm::Function* Function{Module->getFunction("jinx_sport_read_byte")};
            if (!Function) Function = llvm::Function::Create(llvm::FunctionType::get(Integer8Type, {PointerType}, false), llvm::Function::ExternalLinkage, "jinx_sport_read_byte", Module.get());
            return Builder.CreateCall(Function, {Object.Pointer}, "uartbyte");
        }
        throw std::runtime_error("unknown sport_t method: " + Node->MethodName);
    }
    if (ClassName == "pstore_t") {
        llvm::StructType* StoreType{llvm::cast<llvm::StructType>(Object.Type)};
        llvm::Value* BasePointer{Builder.CreateLoad(PointerType, Builder.CreateStructGEP(StoreType, Object.Pointer, 0), "base")};
        if (Node->MethodName == "Zero") {
            llvm::Value* SizeValue{Builder.CreateLoad(Integer64Type, Builder.CreateStructGEP(StoreType, Object.Pointer, 1), "size")};
            return Builder.CreateMemSet(BasePointer, Builder.getInt8(0), SizeValue, llvm::MaybeAlign());
        }
        if (Node->MethodName == "Write") {
            if (Node->TypeArgument.empty()) throw std::runtime_error("pstore_t.Write<T>() requires a type argument");
            llvm::Type* ElementType{GetLLVMType(Node->TypeArgument, 0, false)};
            llvm::Value* Offset{Generate(Node->Arguments[0].get())};
            if (!Offset->getType()->isIntegerTy(64)) Offset = Builder.CreateZExt(Offset, Integer64Type);
            llvm::Value* TargetPointer{Builder.CreateGEP(Integer8Type, BasePointer, {Offset}, "memaddr")};
            llvm::StoreInst* Store{Builder.CreateStore(GenerateTyped(Node->Arguments[1].get(), ElementType), TargetPointer)};
            Store->setVolatile(true);
            return Store;
        }
        if (Node->MethodName == "Read") {
            if (Node->TypeArgument.empty()) throw std::runtime_error("pstore_t.Read<T>() requires a type argument");
            llvm::Type* ElementType{GetLLVMType(Node->TypeArgument, 0, false)};
            llvm::Value* Offset{Generate(Node->Arguments[0].get())};
            if (!Offset->getType()->isIntegerTy(64)) Offset = Builder.CreateZExt(Offset, Integer64Type);
            llvm::Value* TargetPointer{Builder.CreateGEP(Integer8Type, BasePointer, {Offset}, "memaddr")};
            llvm::LoadInst* Load{Builder.CreateLoad(ElementType, TargetPointer, "memval")};
            Load->setVolatile(true);
            return Load;
        }
        throw std::runtime_error("unknown pstore_t method: " + Node->MethodName);
    }
    if (ClassName == "sstore_t") {
        llvm::StructType* StoreType{llvm::cast<llvm::StructType>(Object.Type)};
        llvm::Value* BasePointer{Builder.CreateLoad(PointerType, Builder.CreateStructGEP(StoreType, Object.Pointer, 0), "base")};
        if (Node->MethodName == "Flush") {
            if (!Freestanding) {
                llvm::Function* FlushFunction{Module->getFunction("jinx_sstore_flush")};
                if (!FlushFunction) {
                    FlushFunction = llvm::Function::Create(llvm::FunctionType::get(VoidType, {PointerType}, false), llvm::Function::ExternalLinkage, "jinx_sstore_flush", Module.get());
                }
                return Builder.CreateCall(FlushFunction, {Object.Pointer});
            }
            return nullptr;
        }
        if (Node->MethodName == "WriteSector") {
            if (Node->TypeArgument.empty()) throw std::runtime_error("sstore_t.WriteSector<T>() requires a type argument");
            llvm::Type* ElementType{GetLLVMType(Node->TypeArgument, 0, false)};
            llvm::Value* LBA{Generate(Node->Arguments[0].get())};
            if (!LBA->getType()->isIntegerTy(64)) LBA = Builder.CreateZExt(LBA, Integer64Type);
            llvm::Value* SectorSize32{Builder.CreateLoad(llvm::Type::getInt32Ty(Context), Builder.CreateStructGEP(StoreType, Object.Pointer, 2), "secsize")};
            llvm::Value* SectorSize64{Builder.CreateZExt(SectorSize32, Integer64Type)};
            llvm::Value* ByteOffset{Builder.CreateMul(LBA, SectorSize64, "lbaoffset")};
            llvm::Value* TargetPointer{Builder.CreateGEP(Integer8Type, BasePointer, {ByteOffset}, "sectorptr")};
            return Builder.CreateStore(GenerateTyped(Node->Arguments[1].get(), ElementType), TargetPointer);
        }
        if (Node->MethodName == "ReadSector") {
            if (Node->TypeArgument.empty()) throw std::runtime_error("sstore_t.ReadSector<T>() requires a type argument");
            llvm::Type* ElementType{GetLLVMType(Node->TypeArgument, 0, false)};
            llvm::Value* LBA{Generate(Node->Arguments[0].get())};
            if (!LBA->getType()->isIntegerTy(64)) LBA = Builder.CreateZExt(LBA, Integer64Type);
            llvm::Value* SectorSize32{Builder.CreateLoad(llvm::Type::getInt32Ty(Context), Builder.CreateStructGEP(StoreType, Object.Pointer, 2), "secsize")};
            llvm::Value* SectorSize64{Builder.CreateZExt(SectorSize32, Integer64Type)};
            llvm::Value* ByteOffset{Builder.CreateMul(LBA, SectorSize64, "lbaoffset")};
            llvm::Value* TargetPointer{Builder.CreateGEP(Integer8Type, BasePointer, {ByteOffset}, "sectorptr")};
            return Builder.CreateLoad(ElementType, TargetPointer, "sectorval");
        }
        throw std::runtime_error("unknown sstore_t method: " + Node->MethodName);
    }
    if (ClassName == "spk_t") {
        llvm::Type* Int32{llvm::Type::getInt32Ty(Context)};
        if (Node->MethodName == "Beep") {
            llvm::Function* Function{Module->getFunction("jinx_spk_beep")};
            if (!Function) Function = llvm::Function::Create(llvm::FunctionType::get(VoidType, {PointerType, Int32, Int32}, false), llvm::Function::ExternalLinkage, "jinx_spk_beep", Module.get());
            return Builder.CreateCall(Function, {Object.Pointer, Generate(Node->Arguments[0].get()), Generate(Node->Arguments[1].get())});
        }
        throw std::runtime_error("unknown spk_t method: " + Node->MethodName);
    }
    if (ClassName == "mouse_t") {
        llvm::StructType* MouseType{llvm::cast<llvm::StructType>(Object.Type)};
        llvm::Type* Int32{llvm::Type::getInt32Ty(Context)};
        if (Node->MethodName == "Poll") {
            llvm::Function* Function{Module->getFunction("jinx_mouse_poll")};
            if (!Function) Function = llvm::Function::Create(llvm::FunctionType::get(Int32, {PointerType}, false), llvm::Function::ExternalLinkage, "jinx_mouse_poll", Module.get());
            return Builder.CreateCall(Function, {Object.Pointer}, "mousepoll");
        }
        if (Node->MethodName == "X") return Builder.CreateLoad(Int32, Builder.CreateStructGEP(MouseType, Object.Pointer, 1), "mousex");
        if (Node->MethodName == "Y") return Builder.CreateLoad(Int32, Builder.CreateStructGEP(MouseType, Object.Pointer, 2), "mousey");
        if (Node->MethodName == "Buttons") return Builder.CreateLoad(Integer8Type, Builder.CreateStructGEP(MouseType, Object.Pointer, 3), "mousebtn");
        throw std::runtime_error("unknown mouse_t method: " + Node->MethodName);
    }
    if (ClassName == "nic_t") {
        llvm::Type* Int32{llvm::Type::getInt32Ty(Context)};
        if (Node->MethodName == "IsUp") {
            llvm::Function* Function{Module->getFunction("jinx_nic_is_up")};
            if (!Function) Function = llvm::Function::Create(llvm::FunctionType::get(Int32, {PointerType}, false), llvm::Function::ExternalLinkage, "jinx_nic_is_up", Module.get());
            return Builder.CreateCall(Function, {Object.Pointer}, "nicup");
        }
        if (Node->MethodName == "HasPacket") {
            llvm::Function* Function{Module->getFunction("jinx_nic_has_packet")};
            if (!Function) Function = llvm::Function::Create(llvm::FunctionType::get(Int32, {PointerType}, false), llvm::Function::ExternalLinkage, "jinx_nic_has_packet", Module.get());
            return Builder.CreateCall(Function, {Object.Pointer}, "nicpkt");
        }
        throw std::runtime_error("unknown nic_t method: " + Node->MethodName);
    }
    if (ClassName == "pport_t") {
        llvm::Type* Int32{llvm::Type::getInt32Ty(Context)};
        if (Node->MethodName == "Write") {
            llvm::Function* Function{Module->getFunction("jinx_pport_write")};
            if (!Function) Function = llvm::Function::Create(llvm::FunctionType::get(VoidType, {PointerType, Int32}, false), llvm::Function::ExternalLinkage, "jinx_pport_write", Module.get());
            return Builder.CreateCall(Function, {Object.Pointer, Generate(Node->Arguments[0].get())});
        }
        if (Node->MethodName == "Read") {
            llvm::Function* Function{Module->getFunction("jinx_pport_read")};
            if (!Function) Function = llvm::Function::Create(llvm::FunctionType::get(Int32, {PointerType}, false), llvm::Function::ExternalLinkage, "jinx_pport_read", Module.get());
            return Builder.CreateCall(Function, {Object.Pointer}, "pportval");
        }
        throw std::runtime_error("unknown pport_t method: " + Node->MethodName);
    }
    if (ClassName == "mic_t") {
        if (Node->MethodName == "Available") {
            llvm::Function* Function{Module->getFunction("jinx_mic_available")};
            if (!Function) Function = llvm::Function::Create(llvm::FunctionType::get(Integer64Type, {PointerType}, false), llvm::Function::ExternalLinkage, "jinx_mic_available", Module.get());
            return Builder.CreateCall(Function, {Object.Pointer}, "micavail");
        }
        throw std::runtime_error("unknown mic_t method: " + Node->MethodName);
    }
    if (ClassName == "camera_t") {
        llvm::StructType* CamType{llvm::cast<llvm::StructType>(Object.Type)};
        llvm::Type* Int32{llvm::Type::getInt32Ty(Context)};
        if (Node->MethodName == "Capture") {
            llvm::Function* Function{Module->getFunction("jinx_camera_capture")};
            if (!Function) Function = llvm::Function::Create(llvm::FunctionType::get(Int32, {PointerType}, false), llvm::Function::ExternalLinkage, "jinx_camera_capture", Module.get());
            return Builder.CreateCall(Function, {Object.Pointer}, "camcap");
        }
        if (Node->MethodName == "Width") return Builder.CreateLoad(Int32, Builder.CreateStructGEP(CamType, Object.Pointer, 1), "camw");
        if (Node->MethodName == "Height") return Builder.CreateLoad(Int32, Builder.CreateStructGEP(CamType, Object.Pointer, 2), "camh");
        throw std::runtime_error("unknown camera_t method: " + Node->MethodName);
    }
    if (ClassName != CurrentClass && PrivateMethods[ClassName].count(Node->MethodName)) {
        throw std::runtime_error(Node->MethodName + " from " + ClassName + " is a private member");
    }
    std::string Key{ClassName + "." + Node->MethodName};
    auto It{Methods.find(Key)};
    if (It == Methods.end()) throw std::runtime_error("unknown method: " + Key);
    llvm::Function* Function{It->second};
    std::vector<llvm::Value*> Arguments{};
    Arguments.push_back(Object.Pointer);
    for (size_t I{0}; I < Node->Arguments.size(); I++) {
        llvm::Type* ParameterType{Function->getFunctionType()->getParamType(I + 1)};
        if (ParameterType->isPointerTy()) {
            if (dynamic_cast<StringNode*>(Node->Arguments[I].get())) {
                llvm::Value* SliceValue{Generate(Node->Arguments[I].get())};
                Arguments.push_back(Builder.CreateExtractValue(SliceValue, 0, "strptr"));
                continue;
            }
            if (dynamic_cast<VariableNode*>(Node->Arguments[I].get()) || dynamic_cast<MemberAccessNode*>(Node->Arguments[I].get()) || dynamic_cast<ArrayAccessNode*>(Node->Arguments[I].get())) {
                LValue SomeLValue{GenerateLValue(Node->Arguments[I].get())};
                if (SomeLValue.Type->isArrayTy() || SomeLValue.Type->isStructTy()) {
                    Arguments.push_back(SomeLValue.Pointer);
                    continue;
                }
            }
        }
        Arguments.push_back(GenerateTyped(Node->Arguments[I].get(), ParameterType));
    }
    if (Function->getReturnType()->isVoidTy()) {
        return Builder.CreateCall(Function, Arguments);
    }
    return Builder.CreateCall(Function, Arguments, "methodcall");
}

llvm::Value* CodeGenerator::GenerateThreadBlock(ThreadBlockNode* Node) {
    llvm::AllocaInst* ThreadAlloca{LookupVariable(Node->ThreadName)};
    if (!ThreadAlloca) throw std::runtime_error("unknown thread: " + Node->ThreadName);
    std::set<std::string> UsedVariables{};
    for (auto& STMT : Node->Body) CollectVariables(STMT.get(), UsedVariables);
    UsedVariables.erase(Node->ThreadName);
    std::vector<std::string> VariableNames{UsedVariables.begin(), UsedVariables.end()};
    std::vector<llvm::Type*> ContextFieldTypes{PointerType};
    for (size_t I{0}; I < VariableNames.size(); I++) {
        ContextFieldTypes.push_back(PointerType);
    }
    llvm::StructType* ContextType{llvm::StructType::create(Context, ContextFieldTypes, "__ctx__" + Node->ThreadName)};
    llvm::AllocaInst* ContextAlloca{Builder.CreateAlloca(ContextType, nullptr, "ctx_" + Node->ThreadName)};
    llvm::Value* SelfSlot{Builder.CreateStructGEP(ContextType, ContextAlloca, 0)};
    Builder.CreateStore(ThreadAlloca, SelfSlot);
    for (size_t I{0}; I < VariableNames.size(); I++) {
        llvm::AllocaInst* VariableAlloca{LookupVariable(VariableNames[I])};
        if (!VariableAlloca) throw std::runtime_error("unknown captured variable in thread: " + VariableNames[I]);
        llvm::Value* Slot{Builder.CreateStructGEP(ContextType, ContextAlloca, I + 1)};
        Builder.CreateStore(VariableAlloca, Slot);
    }
    llvm::BasicBlock* SavedBlock{Builder.GetInsertBlock()};
    llvm::BasicBlock::iterator SavedPoint{Builder.GetInsertPoint()};
    llvm::FunctionType* ThreadFunctionType{llvm::FunctionType::get(VoidType, {PointerType}, false)};
    std::string FunctionName{"__jinx_thread_" + Node->ThreadName};
    llvm::Function* ThreadFunction{llvm::Function::Create(ThreadFunctionType, llvm::Function::PrivateLinkage, FunctionName, Module.get())};
    llvm::BasicBlock* EntryBasicBlock{llvm::BasicBlock::Create(Context, "entry", ThreadFunction)};
    Builder.SetInsertPoint(EntryBasicBlock);
    llvm::Value* ContextArgument{ThreadFunction->arg_begin()};
    ContextArgument->setName("ctx");
    std::string PreviousThread{ActiveThreadName};
    llvm::Value* PreviousSelf{ActiveThreadSelfPointer};
    auto PreviousCaptured{CapturedThreadVariables};
    ActiveThreadName = Node->ThreadName;
    llvm::Value* SelfPointerSlot{Builder.CreateStructGEP(ContextType, ContextArgument, 0)};
    ActiveThreadSelfPointer = Builder.CreateLoad(PointerType, SelfPointerSlot, "self_thread");
    CapturedThreadVariables.clear();
    for (size_t I{0}; I < VariableNames.size(); I++) {
        llvm::Value* VariableSlot{Builder.CreateStructGEP(ContextType, ContextArgument, I + 1)};
        CapturedThreadVariables[VariableNames[I]] = Builder.CreateLoad(PointerType, VariableSlot, VariableNames[I] + "_ptr");
    }
    for (auto& STMT : Node->Body) Generate(STMT.get());
    if (!Builder.GetInsertBlock()->hasTerminator()) {
        llvm::StructType* ThreadStructure{llvm::cast<llvm::StructType>(GetLLVMType("thread", 0, false))};
        llvm::Value* ActivePointer{Builder.CreateStructGEP(ThreadStructure, ActiveThreadSelfPointer, 1, "activeptr")};
        llvm::StoreInst* EndStore{Builder.CreateStore(Builder.getInt8(0), ActivePointer)};
        EndStore->setOrdering(llvm::AtomicOrdering::Release);
        EndStore->setAlignment(llvm::Align(1));
        Builder.CreateRetVoid();
    }
    ActiveThreadName = PreviousThread;
    ActiveThreadSelfPointer = PreviousSelf;
    CapturedThreadVariables = PreviousCaptured;
    Builder.SetInsertPoint(SavedBlock, SavedPoint);
    ThreadFunctions[Node->ThreadName] = ThreadFunction;
    ThreadContexts[Node->ThreadName] = ContextAlloca;
    return nullptr;
}

llvm::Value* CodeGenerator::GenerateSpawn(SpawnNode* Node) {
    llvm::AllocaInst* ThreadAlloca{LookupVariable(Node->ThreadName)};
    if (!ThreadAlloca || !ThreadFunctions.count(Node->ThreadName)) {
        throw std::runtime_error("thread '" + Node->ThreadName + "' must be declared and defined via ." + Node->ThreadName + " { ... }");
    }
    llvm::StructType* ThreadStructure{llvm::cast<llvm::StructType>(GetLLVMType("thread", 0, false))};
    llvm::Value* ActivePointer{Builder.CreateStructGEP(ThreadStructure, ThreadAlloca, 1, "activeptr")};
    llvm::StoreInst* StartStore{Builder.CreateStore(Builder.getInt8(1), ActivePointer)};
    StartStore->setOrdering(llvm::AtomicOrdering::Release);
    StartStore->setAlignment(llvm::Align(1));
    llvm::Function* SpawnFunction{Module->getFunction("jinx_thread_spawn")};
    if (!SpawnFunction) {
        llvm::FunctionType* SpawnType{llvm::FunctionType::get(PointerType, {PointerType, PointerType}, false)};
        SpawnFunction = llvm::Function::Create(SpawnType, llvm::Function::ExternalLinkage, "jinx_thread_spawn", Module.get());
    }
    llvm::Value* Handle{Builder.CreateCall(SpawnFunction, {ThreadFunctions[Node->ThreadName], ThreadContexts[Node->ThreadName]}, "th_handle")};
    llvm::Value* HandlePointer{Builder.CreateStructGEP(ThreadStructure, ThreadAlloca, 0, "handleptr")};
    Builder.CreateStore(Handle, HandlePointer);
    return nullptr;
}

llvm::Value* CodeGenerator::GenerateEscape(EscapeNode* Node) {
    if (ActiveThreadSelfPointer) {
        llvm::StructType* ThreadStructure{llvm::cast<llvm::StructType>(GetLLVMType("thread", 0, false))};
        llvm::Value* ActivePointer{Builder.CreateStructGEP(ThreadStructure, ActiveThreadSelfPointer, 1, "activeptr")};
        llvm::StoreInst* EscapeStore{Builder.CreateStore(Builder.getInt8(0), ActivePointer)};
        EscapeStore->setOrdering(llvm::AtomicOrdering::Release);
        EscapeStore->setAlignment(llvm::Align(1));
        return Builder.CreateRetVoid();
    }
    throw std::runtime_error("'escape' statement cannot execute outside of a thread definition or contract action");
}

void CodeGenerator::EmitVariantCleanup(llvm::StructType* VariantType, llvm::Value* VariantPointer, const std::string& VariantName) {
    auto& Arguments{GenericInstantiations[VariantName]};
    bool NeedsAnyCleanup{false};
    for (const auto& Argument : Arguments) {
        llvm::Type* ArgumentType{GetLLVMType(Argument, 0, false)};
        if (!ArgumentType->isStructTy()) continue;
        std::string ArgumentName{ArgumentType->getStructName().str()};
        if (ArgumentName.rfind("reserve_", 0) == 0 || Destructors.count(ArgumentName) > 0) {
            NeedsAnyCleanup = true;
            break;
        }
    }
    if (!NeedsAnyCleanup) return;

    llvm::Value* BlobPointer{Builder.CreateStructGEP(VariantType, VariantPointer, 0, "blobptr")};
    llvm::Value* TagPointer{Builder.CreateStructGEP(VariantType, VariantPointer, 1, "tagptr")};
    llvm::Value* CurrentTag{Builder.CreateLoad(llvm::Type::getInt8Ty(Context), TagPointer, "curtag")};
    llvm::Function* TheFunction{Builder.GetInsertBlock()->getParent()};
    llvm::BasicBlock* AfterBasicBlock{llvm::BasicBlock::Create(Context, "vclean_end", TheFunction)};
    for (size_t I{0}; I < Arguments.size(); I++) {
        llvm::Type* ArgumentType{GetLLVMType(Arguments[I], 0, false)};
        if (!ArgumentType->isStructTy()) continue;
        std::string ArgumentName{ArgumentType->getStructName().str()};
        bool NeedsReserveClose(ArgumentName.rfind("reserve_", 0) == 0);
        bool NeedsDestructor{Destructors.count(ArgumentName) > 0};
        if (!NeedsReserveClose && !NeedsDestructor) continue;
        llvm::BasicBlock* MatchBasicBlock{llvm::BasicBlock::Create(Context, "vclean_arg", TheFunction)};
        llvm::BasicBlock* NextBasicBlock{llvm::BasicBlock::Create(Context, "vclean_next", TheFunction)};
        llvm::Value* IsMatch{Builder.CreateICmpEQ(CurrentTag, Builder.getInt8((int)I), "vclean_cmp")};
        Builder.CreateCondBr(IsMatch, MatchBasicBlock, NextBasicBlock);
        Builder.SetInsertPoint(MatchBasicBlock);
        if (NeedsReserveClose) {
            llvm::StructType* ResolutionType{llvm::cast<llvm::StructType>(ArgumentType)};
            llvm::Value* HandlePointer{Builder.CreateStructGEP(ResolutionType, BlobPointer, 0, "handleptr")};
            llvm::Value* Handle{Builder.CreateLoad(PointerType, HandlePointer, "handle")};
            if (llvm::Function* CloseFunction{Module->getFunction("jinx_reserve_close")}) {
                Builder.CreateCall(CloseFunction, {Handle});
            }
        } else if (NeedsDestructor) {
            Builder.CreateCall(Destructors[ArgumentName], {BlobPointer});
        }
        Builder.CreateBr(AfterBasicBlock);
        Builder.SetInsertPoint(NextBasicBlock);
    }
    Builder.CreateBr(AfterBasicBlock);
    Builder.SetInsertPoint(AfterBasicBlock);
}