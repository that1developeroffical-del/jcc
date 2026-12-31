// ast.hpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <memory>
#include <map>

class ASTNode {
public:
    virtual ~ASTNode() = default;
};

struct Field {
    std::string Type{};
    std::string Name{};
    std::string Bound{};
};

class NullNode : public ASTNode {};

class NumberNode : public ASTNode {
public:
     double Value{};
    uint64_t IntegerValue{};
    unsigned int BitWidth{};
    bool IsReal{};

    NumberNode(double SomeValue, bool Real, uint64_t RawInteger = 0, unsigned int Width = 0) : Value(SomeValue), IntegerValue(RawInteger), BitWidth(Width), IsReal(Real) {}
};

class CharacterNode : public ASTNode {
public:
    char Value{};
    CharacterNode(char SomeValue) : Value(SomeValue) {}
};

class IdTNode : public ASTNode {
public:
    std::string Name{};
    std::unique_ptr<ASTNode> Value{};
    bool IsExported{};

    IdTNode(std::string SomeName, std::unique_ptr<ASTNode> SomeValue, bool Exported) : Name(SomeName), Value(std::move(SomeValue)), IsExported(Exported) {}
};

class SizeCastNode : public ASTNode {
public:
    std::string TargetType{};
    std::unique_ptr<ASTNode> Value{};

    SizeCastNode(std::string Type, std::unique_ptr<ASTNode> SomeValue) : TargetType(Type), Value(std::move(SomeValue)) {}
};

class BitCastNode : public ASTNode {
public:
    std::string TargetType{};
    std::unique_ptr<ASTNode> Expression{};
    
    BitCastNode(std::string Type, std::unique_ptr<ASTNode> SomeExpression) : TargetType(std::move(Type)), Expression(std::move(SomeExpression)) {}
};

class AddrCastNode : public ASTNode {
public:
    std::string TargetType{};
    std::unique_ptr<ASTNode> Expression{};

    AddrCastNode(std::string Type, std::unique_ptr<ASTNode> SomeExpression) : TargetType(std::move(Type)), Expression(std::move(SomeExpression)) {}
};

class DefineNode : public ASTNode {
public:
    std::string IdTName{};
    std::string NewTypeName{};
    bool IsExported{};

    DefineNode(std::string IdT, std::string NewType, bool Exported) : IdTName(IdT), NewTypeName(NewType), IsExported(Exported) {}
};

class ConstDeclarationNode : public ASTNode {
public:
    std::string TypeName{""};
    std::string Name{""};
    size_t ArraySize{};
    bool IsModDefined{};
    bool IsExported{};
    std::unique_ptr<ASTNode> Initialiser{};

    ConstDeclarationNode(std::string Type, std::string SomeName, size_t Size, bool ModDefined, bool Exported, std::unique_ptr<ASTNode> SomeInitialiser) : TypeName(Type), Name(SomeName), ArraySize(Size), IsModDefined(ModDefined), IsExported(Exported), Initialiser(std::move(SomeInitialiser)) {}
};

class VariableNode : public ASTNode {
public:
    std::string Name{""};
    VariableNode(std::string SomeName) : Name(SomeName) {}
};

class BinaryOperationNode : public ASTNode {
public:
    std::string Operation{""};
    std::unique_ptr<ASTNode> Left{};
    std::unique_ptr<ASTNode> Right{};

    BinaryOperationNode(std::string SomeOperation, std::unique_ptr<ASTNode> L, std::unique_ptr<ASTNode> R) : Operation(SomeOperation), Left(std::move(L)), Right(std::move(R)) {}
};

class VariableDeclarationNode : public ASTNode {
public:
    std::string TypeName{""};
    std::string VariableName{""};
    size_t ArraySize{};
    bool IsExported{};
    std::unique_ptr<ASTNode> Initialiser{};

    VariableDeclarationNode(std::string Type, std::string Name, size_t Size, bool Exported, std::unique_ptr<ASTNode> SomeInitialiser) : TypeName(Type), VariableName(Name), ArraySize(Size), IsExported(Exported), Initialiser(std::move(SomeInitialiser)) {}
};

class AssignmentNode : public ASTNode {
public:
    std::unique_ptr<ASTNode> Target{};
    std::unique_ptr<ASTNode> Value{};
    AssignmentNode(std::unique_ptr<ASTNode> SomeTarget, std::unique_ptr<ASTNode> SomeValue) : Target(std::move(SomeTarget)), Value(std::move(SomeValue)) {}
};

class EmptyInitialiserNode : public ASTNode {};

