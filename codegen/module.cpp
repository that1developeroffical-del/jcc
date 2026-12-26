#include "../code_generator.hpp"

llvm::Value* CodeGenerator::GenerateNamespace(NamespaceNode* Node) {
    std::string OldNamespace{CurrentNamespace};
    CurrentNamespace = OldNamespace.empty() ? Node->Name : OldNamespace + "_" + Node->Name;
    for (auto& NodePointer : Node->Body) {
        std::string LocalName{};
        bool IsExported{false};
        if (auto* Function{dynamic_cast<FunctionNode*>(NodePointer.get())}) {
            IsExported = Function->IsExported; LocalName = Function->Name;
        } else if (auto* Variable{dynamic_cast<VariableDeclarationNode*>(NodePointer.get())}) {
            IsExported = Variable->IsExported; LocalName = Variable->VariableName;
        } else if (auto* Class{dynamic_cast<ClassNode*>(NodePointer.get())}) {
            IsExported = Class->IsExported; LocalName = Class->Name;
        } else if (auto* Structure{dynamic_cast<StructNode*>(NodePointer.get())}) {
            IsExported = Structure->IsExported; LocalName = Structure->Name;
        }
        if (IsExported) {
            ImportedSymbols[Node->Name + "@" + LocalName] = CurrentNamespace + "_" + LocalName;
        }
        if (auto* Function{dynamic_cast<FunctionNode*>(NodePointer.get())}) {
            Function->Name = CurrentNamespace + "_" + Function->Name;
        } else if (auto* Variable{dynamic_cast<VariableDeclarationNode*>(NodePointer.get())}) {
            Variable->VariableName = CurrentNamespace + "_" + Variable->VariableName;
        } else if (auto* Class{dynamic_cast<ClassNode*>(NodePointer.get())}) {
            Class->Name = CurrentNamespace + "_" + Class->Name;
        } else if (auto* Structure{dynamic_cast<StructNode*>(NodePointer.get())}) {
            Structure->Name = CurrentNamespace + "_" + Structure->Name;
        }
        Generate(NodePointer.get());
    }
    CurrentNamespace = OldNamespace;
    return nullptr;
}

llvm::Value* CodeGenerator::GenerateQualifiedName(QualifiedNameNode* Node) {
    std::string Key{Node->Namespace + "@" + Node->Name};
    std::string Mangled{ImportedSymbols.count(Key) ? ImportedSymbols[Key] : ""};
    if (!Mangled.empty()) {
        if (NamedConstants.count(Mangled)) return NamedConstants[Mangled];
        if (auto* Alloca{LookupVariable(Mangled)}) {
            return Builder.CreateLoad(Alloca->getAllocatedType(), Alloca, Mangled);
        }
    }
    if (NamedConstants.count(Node->Name)) return NamedConstants[Node->Name];
    if (auto* Alloca{LookupVariable(Node->Name)}) {
        return Builder.CreateLoad(Alloca->getAllocatedType(), Alloca, Node->Name);
    }
    throw std::runtime_error("unknown qualified name: " + Key);
}