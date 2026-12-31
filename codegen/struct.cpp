#include "../code_generator.hpp"

llvm::Value* CodeGenerator::GenerateStruct(StructNode* Node) {
    if (!Node->TypeParameters.empty()) {
        GenericStructs[Node->Name] = Node;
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
    StructAlignments[Node->Name] = Node->Alignment;
    return nullptr;
}