class ConstructorNode : public ASTNode {
public:
    std::vector<std::unique_ptr<ASTNode>> Arguments{};
    ConstructorNode(std::vector<std::unique_ptr<ASTNode>> SomeArguments) : Arguments(std::move(SomeArguments)) {}
};

class ArrayInitialiserNode : public ASTNode {
public:
    bool IsZeroFilled{};

    std::vector<std::unique_ptr<ASTNode>> Elements{};
    std::string StringValue{""};

    ArrayInitialiserNode() : IsZeroFilled(true) {}
    ArrayInitialiserNode(std::string SomeString) : IsZeroFilled(false), StringValue(SomeString) {}
    ArrayInitialiserNode(std::vector<std::unique_ptr<ASTNode>> SomeElements) : IsZeroFilled(false), Elements(std::move(SomeElements)) {}
};

class ArrayAccessNode : public ASTNode {
public:
    std::unique_ptr<ASTNode> Object{};
    std::unique_ptr<ASTNode> Index{};
    ArrayAccessNode(std::unique_ptr<ASTNode> SomeObject, std::unique_ptr<ASTNode> SomeIndex) : Object(std::move(SomeObject)), Index(std::move(SomeIndex)) {}
};

class StringNode : public ASTNode {
public:
    std::string Value{};
    StringNode(std::string SomeValue) : Value(SomeValue) {}
};

class IncrementNode : public ASTNode {
public:
    std::string VariableName{};
    bool IsIncrement{};

    IncrementNode(std::string Name, bool Increment) : VariableName(Name), IsIncrement(Increment) {}
};

class UnaryOperationNode : public ASTNode {
public:
    std::string Operation{};
    std::unique_ptr<ASTNode> Operand{};
    UnaryOperationNode(std::string SomeOperation, std::unique_ptr<ASTNode> SomeOperand) : Operation(SomeOperation), Operand(std::move(SomeOperand)) {}
};

class DeleteNode : public ASTNode {
public:
    std::string VariableName{};
    DeleteNode(std::string Name) : VariableName(Name) {}
};

class IfNode : public ASTNode {
public:
    std::unique_ptr<ASTNode> Condition{};
    std::vector<std::unique_ptr<ASTNode>> ThenBody{};
    std::vector<std::unique_ptr<ASTNode>> ElseBody{};
    IfNode(std::unique_ptr<ASTNode> SomeCondition, std::vector<std::unique_ptr<ASTNode>> Then, std::vector<std::unique_ptr<ASTNode>> Else) : Condition(std::move(SomeCondition)), ThenBody(std::move(Then)), ElseBody(std::move(Else)) {}
};

class ForNode : public ASTNode {
public:
    bool DeclaresCounter{};
    std::string CounterName{};
    std::string CounterType{};
    std::unique_ptr<ASTNode> InitialValue{};
    std::unique_ptr<ASTNode> Condition{};
    std::unique_ptr<ASTNode> Increment{};
    std::vector<std::unique_ptr<ASTNode>> Body{};
    
    ForNode(bool Declares, std::string Name, std::string Type, std::unique_ptr<ASTNode> Initial, std::unique_ptr<ASTNode> SomeCondition, std::unique_ptr<ASTNode> SomeIncrement, std::vector<std::unique_ptr<ASTNode>> SomeBody) : DeclaresCounter(Declares), CounterName(Name), CounterType(Type), InitialValue(std::move(Initial)), Condition(std::move(SomeCondition)), Increment(std::move(SomeIncrement)), Body(std::move(SomeBody)) {}
};

class WhileNode : public ASTNode {
public:
    std::unique_ptr<ASTNode> Condition{};
    std::vector<std::unique_ptr<ASTNode>> Body{};
    WhileNode(std::unique_ptr<ASTNode> SomeCondition, std::vector<std::unique_ptr<ASTNode>> SomeBody) : Condition(std::move(SomeCondition)), Body(std::move(SomeBody)) {}
};

class BreakNode : public ASTNode {};

struct SwitchCase {
    std::unique_ptr<ASTNode> Value{};
    std::vector<std::unique_ptr<ASTNode>> Body{};
    bool Scoped{};
};

class SwitchNode : public ASTNode {
public:
    std::unique_ptr<ASTNode> Expression{};
    std::vector<SwitchCase> Cases{};

    SwitchNode(std::unique_ptr<ASTNode> SomeExpression, std::vector<SwitchCase> SomeCases) : Expression(std::move(SomeExpression)), Cases(std::move(SomeCases)) {}
};

