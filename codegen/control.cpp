#include "../code_generator.hpp"

llvm::Value* CodeGenerator::GenerateIf(IfNode* Node) {
    llvm::Function* TheFunction{Builder.GetInsertBlock()->getParent()};
    llvm::Value* ConditionValue{Generate(Node->Condition.get())};
    if (ConditionValue->getType()->isStructTy() && ConditionValue->getType()->getStructName() == "thread") {
        llvm::Value* Active{Builder.CreateExtractValue(ConditionValue, 1, "thread_running")};
        ConditionValue = Builder.CreateICmpNE(Active, Builder.getInt8(0), "thread_running");
    }
    if (ConditionValue->getType()->isIntegerTy(32)) {
        ConditionValue = Builder.CreateICmpNE(ConditionValue, llvm::ConstantInt::get(ConditionValue->getType(), 0), "ifcond");
    }
    if (!ConditionValue->getType()->isIntegerTy(1)) {
        throw std::runtime_error("condition must evaluate to 'int' or 'thread'\nnote: 'int' is always i32 in LLVM IR");
    }
    llvm::BasicBlock* ThenBasicBlock{llvm::BasicBlock::Create(Context, "then", TheFunction)};
    llvm::BasicBlock* MergeBasicBlock{llvm::BasicBlock::Create(Context, "ifcont", TheFunction)};
    llvm::BasicBlock* ElseBasicBlock{Node->ElseBody.empty() ? MergeBasicBlock : llvm::BasicBlock::Create(Context, "else", TheFunction)};
    Builder.CreateCondBr(ConditionValue, ThenBasicBlock, ElseBasicBlock);
    auto SavedThenScope{ScopeStack};
    Builder.SetInsertPoint(ThenBasicBlock);
    PushScope();
    for (auto& STMT : Node->ThenBody) Generate(STMT.get());
    PopScope();
    if (!Builder.GetInsertBlock()->hasTerminator()) {
        Builder.CreateBr(MergeBasicBlock);
    } else {
        ScopeStack = SavedThenScope;
    }
    if (!Node->ElseBody.empty()) {
        auto SavedElseScope{ScopeStack};
        Builder.SetInsertPoint(ElseBasicBlock);
        PushScope();
        for (auto& STMT : Node->ElseBody) Generate(STMT.get());
        PopScope();
        if (!Builder.GetInsertBlock()->hasTerminator()) {
            Builder.CreateBr(MergeBasicBlock);
        } else {
            ScopeStack = SavedElseScope;
        }
    }
    Builder.SetInsertPoint(MergeBasicBlock);
    return nullptr;
}

llvm::Value* CodeGenerator::GenerateFor(ForNode* Node) {
    llvm::Function* TheFunction{Builder.GetInsertBlock()->getParent()};
    if (Node->DeclaresCounter) {
        llvm::Type* CounterType{GetLLVMType(Node->CounterType, 0, false)};
        llvm::AllocaInst* CounterAlloca{Builder.CreateAlloca(CounterType, nullptr, Node->CounterName)};
        DeclareVariable(Node->CounterName, CounterAlloca);
        llvm::Value* InitialValue{Generate(Node->InitialValue.get())};
        Builder.CreateStore(InitialValue, CounterAlloca);
    } else {
        auto* CounterAlloca{LookupVariable(Node->CounterName)};
        if (!CounterAlloca) throw std::runtime_error("unknown counter: " + Node->CounterName);
        llvm::Value* InitialValue{Generate(Node->InitialValue.get())};
        Builder.CreateStore(InitialValue, CounterAlloca);
    }
    llvm::BasicBlock* LoopBasicBlock{llvm::BasicBlock::Create(Context, "for_cond", TheFunction)};
    llvm::BasicBlock* BodyBasicBlock{llvm::BasicBlock::Create(Context, "for_body", TheFunction)};
    llvm::BasicBlock* IncrementBasicBlock{llvm::BasicBlock::Create(Context, "for_inc", TheFunction)};
    llvm::BasicBlock* AfterBasicBlock{llvm::BasicBlock::Create(Context, "for_end", TheFunction)};
    Builder.CreateBr(LoopBasicBlock);
    Builder.SetInsertPoint(LoopBasicBlock);
    llvm::Value* ConditionValue{Generate(Node->Condition.get())};
    if (ConditionValue->getType()->isIntegerTy(32)) {
        ConditionValue = Builder.CreateICmpNE(ConditionValue, llvm::ConstantInt::get(ConditionValue->getType(), 0), "forcond");
    }
    if (!ConditionValue->getType()->isIntegerTy(1)) {
        throw std::runtime_error("condition must evaluate to 'int' or 'thread'\nnote: 'int' is always i32 in LLVM IR");
    }
    Builder.CreateCondBr(ConditionValue, BodyBasicBlock, AfterBasicBlock);
    Builder.SetInsertPoint(BodyBasicBlock);
    BreakTargets.push_back(AfterBasicBlock);
    PushScope();
    for (auto& STMT : Node->Body) Generate(STMT.get());
    PopScope();
    BreakTargets.pop_back();
    if (!Builder.GetInsertBlock()->hasTerminator()) Builder.CreateBr(IncrementBasicBlock);
    Builder.SetInsertPoint(IncrementBasicBlock);
    Generate(Node->Increment.get());
    Builder.CreateBr(LoopBasicBlock);
    Builder.SetInsertPoint(AfterBasicBlock);
    return nullptr;
}

