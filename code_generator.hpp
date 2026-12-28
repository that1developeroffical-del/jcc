// code_generator.hpp
#pragma once

#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/Verifier.h"
#include "llvm/AsmParser/Parser.h"
#include "llvm/Support/SourceMgr.h"
#include "llvm/Transforms/Utils/ValueMapper.h"
#include "ast.hpp"
#include <iostream>
#include <sstream>
#include <set>

struct LValue {
    llvm::Value* Pointer;
    llvm::Type* Type;
};

class CodeGenerator {
private:
    llvm::LLVMContext& Context;
    llvm::IRBuilder<> Builder;
    std::unique_ptr<llvm::Module> Module{};

    std::vector<std::map<std::string, llvm::AllocaInst*>> ScopeStack{};
    std::map<std::string, llvm::Constant*> NamedConstants{};
    std::map<std::string, llvm::StructType*> NamedStructs{};
    std::map<std::string, std::vector<std::string>> StructFieldNames{};
    std::set<std::string> ConstNames{};
    std::map<std::string, size_t> StructAlignments{};
    std::map<std::string, llvm::Function*> Methods{};
    std::map<std::string, llvm::Function*> Constructors{};
    std::map<std::string, llvm::Function*> Destructors{};
    std::map<std::string, llvm::Type*> ArrayParameterTypes{};
    std::map<std::string, llvm::Type*> NoCopyParameterTypes{};
    std::map<std::string, std::vector<uint8_t>> MutableNoCopyParameters{};
    std::map<std::string, std::pair<llvm::Value*, llvm::Type*>> CurrentFields{};
    std::map<std::string, std::string> DefinedTypes{};
    std::map<std::string, std::string> CurrentTypeSubstitution{};
    std::map<std::string, int64_t> CurrentValueSubstitution{};
    std::map<std::string, StructNode*> GenericStructs{};
    std::map<std::string, ClassNode*> GenericClasses{};
    std::set<std::string> Instantiating{};
    std::map<std::string, std::set<std::string>> PrivateFields{};
    std::map<std::string, std::set<std::string>> PrivateMethods{};
    std::map<std::string, std::string> NamespaceSymbols{};
    std::map<std::string, llvm::Function*> ThreadFunctions{};
    std::map<std::string, llvm::Value*> ThreadContexts{};
    std::vector<llvm::BasicBlock*> BreakTargets{};
    std::string ActiveThreadName{};
    llvm::Value* ActiveThreadSelfPointer{nullptr};
    std::map<std::string, llvm::Value*> CapturedThreadVariables{};

    llvm::Type* VoidType{llvm::Type::getVoidTy(Context)};
    llvm::Type* Integer8Type{llvm::Type::getInt8Ty(Context)};
    llvm::Type* Integer64Type{llvm::Type::getInt64Ty(Context)};
    llvm::Type* PointerType{llvm::PointerType::getUnqual(Context)};
public:
    bool ContractsEnabled{false};
    std::string CurrentNamespace{};
    std::string CurrentClass{};
    std::map<std::string, std::vector<std::string>> GenericInstantiations{};
    std::map<std::string, FunctionNode*> GenericFunctions{};
    std::map<std::string, std::string> GenericBaseNames{};

    explicit CodeGenerator(llvm::LLVMContext& Context) : Context(Context), Builder(Context) {
        Module = std::make_unique<llvm::Module>("jinx", Context);

        llvm::FunctionType* TargetType{llvm::FunctionType::get(VoidType, {PointerType}, false)};
        llvm::Function::Create(TargetType, llvm::Function::ExternalLinkage, "jinx_ostream_target", Module.get());
        llvm::FunctionType* CharacterType{llvm::FunctionType::get(VoidType, {Integer8Type}, false)};
        llvm::Function::Create(CharacterType, llvm::Function::ExternalLinkage, "jinx_ostream_char", Module.get());
        llvm::FunctionType* SliceType{llvm::FunctionType::get(VoidType, {PointerType, Integer64Type}, false)};
        llvm::Function::Create(SliceType, llvm::Function::ExternalLinkage, "jinx_ostream_slice", Module.get());
        llvm::FunctionType* EndlType{llvm::FunctionType::get(VoidType, false)};
        llvm::Function::Create(EndlType, llvm::Function::ExternalLinkage, "jinx_ostream_endl", Module.get());
        llvm::Function::Create(EndlType, llvm::Function::ExternalLinkage, "jinx_ostream_flush", Module.get());
        llvm::Function::Create(TargetType, llvm::Function::ExternalLinkage, "jinx_istream_target", Module.get());
        llvm::FunctionType* ReadIntegerType{llvm::FunctionType::get(VoidType, {llvm::PointerType::getUnqual(Context)}, false)};
        llvm::Function::Create(ReadIntegerType, llvm::Function::ExternalLinkage, "jinx_istream_read_int", Module.get());
        llvm::FunctionType* ReadCharacterType{llvm::FunctionType::get(VoidType, {llvm::PointerType::getUnqual(Context)}, false)};
        llvm::Function::Create(ReadCharacterType, llvm::Function::ExternalLinkage, "jinx_istream_read_char", Module.get());
        llvm::FunctionType* ReadBufferType{llvm::FunctionType::get(VoidType, {llvm::PointerType::getUnqual(Context), llvm::Type::getInt64Ty(Context)}, false)};
        llvm::Function::Create(ReadBufferType, llvm::Function::ExternalLinkage, "jinx_istream_read_buf", Module.get());
        llvm::FunctionType* WriteIntegerType{llvm::FunctionType::get(VoidType, {llvm::Type::getInt32Ty(Context)}, false)};
        llvm::Function::Create(WriteIntegerType, llvm::Function::ExternalLinkage, "jinx_ostream_int", Module.get());
    }