class ContractNode : public ASTNode {
public:
    std::string Kind{};
    std::unique_ptr<ASTNode> Condition{};
    std::string Message{};
    std::string Action{};

    ContractNode(std::string SomeKind, std::unique_ptr<ASTNode> SomeCondition, std::string SomeMessage, std::string SomeAction) : Kind(SomeKind), Condition(std::move(SomeCondition)), Message(SomeMessage), Action(SomeAction) {}
};

class ParameterNode : public ASTNode {
public:
    std::string TypeName{};
    std::string ParameterName{};
    size_t ArrayBound{};
    bool IsMax{};
    bool IsNoCopy{};
    bool IsConst{};

    ParameterNode(std::string Type, std::string Name, size_t Bound, bool Max, bool NoCopy, bool Const = false) : TypeName(Type), ParameterName(Name), ArrayBound(Bound), IsMax(Max), IsNoCopy(NoCopy), IsConst(Const) {}
};

class FunctionNode : public ASTNode {
public:
    std::string ReturnType{""};
    std::string Name{""};
    std::vector<std::unique_ptr<ASTNode>> Parameters{};
    std::vector<std::unique_ptr<ASTNode>> Body{};
    std::vector<std::unique_ptr<ContractNode>> PreConditions{};
    std::vector<std::unique_ptr<ContractNode>> PostConditions{};
    bool IsExported{};
    std::vector<std::string> TypeParameters{};
    std::vector<std::pair<std::string, std::string>> ValueParameters{};

    FunctionNode(std::string SomeReturnType, std::string SomeName, std::vector<std::unique_ptr<ASTNode>> SomeParameters, std::vector<std::unique_ptr<ASTNode>> SomeBody, std::vector<std::unique_ptr<ContractNode>> SomePreConditions, std::vector<std::unique_ptr<ContractNode>> SomePostConditions, bool Exported) : ReturnType(SomeReturnType), Name(SomeName), Parameters(std::move(SomeParameters)), Body(std::move(SomeBody)), PreConditions(std::move(SomePreConditions)), PostConditions(std::move(SomePostConditions)), IsExported(Exported) {}
};

class ReturnNode : public ASTNode {
public:
    std::unique_ptr<ASTNode> Value{};
    
    ReturnNode(std::unique_ptr<ASTNode> SomeValue) : Value(std::move(SomeValue)) {}
};

class ReturnValNode : public ASTNode {
public:
    std::unique_ptr<ASTNode> Value{};
    
    ReturnValNode(std::unique_ptr<ASTNode> SomeValue) : Value(std::move(SomeValue)) {}
};

class CallNode : public ASTNode {
public:
    std::string FunctionName{};
    std::vector<std::unique_ptr<ASTNode>> Arguments{};

    CallNode(std::string Name, std::vector<std::unique_ptr<ASTNode>> SomeArguments) : FunctionName(Name), Arguments(std::move(SomeArguments)) {}
};

class StructNode : public ASTNode {
public:
    std::string Name{""};
    bool IsPacked{};
    size_t Alignment{};
    std::vector<std::string> TypeParameters{};
    std::vector<std::pair<std::string, std::string>> ValueParameters{};
    std::vector<Field> Fields{};
    bool IsExported{};
    
    StructNode(std::string SomeName, bool Packed, size_t Align, std::vector<std::string> SomeTypeParameters, std::vector<Field> SomeFields, bool Exported) : Name(SomeName), IsPacked(Packed), Alignment(Align), TypeParameters(SomeTypeParameters), Fields(SomeFields), IsExported(Exported) {}
};

class ClassNode : public ASTNode {
public:
    std::string Name{""};
    bool IsPacked{};
    size_t Alignment{};
    std::vector<std::string> TypeParameters{};
    std::vector<std::pair<std::string, std::string>> ValueParameters{};
    std::vector<Field> Fields{};
    std::vector<std::unique_ptr<FunctionNode>> Methods{};
    std::unique_ptr<FunctionNode> Constructor{};
    std::unique_ptr<FunctionNode> Destructor{};
    std::vector<uint8_t> FieldVisibility{};
    std::map<std::string, uint8_t> MethodVisibility{};
    bool IsExported{};
    ClassNode(std::string SomeName, bool Packed, size_t Align, std::vector<std::string> SomeTypeParameters, std::vector<Field> SomeFields, std::vector<std::unique_ptr<FunctionNode>> SomeMethods, std::unique_ptr<FunctionNode> SomeConstructor, std::unique_ptr<FunctionNode> SomeDestructor, std::vector<uint8_t> SomeFieldVisibility, std::map<std::string, uint8_t> SomeMethodVisibility, bool Exported) : Name(SomeName), IsPacked(Packed), Alignment(Align), TypeParameters(SomeTypeParameters), Fields(SomeFields), Methods(std::move(SomeMethods)), Constructor(std::move(SomeConstructor)), Destructor(std::move(SomeDestructor)), FieldVisibility(SomeFieldVisibility), MethodVisibility(SomeMethodVisibility), IsExported(Exported) {}
};

