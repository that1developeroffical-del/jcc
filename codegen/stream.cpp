#include "../code_generator.hpp"

llvm::Value* CodeGenerator::GenerateStream(StreamNode* Node) {
    llvm::Function* TargetFunction{Module->getFunction(Node->IsOutput ? "jinx_ostream_target" : "jinx_istream_target")};
    llvm::Function* SliceFunction{Node->IsOutput ? Module->getFunction("jinx_ostream_slice") : nullptr};
    llvm::Function* CharacterFunction{Module->getFunction(Node->IsOutput ? "jinx_ostream_char" : "jinx_istream_read_char")};
    llvm::Function* EndlFunction{Module->getFunction("jinx_ostream_endl")};
    llvm::Function* FlushFunction{Module->getFunction("jinx_ostream_flush")};
    if (!TargetFunction) throw std::runtime_error("missing runtime function");

    if (Node->IsOutput) {
        bool ExpectingTarget{false};
        for (auto& Segment : Node->Segments) {
            if (ExpectingTarget) {
                LValue TargetObject{GenerateLValue(Segment.get())};
                Builder.CreateCall(TargetFunction, {TargetObject.Pointer});
                ExpectingTarget = false;
                continue;
            }
            if (auto* Type{dynamic_cast<TypeNode*>(Segment.get())}) {
                if (Type->TypeName == "monitor_t" || Type->TypeName == "kb_t" || Type->TypeName == "nic_t" || Type->TypeName == "spk_t" || Type->TypeName == "sport_t" || Type->TypeName == "pport_t") {
                    ExpectingTarget = true;
                }
            } else if (auto* Endl{dynamic_cast<EndlNode*>(Segment.get())}) {
                if (!EndlFunction) throw std::runtime_error("missing jinx_ostream_endl");
                Builder.CreateCall(EndlFunction);
            } else if (auto* Flush{dynamic_cast<FlushNode*>(Segment.get())}) {
                if (!FlushFunction) throw std::runtime_error("missing jinx_ostream_flush");
                Builder.CreateCall(FlushFunction);
            } else if (auto* Variable{dynamic_cast<VariableNode*>(Segment.get())}) {
                if (CurrentFields.count(Variable->Name)) {
                    auto [FieldPointer, FieldType]{CurrentFields[Variable->Name]};
                    llvm::Value* Value{Builder.CreateLoad(FieldType, FieldPointer, Variable->Name)};
                    if (FieldType->isIntegerTy(8)) {
                        Builder.CreateCall(CharacterFunction, {Value});
                    } else if (FieldType->isIntegerTy(32)) {
                        llvm::Function* WriteIntegerFunction{Module->getFunction("jinx_ostream_int")};
                        Builder.CreateCall(WriteIntegerFunction, {Value});
                    } else {
                        throw std::runtime_error("unsupported stream field type");
                    }
                    continue;
                }
                llvm::Value* Alloca{LookupVariable(Variable->Name)};
                if (!Alloca && ImportedSymbols.count(Variable->Name)) {
                    Alloca = LookupVariable(ImportedSymbols[Variable->Name]);
                }
                if (!Alloca) throw std::runtime_error("unknown variable: " + Variable->Name);
                auto* AllocaInst{llvm::cast<llvm::AllocaInst>(Alloca)};
                llvm::Type* Type{AllocaInst->getAllocatedType()};
                if (Type->isArrayTy()) {
                    llvm::Value* DataPointer{Builder.CreateGEP(Type, Alloca, {Builder.getInt32(0), Builder.getInt32(0)})};
                    llvm::Value* Length{Builder.getInt64(Type->getArrayNumElements())};
                    Builder.CreateCall(SliceFunction, {DataPointer, Length});
                    continue;
                }
                llvm::Value* Value{Generate(Segment.get())};
                if (Value->getType()->isStructTy()) {
                    llvm::Value* DataPointer{Builder.CreateExtractValue(Value, 0, "strptr")};
                    llvm::Value* Length{Builder.CreateExtractValue(Value, 1, "strlen")};
                    Builder.CreateCall(SliceFunction, {DataPointer, Length});
                } else if (Value->getType()->isIntegerTy(8)) {
                    Builder.CreateCall(CharacterFunction, {Value});
                } else if (Value->getType()->isIntegerTy(32)) {
                    llvm::Function* WriteIntegerFunction = Module->getFunction("jinx_ostream_int");
                    Builder.CreateCall(WriteIntegerFunction, {Value});
                } else {
                    throw std::runtime_error("unsupported stream value type");
                }
            } else {
                llvm::Value* Value{Generate(Segment.get())};
                if (Value->getType()->isStructTy()) {
                    llvm::Value* DataPointer{Builder.CreateExtractValue(Value, 0, "strptr")};
                    llvm::Value* Length{Builder.CreateExtractValue(Value, 1, "strlen")};
                    Builder.CreateCall(SliceFunction, {DataPointer, Length});
                } else if (Value->getType()->isIntegerTy(8)) {
                    Builder.CreateCall(CharacterFunction, {Value});
                } else if (Value->getType()->isIntegerTy(32)) {
                    llvm::Function* WriteIntegerFunction = Module->getFunction("jinx_ostream_int");
                    Builder.CreateCall(WriteIntegerFunction, {Value});
                } else {
                    throw std::runtime_error("unsupported stream value type");
                }
            }
        }
    } else {
        std::string CurrentFormat{};
        bool ExpectingTarget{false};
        for (auto& Segment : Node->Segments) {
            if (ExpectingTarget) {
                LValue TargetObject{GenerateLValue(Segment.get())};
                Builder.CreateCall(TargetFunction, {TargetObject.Pointer});
                ExpectingTarget = false;
                continue;
            }
            if (auto* Type{dynamic_cast<TypeNode*>(Segment.get())}) {
                if (Type->TypeName == "kb_t" || Type->TypeName == "sport_t" || Type->TypeName == "nic_t" || Type->TypeName == "mic_t") {
                    ExpectingTarget = true;
                } else {
                    CurrentFormat = Type->TypeName;
                }
            } else if (auto* Variable{dynamic_cast<VariableNode*>(Segment.get())}) {
                if (CurrentFields.count(Variable->Name)) {
                    auto [FieldPointer, FieldType]{CurrentFields[Variable->Name]};
                    return Builder.CreateLoad(FieldType, FieldPointer, Variable->Name);
                }
                llvm::Value* Alloca{LookupVariable(Variable->Name)};
                if (!Alloca) throw std::runtime_error("unknown variable: " + Variable->Name);
                auto* AllocaInst{llvm::cast<llvm::AllocaInst>(Alloca)};
                if (CurrentFormat == "int" && AllocaInst->getAllocatedType() != llvm::Type::getInt32Ty(Context)) {
                    throw std::runtime_error("istream format 'int' does not match variable type");
                }
                if (CurrentFormat == "int" || CurrentFormat == "int32_t") {
                    llvm::Function* ReadInteger{Module->getFunction("jinx_istream_read_int")};
                    Builder.CreateCall(ReadInteger, {Alloca});
                } else if (CurrentFormat == "char") {
                    llvm::Function* ReadCharacter{Module->getFunction("jinx_istream_read_char")};
                    Builder.CreateCall(ReadCharacter, {Alloca});
                } else if (CurrentFormat.find("char[") != std::string::npos) {
                    llvm::Function* ReadBuffer{Module->getFunction("jinx_istream_read_buf")};
                    llvm::Value* Cap{Builder.getInt64(1024)};
                    llvm::Value* DataPointer{Builder.CreateGEP(AllocaInst->getAllocatedType(), Alloca, {Builder.getInt32(0), Builder.getInt32(0)})};
                    Builder.CreateCall(ReadBuffer, {DataPointer, Cap});
                } else {
                    throw std::runtime_error("unsupported stream value type");
                }
            }
        }
    }
    return nullptr;
}