llvm::Value* CodeGenerator::GenerateWhile(WhileNode* Node) {
    llvm::Function* TheFunction{Builder.GetInsertBlock()->getParent()};
    llvm::BasicBlock* LoopBasicBlock{llvm::BasicBlock::Create(Context, "while", TheFunction)};
    llvm::BasicBlock* BodyBasicBlock{llvm::BasicBlock::Create(Context, "while_body", TheFunction)};
    llvm::BasicBlock* AfterBasicBlock{llvm::BasicBlock::Create(Context, "after_while", TheFunction)};
    Builder.CreateBr(LoopBasicBlock);
    Builder.SetInsertPoint(LoopBasicBlock);
    llvm::Value* ConditionValue{Generate(Node->Condition.get())};
    if (ConditionValue->getType()->isStructTy() && ConditionValue->getType()->getStructName() == "thread") {
        llvm::Value* Active{Builder.CreateExtractValue(ConditionValue, 1, "thread_running")};
        ConditionValue = Builder.CreateICmpNE(Active, Builder.getInt8(0), "thread_running");
    }
    if (ConditionValue->getType()->isIntegerTy(32)) {
        ConditionValue = Builder.CreateICmpNE(ConditionValue, llvm::ConstantInt::get(ConditionValue->getType(), 0), "whilecond");
    }
    if (!ConditionValue->getType()->isIntegerTy(1)) {
        throw std::runtime_error("condition must evaluate to 'int' or 'thread'\nnote: 'int' is always i32 in LLVM IR");
    }
    Builder.CreateCondBr(ConditionValue, BodyBasicBlock, AfterBasicBlock);
    Builder.SetInsertPoint(BodyBasicBlock);
    BreakTargets.push_back(AfterBasicBlock);
    PushScope();
    for (auto& STMT : Node->Body) Generate(STMT.get());
    PopScope();
    BreakTargets.pop_back();
    if (!Builder.GetInsertBlock()->hasTerminator()) Builder.CreateBr(LoopBasicBlock);
    Builder.SetInsertPoint(AfterBasicBlock);
    return nullptr;
}

llvm::Value* CodeGenerator::GenerateBreak(BreakNode* Node) {
    if (BreakTargets.empty()) {
        throw std::runtime_error("'break' statement cannot execute outside of a switch or loop");
    }
    Builder.CreateBr(BreakTargets.back());
    return nullptr;
}