class ClassInstantiationNode : public ASTNode {
public:
    std::string ClassName{};
    std::string VariableName{};
    std::vector<std::unique_ptr<ASTNode>> Arguments{};
    ClassInstantiationNode(std::string Class, std::string Variable, std::vector<std::unique_ptr<ASTNode>> SomeArguments) : ClassName(Class), VariableName(Variable), Arguments(std::move(SomeArguments)) {}
};

class MemberAccessNode : public ASTNode {
public:
    std::unique_ptr<ASTNode> Object{};
    std::string FieldName{""};
    
    MemberAccessNode(std::unique_ptr<ASTNode> SomeObject, std::string SomeField) : Object(std::move(SomeObject)), FieldName(SomeField) {}
};

class MethodCallNode : public ASTNode {
public:
    std::unique_ptr<ASTNode> Object{};
    std::string MethodName{};
    std::vector<std::unique_ptr<ASTNode>> Arguments{};
    std::string TypeArgument{};

    MethodCallNode(std::unique_ptr<ASTNode> SomeObject, std::string Method, std::vector<std::unique_ptr<ASTNode>> SomeArguments, std::string TypeArgument = "") : Object(std::move(SomeObject)), MethodName(Method), Arguments(std::move(SomeArguments)), TypeArgument(TypeArgument) {}
};

class VolatileLLVMNode : public ASTNode {
public:
    std::vector<std::string> Arguments{};
    std::string IRString{};
    VolatileLLVMNode(std::vector<std::string> SomeArguments, std::string IR) : Arguments(std::move(SomeArguments)), IRString(IR) {}
};

class StreamNode : public ASTNode {
public:
    bool IsOutput{};
    std::vector<std::unique_ptr<ASTNode>> Segments{};
    StreamNode(bool Output, std::vector<std::unique_ptr<ASTNode>> SomeSegments) : IsOutput(Output), Segments(std::move(SomeSegments)) {}
};

class TypeNode : public ASTNode {
public:
    std::string TypeName{};
    TypeNode(std::string Name) : TypeName(Name) {}
};

class EndlNode : public ASTNode {};
class FlushNode : public ASTNode {};

class BlockNode : public ASTNode {
public:
    std::vector<std::unique_ptr<ASTNode>> Body{};

    BlockNode(std::vector<std::unique_ptr<ASTNode>> SomeBody) : Body(std::move(SomeBody)) {}
};

class ThreadBlockNode : public ASTNode {
public:
    std::string ThreadName{};
    std::vector<std::unique_ptr<ASTNode>> Body{};

    ThreadBlockNode(std::string Name, std::vector<std::unique_ptr<ASTNode>> SomeBody) : ThreadName(std::move(Name)), Body(std::move(SomeBody)) {}
};

class SpawnNode : public ASTNode {
public:
    std::string ThreadName{};

    SpawnNode(std::string Name) : ThreadName(std::move(Name)) {}
};

class EscapeNode : public ASTNode {};

class NamespaceNode : public ASTNode {
public:
    std::string Name{};
    bool IsExported{};
    std::vector<std::unique_ptr<ASTNode>> Body{};

    NamespaceNode(std::string SomeName, bool Exported, std::vector<std::unique_ptr<ASTNode>> SomeBody) : Name(SomeName), IsExported(Exported), Body(std::move(SomeBody)) {}
};

class QualifiedNameNode : public ASTNode {
public:
    std::string Namespace{};
    std::string Name{};

    QualifiedNameNode(std::string SomeNamespace, std::string SomeName) : Namespace(SomeNamespace), Name(SomeName) {}
};

class ImportNode : public ASTNode {
public:
    std::string ModuleName{""};
    
    ImportNode(std::string Name) : ModuleName(Name) {}
};

class ModuleNode : public ASTNode {
public:
    std::string ModuleName{""};
    bool IsExport{};
    ModuleNode(std::string Name, bool Export) : ModuleName(Name), IsExport(Export) {}
};