    llvm::Type* GetLLVMType(const std::string& TypeName, size_t ArrayBound, bool IsParameter);
    LValue GenerateLValue(ASTNode* Node);
    llvm::Value* Generate(ASTNode* Node);
    void CollectVariables(ASTNode* Node, std::set<std::string>& Out);
    std::string TypeNameFromLLVM(llvm::Type* Type);
    llvm::Function* InstantiateGenericFunction(FunctionNode* Generic, const std::string& Mangled, const std::map<std::string, std::string>& Inferred);
    void EmitContractCheck(ContractNode* Contract);
    void PushScope() { ScopeStack.emplace_back(); }
    void PopScope() { ScopeStack.pop_back(); }
    llvm::AllocaInst* LookupVariable(const std::string& Name);
    void DeclareVariable(const std::string& Name, llvm::AllocaInst* Alloca);
    llvm::Type* TryInstantiateGeneric(const std::string& TypeName);
    llvm::Value* GenerateTyped(ASTNode* Node, llvm::Type* Expected);
    void EmitVariantCleanup(llvm::StructType* VariantType, llvm::Value* VariantPointer, const std::string& VariantName);
    void DeclareStdFn();
    void PrintIR();
    void PrintIR(std::ostream& Out);
    bool Verify();

    llvm::Value* GenerateNull(NullNode* Node);
    llvm::Value* GenerateNumber(NumberNode* Node);
    llvm::Value* GenerateCharacter(CharacterNode* Node);
    llvm::Value* GenerateString(StringNode* Node);
    llvm::Value* GenerateSizeCast(SizeCastNode* Node);
    llvm::Value* GenerateBitCast(BitCastNode* Node);
    llvm::Value* GenerateAddrCast(AddrCastNode* Node);
    llvm::Value* GenerateIdT(IdTNode* Node);
    llvm::Value* GenerateDefine(DefineNode* Node);
    llvm::Value* GenerateVariable(VariableNode* Node);
    llvm::Value* GenerateBinaryOperation(BinaryOperationNode* Node);
    llvm::Value* GenerateUnaryOperation(UnaryOperationNode* Node);
    llvm::Value* GenerateConstDeclaration(ConstDeclarationNode* Node);
    llvm::Value* GenerateVariableDeclaration(VariableDeclarationNode* Node);
    llvm::Value* GenerateArrayAccess(ArrayAccessNode* Node);
    llvm::Value* GenerateAssignment(AssignmentNode* Node);
    llvm::Value* GenerateDelete(DeleteNode* Node);
    llvm::Value* GenerateContract(ContractNode* Node);
    llvm::Value* GenerateIf(IfNode* Node);
    llvm::Value* GenerateFor(ForNode* Node);
    llvm::Value* GenerateWhile(WhileNode* Node);
    llvm::Value* GenerateBreak(BreakNode* Node);
    llvm::Value* GenerateSwitch(SwitchNode* Node);
    llvm::Value* GenerateReturn(ReturnNode* Node);
    llvm::Value* GenerateReturnVal(ReturnValNode* Node);
    llvm::Value* GenerateFunction(FunctionNode* Node);
    llvm::Value* GenerateCall(CallNode* Node);
    llvm::Value* GenerateStruct(StructNode* Node);
    llvm::Value* GenerateClass(ClassNode* Node);
    llvm::Value* GenerateClassInstantiation(ClassInstantiationNode* Node);
    llvm::Value* GenerateMemberAccess(MemberAccessNode* Node);
    llvm::Value* GenerateMethodCall(MethodCallNode* Node);
    llvm::Value* GenerateVolatileLLVM(VolatileLLVMNode* Node);
    llvm::Value* GenerateStream(StreamNode* Node);
    llvm::Value* GenerateBlock(BlockNode* Node);
    llvm::Value* GenerateNamespace(NamespaceNode* Node);
    llvm::Value* GenerateQualifiedName(QualifiedNameNode* Node);
    llvm::Value* GenerateThreadBlock(ThreadBlockNode* Node);
    llvm::Value* GenerateSpawn(SpawnNode* Node);
    llvm::Value* GenerateEscape(EscapeNode* Node);
};

inline std::map<std::string, std::string> ImportedSymbols{};
inline bool EmitIR{false};
inline bool EnableContracts{false};
inline bool ImportStdFn{false};
inline bool Freestanding{false};
inline bool ImportInlineIR{false};