llvm::Value* CodeGenerator::GenerateSwitch(SwitchNode* Node) {
    llvm::Function* TheFunction{Builder.GetInsertBlock()->getParent()};
    llvm::Value* ConditionValue{Generate(Node->Expression.get())};
    if (!ConditionValue->getType()->isIntegerTy()) {
        throw std::runtime_error("switch condition must evaluate to an integer type");
    }
    auto* SwitchIntegerType{llvm::cast<llvm::IntegerType>(ConditionValue->getType())};
    llvm::BasicBlock* EndBasicBlock{llvm::BasicBlock::Create(Context, "switch_end", TheFunction)};
    llvm::BasicBlock* DefaultBasicBlock{EndBasicBlock};
    std::vector<llvm::BasicBlock*> CaseBlocks{};
    CaseBlocks.reserve(Node->Cases.size());
    for (size_t I{0}; I < Node->Cases.size(); I++) {
        bool IsDefault{Node->Cases[I].Value == nullptr};
        llvm::BasicBlock* Block{llvm::BasicBlock::Create(Context, IsDefault ? "switch_default" : "switch_case", TheFunction)};
        CaseBlocks.push_back(Block);
        if (IsDefault) {
            DefaultBasicBlock = Block;
        }
    }
    llvm::SwitchInst* Switch{Builder.CreateSwitch(ConditionValue, DefaultBasicBlock, Node->Cases.size())};
    for (size_t I{0}; I < Node->Cases.size(); I++) {
        if (!Node->Cases[I].Value) continue;
        llvm::Value* RawCaseValue{Generate(Node->Cases[I].Value.get())};
        auto* ConstantCaseValue{llvm::dyn_cast<llvm::ConstantInt>(RawCaseValue)};
        if (!ConstantCaseValue) {
            throw std::runtime_error("case label must be a compile-time constant");
        }
        llvm::ConstantInt* MatchedConstant{llvm::ConstantInt::get(SwitchIntegerType, ConstantCaseValue->getZExtValue(), true)};
        Switch->addCase(MatchedConstant, CaseBlocks[I]);
    }
    BreakTargets.push_back(EndBasicBlock);
    for (size_t I{0}; I < Node->Cases.size(); I++) {
        Builder.SetInsertPoint(CaseBlocks[I]);
        if (Node->Cases[I].Scoped) PushScope();
        for (auto& STMT : Node->Cases[I].Body) {
            if (Builder.GetInsertBlock()->hasTerminator()) break;
            Generate(STMT.get());
        }
        if (Node->Cases[I].Scoped) PopScope();
        if (!Builder.GetInsertBlock()->hasTerminator()) {
            if (!Node->Cases[I].Scoped && I + 1 < CaseBlocks.size()) {
                Builder.CreateBr(CaseBlocks[I + 1]);
            } else {
                Builder.CreateBr(EndBasicBlock);
            }
        }
    }
    BreakTargets.pop_back();
    Builder.SetInsertPoint(EndBasicBlock);
    return nullptr;
}

llvm::Value* CodeGenerator::GenerateReturn(ReturnNode* Node) {
    if (Node->Value) {
        llvm::Type* ExpectedType{Builder.GetInsertBlock()->getParent()->getReturnType()};
        if (ExpectedType->isVoidTy()) return Builder.CreateRetVoid();
        llvm::Value* ReturnValue{GenerateTyped(Node->Value.get(), ExpectedType)};
        return Builder.CreateRet(ReturnValue);
    }
    return Builder.CreateRetVoid();
}

llvm::Value* CodeGenerator::GenerateReturnVal(ReturnValNode* Node) {
    llvm::Value* Value{Generate(Node->Value.get())};
    llvm::Type* Expected{Builder.GetInsertBlock()->getParent()->getReturnType()};
    if (Expected->isVoidTy()) return Builder.CreateRetVoid();
    if (Value->getType() != Expected && Value->getType()->isIntegerTy() && Expected->isIntegerTy()) {
        throw std::runtime_error("integer size of returnval expression does not match function return type\nnote: if this is int, uint32_t is expected");
    }
    std::set<std::string> Referenced{};
    CollectVariables(Node->Value.get(), Referenced);
    for (const auto& Name : Referenced) {
        for (auto It{ScopeStack.rbegin()}; It != ScopeStack.rend(); ++It) {
            auto Found{It->find(Name)};
            if (Found != It->end()) {
                llvm::AllocaInst* Alloca{Found->second};
                llvm::Type* Type{Alloca->getAllocatedType()};
                if (Type->isStructTy()) {
                    std::string ClassName{Type->getStructName().str()};
                    if (Destructors.count(ClassName)) {
                        Builder.CreateCall(Destructors[ClassName], {Alloca});
                    }
                }
                It->erase(Found);
                break;
            }
        }
    }
    return Builder.CreateRet(Value);
}

llvm::Value* CodeGenerator::GenerateBlock(BlockNode* Node) {
    PushScope();
    for (auto& STMT : Node->Body) Generate(STMT.get());
    PopScope();
    return nullptr;
}