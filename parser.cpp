// parser.cpp
#include "parser.hpp"

int Parser::GetPrecedence(const Token& SomeToken) {
    if (SomeToken.Type != TokenType::Operator) return -1;
    if (SomeToken.Text == "||") return 10;
    if (SomeToken.Text == "&&") return 20;
    if (SomeToken.Text == "|")  return 30;
    if (SomeToken.Text == "^")  return 35;
    if (SomeToken.Text == "&")  return 40;
    if (SomeToken.Text == "==" || SomeToken.Text == "!=") return 50;
    if (SomeToken.Text == "<" || SomeToken.Text == ">" || SomeToken.Text == "<=" || SomeToken.Text == ">=") return 60;
    if (SomeToken.Text == "<<" || SomeToken.Text == ">>") return 70;
    if (SomeToken.Text == "+" || SomeToken.Text == "-") return 80;
    if (SomeToken.Text == "*" || SomeToken.Text == "/" || SomeToken.Text == "%") return 90;
    return -1;
}

std::string Parser::ParseTypeName() {
    if (CurrentToken.Type != TokenType::Type && CurrentToken.Type != TokenType::Identifier) {
        throw std::runtime_error("expected type");
    }
    std::string Name{CurrentToken.Text};
    Advance();
    if (CurrentToken.Type == TokenType::Operator && CurrentToken.Text == "<") {
        Advance();
        std::vector<std::string> TypeArguments{};
        while (true) {
            if (CurrentToken.Type == TokenType::Integer) {
                TypeArguments.push_back(std::to_string(CurrentToken.NumberValue));
                Advance();
            } else if (CurrentToken.Type == TokenType::Type || CurrentToken.Type == TokenType::Identifier) {
                TypeArguments.push_back(ParseTypeName());
            } else {
                throw std::runtime_error("expected type or integer argument in generic instantiation");
            }
            if (CurrentToken.Type == TokenType::Punctuation && CurrentToken.Text == ",") {
                Advance();
            } else {
                break;
            }
        }
        if (CurrentToken.Type == TokenType::Operator && CurrentToken.Text == ">>") {
            CurrentToken.Text = ">";
        } else if (CurrentToken.Type == TokenType::Operator && CurrentToken.Text == ">") {
            Advance();
        } else {
            throw std::runtime_error("expected '>' after type arguments (got: " + CurrentToken.Text + ")");
        }

        std::string Mangled{Name};
        for (const auto& Argument : TypeArguments) {
            Mangled += "_" + Argument;
        }
        if (Name == "reserved") {
            return Mangled;
        }
        GenericInstantiations[Mangled] = TypeArguments;
        GenericBaseNames[Mangled] = Name;
        return Mangled;
    }
    return Name;
}

std::unique_ptr<ASTNode> Parser::ParseNumber() {
    double Value{static_cast<double>(CurrentToken.NumberValue)};
    uint64_t RawInteger{CurrentToken.BitWidth > 0 ? CurrentToken.RawBits : static_cast<uint64_t>(static_cast<uint32_t>(CurrentToken.NumberValue))};
    unsigned int Width{CurrentToken.BitWidth};
    bool IsReal{CurrentToken.Type == TokenType::Real};
    Match(CurrentToken.Type);

    return std::make_unique<NumberNode>(Value, IsReal, RawInteger, Width);
}

std::unique_ptr<ASTNode> Parser::ParseIdT(bool IsExported) {
    Match(TokenType::Type);
    if (CurrentToken.Type != TokenType::Identifier) {
        throw std::runtime_error("expected identifier after 'id_t'");
    }
    std::string Name{CurrentToken.Text};
    Advance();
    Consume(TokenType::Operator, "<-", "expected '<-' (initialise operator) in id_t declaration");
    auto Value{ParseExpression()};
    Consume(TokenType::Punctuation, ";", "expected ';' after id_t declaration");
    return std::make_unique<IdTNode>(Name, std::move(Value), IsExported);
}

std::unique_ptr<ASTNode> Parser::ParseDefine(bool IsExported) {
    Match(TokenType::Keyword);
    if (CurrentToken.Type != TokenType::Identifier) {
        throw std::runtime_error("expected id_t identifier after 'define'");
    }
    std::string IdTName{CurrentToken.Text};
    Advance();
    if (CurrentToken.Type != TokenType::Type && CurrentToken.Type != TokenType::Identifier) {
        throw std::runtime_error("expected type name after 'define'");
    }
    std::string NewTypeName{CurrentToken.Text};
    Advance();
    Consume(TokenType::Punctuation, ";", "expected ';' after define");
    return std::make_unique<DefineNode>(IdTName, NewTypeName, IsExported);
}

std::unique_ptr<ASTNode> Parser::ParsePrefix() {
    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "nil") {
        Advance();
        return std::make_unique<NullNode>();
    }
    if (CurrentToken.Type == TokenType::Integer || CurrentToken.Type == TokenType::Real) {
        return ParseNumber();
    }
    if (CurrentToken.Type == TokenType::Character) {
        char Value{CurrentToken.Text[0]};
        Advance();
        return std::make_unique<CharacterNode>(Value);
    }
    if (CurrentToken.Type == TokenType::String) {
        std::string Value{CurrentToken.Text};
        Advance();
        return std::make_unique<StringNode>(Value);
    }
    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "size_cast") {
        Advance();
        Consume(TokenType::Operator, "<", "expected '<' after 'size_cast'");
        if (CurrentToken.Type != TokenType::Type) {
            throw std::runtime_error("expected target type in size_cast");
        }
        std::string TargetType{CurrentToken.Text};
        Advance();
        Consume(TokenType::Operator, ">", "expected '>' after size_cast target type");
        Consume(TokenType::Curl, "(", "expected '(' after size_cast type");
        auto Value{ParseExpression()};
        Consume(TokenType::Curl, ")", "expected ')' after size_cast expression");
        return std::make_unique<SizeCastNode>(TargetType, std::move(Value));
    }
    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "bit_cast") {
        Match(TokenType::Keyword);
        Consume(TokenType::Operator, "<", "expected '<' after bit_cast");
        std::string TargetType{ParseTypeName()};
        Consume(TokenType::Operator, ">", "expected '>' after type in bit_cast");
        Consume(TokenType::Curl, "(", "expected '(' after bit_cast<T>");
        auto Expression{ParseExpression()};
        Consume(TokenType::Curl, ")", "expected ')' after expression in bit_cast");
        return std::make_unique<BitCastNode>(std::move(TargetType), std::move(Expression));
    }
    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "addr_cast") {
        Match(TokenType::Keyword);
        Consume(TokenType::Operator, "<", "expected '<' after addr_cast");
        std::string TargetType{ParseTypeName()};
        Consume(TokenType::Operator, ">", "expected '>' after type in addr_cast");
        Consume(TokenType::Curl, "(", "expected '(' after addr_cast<T>");
        auto Expression{ParseExpression()};
        Consume(TokenType::Curl, ")", "expected ')' after expression in addr_cast");
        return std::make_unique<AddrCastNode>(std::move(TargetType), std::move(Expression));
    }
    if (CurrentToken.Type == TokenType::Identifier) {
        std::string Name{CurrentToken.Text};
        Advance();
        std::unique_ptr<ASTNode> Result = std::make_unique<VariableNode>(Name);
        while (true) {
            if (CurrentToken.Type == TokenType::Punctuation && CurrentToken.Text == ".") {
                Advance();
                if (CurrentToken.Type != TokenType::Identifier) {
                    throw std::runtime_error("expected member name after '.'");
                }
                std::string MemberName{CurrentToken.Text};
                Advance();
                std::string TypeArgument{};
                if (CurrentToken.Type == TokenType::Operator && CurrentToken.Text == "<") {
                    Advance();
                    TypeArgument = ParseTypeName();
                    if (CurrentToken.Type == TokenType::Operator && CurrentToken.Text == ">>") {
                        CurrentToken.Text = ">";
                    } else {
                        Consume(TokenType::Operator, ">", "expected '>' after type argument");
                    }
                }
                if (CurrentToken.Type == TokenType::Curl && CurrentToken.Text == "(") {
                    Advance();
                    std::vector<std::unique_ptr<ASTNode>> Arguments{};
                    if (CurrentToken.Text != ")") {
                        while (true) {
                            Arguments.push_back(ParseExpression());
                            if (CurrentToken.Type == TokenType::Punctuation && CurrentToken.Text == ",") {
                                Advance();
                            } else {
                                break;
                            }
                        }
                    }
                    Consume(TokenType::Curl, ")", "expected ')' after method arguments");
                    Result = std::make_unique<MethodCallNode>(std::move(Result), MemberName, std::move(Arguments), TypeArgument);
                } else {
                    Result = std::make_unique<MemberAccessNode>(std::move(Result), MemberName);
                }
            } else if (CurrentToken.Type == TokenType::Curl && CurrentToken.Text == "[") {
                Advance();
                auto Index{ParseExpression()};
                Consume(TokenType::Curl, "]", "expected ']' after array index");
                Result = std::make_unique<ArrayAccessNode>(std::move(Result), std::move(Index));
            } else if (CurrentToken.Type == TokenType::Operator && CurrentToken.Text == "@") {
                Advance();
                if (CurrentToken.Type != TokenType::Identifier) {
                    throw std::runtime_error("expected name after '@'");
                }
                std::string MemberName{CurrentToken.Text};
                Advance();
                if (auto* Variable{dynamic_cast<VariableNode*>(Result.get())}) {
                    Result = std::make_unique<QualifiedNameNode>(Variable->Name, MemberName);
                } else if (CurrentToken.Type == TokenType::Curl && CurrentToken.Text == "(") {
                    Advance();
                    std::vector<std::unique_ptr<ASTNode>> Arguments{};
                    if (CurrentToken.Text != ")") {
                        while (true) {
                            Arguments.push_back(ParseExpression());
                            if (CurrentToken.Type == TokenType::Punctuation && CurrentToken.Text == ",") {
                                Advance();
                            } else {
                                break;
                            }
                        }
                    }
                    Consume(TokenType::Curl, ")", "expected ')' after arguments");
                    Result = std::make_unique<CallNode>(Name + "@" + MemberName, std::move(Arguments));
                } else {
                    throw std::runtime_error("'@' can only follow a namespace identifier");
                }
            } else if (CurrentToken.Type == TokenType::Curl && CurrentToken.Text == "(") {
                Advance();
                std::vector<std::unique_ptr<ASTNode>> Arguements{};
                if (CurrentToken.Type != TokenType::Curl || CurrentToken.Text != ")") {
                    while (true) {
                        Arguements.push_back(ParseExpression());
                        if (CurrentToken.Type == TokenType::Punctuation && CurrentToken.Text == ",") {
                            Advance();
                        } else {
                            break;
                        }
                    }
                }
                Consume(TokenType::Curl, ")", "expected ')' after function arguments");
                if (auto* Variable{dynamic_cast<VariableNode*>(Result.get())}) {
                    Result = std::make_unique<CallNode>(Variable->Name, std::move(Arguements));
                } else if (auto* QualifiedName{dynamic_cast<QualifiedNameNode*>(Result.get())}) {
                    Result = std::make_unique<CallNode>(QualifiedName->Namespace + "@" + QualifiedName->Name, std::move(Arguements));
                } else {
                    throw std::runtime_error("only identifiers can be called as functions");
                }
            } else {
                break;
            }
        }    
        return Result;
    }
    if (CurrentToken.Type == TokenType::Operator && CurrentToken.Text == "-") {
        Advance();
        auto Operand{ParsePrefix()};
        return std::make_unique<UnaryOperationNode>("-", std::move(Operand));
    }
    if (CurrentToken.Type == TokenType::Operator && CurrentToken.Text == "!") {
        Advance();
        auto Operand{ParsePrefix()};
        return std::make_unique<UnaryOperationNode>("!", std::move(Operand));
    }
    if (CurrentToken.Type == TokenType::Curl && CurrentToken.Text == "(") {
        Advance();
        auto Expression{ParseExpression()};
        Consume(TokenType::Curl, ")", "expected ')' after expression");
        return Expression;
    }
    throw std::runtime_error("expected an expression");
}

std::unique_ptr<ASTNode> Parser::ParseExpression(int MinimumPrecedence) {
    auto Left{ParsePrefix()};
    
    while (true) {
        int Precedence{GetPrecedence(CurrentToken)};
        if (Precedence < MinimumPrecedence || Precedence < 0) break;
        Left = ParseInfix(std::move(Left), Precedence);
    }

    return Left;
}

std::unique_ptr<ASTNode> Parser::ParseInfix(std::unique_ptr<ASTNode> Left, int Precedence) {
    std::string Operation{CurrentToken.Text};
    Advance();
    auto Right{ParseExpression(Precedence + 1)};
    return std::make_unique<BinaryOperationNode>(Operation, std::move(Left), std::move(Right));
}

std::unique_ptr<ASTNode> Parser::ParseConstDeclaration(bool IsModDefined, bool IsExported) {
    Match(TokenType::Keyword);
    if (CurrentToken.Type != TokenType::Type && CurrentToken.Type != TokenType::Identifier) {
        throw std::runtime_error("expected type after 'const'");
    }
    std::string TypeName{ParseTypeName()};
    if (CurrentToken.Type != TokenType::Identifier) {
        throw std::runtime_error("expected constant name after type");
    }
    std::string Name{CurrentToken.Text};
    Advance();
    size_t ArraySize{0};
    if (CurrentToken.Type == TokenType::Curl && CurrentToken.Text == "[") {
        Advance();
        if (CurrentToken.Type == TokenType::Integer) {
            ArraySize = CurrentToken.NumberValue;
            Advance();
        } else {
            throw std::runtime_error("expected array size in const declaration");
        }
        Consume(TokenType::Curl, "]", "expected ']' after array size");
    }
    Consume(TokenType::Operator, "<-", "expected '<-' (initialise operator) in const declaration");
    std::unique_ptr<ASTNode> Initialiser{};
    if (CurrentToken.Type == TokenType::Curl && CurrentToken.Text == "{") {
        Advance();
        std::vector<std::unique_ptr<ASTNode>> Elements{};
        if (CurrentToken.Type != TokenType::Curl || CurrentToken.Text != "}") {
            while (true) {
                Elements.push_back(ParseExpression());
                if (CurrentToken.Type == TokenType::Punctuation && CurrentToken.Text == ",") Advance();
                else break;
            }
        }
        Consume(TokenType::Curl, "}", "expected '}'");
        if (Elements.empty()) Initialiser = std::make_unique<ArrayInitialiserNode>();
        else Initialiser = std::make_unique<ArrayInitialiserNode>(std::move(Elements));
    } else if (CurrentToken.Type == TokenType::String) {
        std::string Value{CurrentToken.Text};
        Advance();
        Initialiser = std::make_unique<ArrayInitialiserNode>(Value);
    } else {
        Initialiser = ParseExpression();
    }

    Consume(TokenType::Punctuation, ";", "expected ';' after const declaration");
    return std::make_unique<ConstDeclarationNode>(TypeName, Name, ArraySize, IsModDefined, IsExported, std::move(Initialiser));
}

std::unique_ptr<ASTNode> Parser::ParseVariableDeclaration(bool Exported) {
    Match(TokenType::Keyword);
    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "const") {
        Advance();
        return ParseConstDeclaration(true, Exported);
    }
    if (CurrentToken.Type != TokenType::Type && CurrentToken.Type != TokenType::Identifier) {
        throw std::runtime_error("expected type");
    }
    bool IsHardwareType{
        CurrentToken.Text == "monitor_t" || CurrentToken.Text == "kb_t" ||
        CurrentToken.Text == "spk_t"     || CurrentToken.Text == "sport_t" ||
        CurrentToken.Text == "pport_t"   || CurrentToken.Text == "pstore_t" ||
        CurrentToken.Text == "sstore_t"  || CurrentToken.Text == "nic_t" ||
        CurrentToken.Text == "mic_t"     || CurrentToken.Text == "camera_t" ||
        CurrentToken.Text == "mouse_t"   || CurrentToken.Text == "thread"
    };
    bool IsUserType{CurrentToken.Type == TokenType::Identifier || IsHardwareType};
    std::string TypeName{ParseTypeName()};

    std::string VariableName{CurrentToken.Text};
    Consume(TokenType::Identifier, "expected name");

    size_t ArraySize{0};

    if (CurrentToken.Type == TokenType::Curl && CurrentToken.Text == "[") {
        Advance();
        if (CurrentToken.Type != TokenType::Integer) {
            throw std::runtime_error("expected unsigned integer array size");
        }
        ArraySize = CurrentToken.NumberValue;
        Advance();
        Consume(TokenType::Curl, "]", "expected ']'");
    }

    Consume(TokenType::Operator, "expected '<-' (initialise operator)");

    if (IsUserType && CurrentToken.Type == TokenType::Curl && CurrentToken.Text == "(") {
        Advance();
        std::vector<std::unique_ptr<ASTNode>> Arguments{};
        if (CurrentToken.Text != ")") {
            while (true) {
                Arguments.push_back(ParseExpression());
                if (CurrentToken.Type == TokenType::Punctuation && CurrentToken.Text == ",") {
                    Advance();
                } else {
                    break;
                }
            }
        }
        Consume(TokenType::Curl, ")", "expected ')'");
        Consume(TokenType::Punctuation, ";", "expected ';'");
        return std::make_unique<ClassInstantiationNode>(TypeName, VariableName, std::move(Arguments));
    }

    std::unique_ptr<ASTNode> Initialise{};

    if (CurrentToken.Type == TokenType::Curl && CurrentToken.Text == "{") {
        Advance();
        std::vector<std::unique_ptr<ASTNode>> Elements{};

        if (CurrentToken.Type != TokenType::Curl || CurrentToken.Text != "}") {
            while (true) {
                Elements.push_back(ParseExpression());
                if (CurrentToken.Type == TokenType::Punctuation && CurrentToken.Text == ",") {
                    Advance();
                } else {
                    break;
                }
            }
        }

        Consume(TokenType::Curl, "}", "expected '}'");

        if (Elements.empty()) {
            Initialise = std::make_unique<ArrayInitialiserNode>();
        } else {
            Initialise = std::make_unique<ArrayInitialiserNode>(std::move(Elements));
        }
    } else if (ArraySize > 0 && CurrentToken.Type == TokenType::String) {
        std::string Value{CurrentToken.Text};
        Advance();
        Initialise = std::make_unique<ArrayInitialiserNode>(Value);
    } else if (IsUserType && CurrentToken.Type == TokenType::Curl && CurrentToken.Text == "(") {
        Advance();
        std::vector<std::unique_ptr<ASTNode>> Arguments{};
        while (CurrentToken.Type != TokenType::Curl || CurrentToken.Text != ")") {
            Arguments.push_back(ParseExpression());
            if (CurrentToken.Text == ",") Advance();
            else break;
        }
        Consume(TokenType::Curl, ")", "expected ')'");
        Initialise = std::make_unique<ConstructorNode>(std::move(Arguments));
    } else {
        Initialise = ParseExpression();
    }
    
    Consume(TokenType::Punctuation, "expected ';'");

    return std::make_unique<VariableDeclarationNode>(TypeName, VariableName, ArraySize, Exported, std::move(Initialise));
}

std::unique_ptr<ASTNode> Parser::ParseAssignment() {
    auto Left{ParsePrefix()};
    Consume(TokenType::Operator, "=", "expected '=' in assignment");
    auto Value{ParseExpression()};
    Consume(TokenType::Punctuation, ";", "expected ';' after assignment");
    return std::make_unique<AssignmentNode>(std::move(Left), std::move(Value));
}

std::unique_ptr<ASTNode> Parser::ParseDelete() {
    Match(TokenType::Keyword);
    if (CurrentToken.Type != TokenType::Identifier) {
        throw std::runtime_error("expected identifier after delete");
    }
    std::string Name{CurrentToken.Text};
    Advance();
    Consume(TokenType::Punctuation, ";", "expected ';' after delete");
    return std::make_unique<DeleteNode>(Name);
}

std::unique_ptr<ASTNode> Parser::ParseIf() {
    Match(TokenType::Keyword);
    Consume(TokenType::Curl, "(", "expected '(' after if");
    auto Condition{ParseExpression()};
    Consume(TokenType::Curl, ")", "expected ')' after if condition");
    Consume(TokenType::Curl, "{", "expected '{' to start if body");
    std::vector<std::unique_ptr<ASTNode>> ThenBody{};
    while (CurrentToken.Type != TokenType::Curl || CurrentToken.Text != "}") {
        ThenBody.push_back(ParseStatement(false));
    }
    Consume(TokenType::Curl, "}", "expected '}' to close if body");
    std::vector<std::unique_ptr<ASTNode>> ElseBody{};
    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "else") {
        Advance();
        if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "if") {
            ElseBody.push_back(ParseIf());
        } else {
            Consume(TokenType::Curl, "{", "expected '{' to start else body");
            while (CurrentToken.Type != TokenType::Curl || CurrentToken.Text != "}") {
                ElseBody.push_back(ParseStatement(false));
            }
            Consume(TokenType::Curl, "}", "expected '}' to close else body");
        }
    }
    return std::make_unique<IfNode>(std::move(Condition), std::move(ThenBody), std::move(ElseBody));
}

std::unique_ptr<ASTNode> Parser::ParseFor() {
    Match(TokenType::Keyword);
    Consume(TokenType::Curl, "(", "expected '(' after for");
    bool DeclaresCounter{false};
    std::string CounterName{};
    std::string CounterType{};
    std::unique_ptr<ASTNode> InitialValue{};
    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "new") {
        DeclaresCounter = true;
        Advance();
        if (CurrentToken.Type != TokenType::Type) {
            throw std::runtime_error("expected counter type in for header");
        }
        CounterType = CurrentToken.Text;
        Advance();
        if (CurrentToken.Type != TokenType::Identifier) {
            throw std::runtime_error("expected counter name in for header");
        }
        CounterName = CurrentToken.Text;
        Advance();
        Consume(TokenType::Operator, "<-", "expected '<-' (initialise operator) in for header");
        InitialValue = ParseExpression();
    } else {
        if (CurrentToken.Type != TokenType::Identifier) {
            throw std::runtime_error("expected counter identifier in for header");
        }
        CounterName = CurrentToken.Text;
        Advance();
        Consume(TokenType::Operator, "=", "expected '=' in for header");
        InitialValue = ParseExpression();
    }
    Consume(TokenType::Punctuation, ";", "expected ';' after for initialiser");
    auto Condition{ParseExpression()};
    Consume(TokenType::Punctuation, ";", "expected ';' after for condition");
    if (CurrentToken.Type != TokenType::Identifier) {
        throw std::runtime_error("expected counter identifier in for increment");
    }
    std::string IncrementName{CurrentToken.Text};
    Advance();
    Consume(TokenType::Operator, "=", "expected '=' in for increment");
    auto IncrementValue{ParseExpression()};
    Consume(TokenType::Curl, ")", "expected ')' after for header");
    Consume(TokenType::Curl, "{", "expected '{' to begin for body");
    std::vector<std::unique_ptr<ASTNode>> Body{};
    while (CurrentToken.Type != TokenType::Curl || CurrentToken.Text != "}") {
        if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "new") {
            throw std::runtime_error("cannot declare variables inside a for loop body");
        }
        Body.push_back(ParseStatement(false));
    }
    Consume(TokenType::Curl, "}", "expected '}' to close for body");
    auto Increment{std::make_unique<AssignmentNode>(std::make_unique<VariableNode>(IncrementName), std::move(IncrementValue))};
    return std::make_unique<ForNode>(DeclaresCounter, CounterName, CounterType, std::move(InitialValue), std::move(Condition), std::move(Increment), std::move(Body));
}

std::unique_ptr<ASTNode> Parser::ParseWhile() {
    Match(TokenType::Keyword);
    Consume(TokenType::Curl, "(", "expected '(' after while");
    auto Condition{ParseExpression()};
    Consume(TokenType::Curl, ")", "expected ')' after while condition");
    Consume(TokenType::Curl, "{", "expected '{' to start while body");
    std::vector<std::unique_ptr<ASTNode>> Body{};
    while (CurrentToken.Type != TokenType::Curl || CurrentToken.Text != "}") {
        Body.push_back(ParseStatement(false));
    }
    Consume(TokenType::Curl, "}", "expected '}' to close while body");
    return std::make_unique<WhileNode>(std::move(Condition), std::move(Body));
}

std::unique_ptr<ASTNode> Parser::ParseSwitch() {
    Match(TokenType::Keyword);
    Consume(TokenType::Curl, "(", "expected '(' after switch");
    auto Expression{ParseExpression()};
    Consume(TokenType::Curl, ")", "expected ')' after switch expression");
    Consume(TokenType::Curl, "{", "expected '{' to begin switch body");

    std::vector<SwitchCase> Cases{};
    bool SawDefault{false};

    while (CurrentToken.Type != TokenType::Curl || CurrentToken.Text != "}") {
        if (CurrentToken.Type == TokenType::EndOfFile) {
            throw std::runtime_error("unexpected end of file inside switch body");
        }
        std::unique_ptr<ASTNode> CaseValue{nullptr};
        if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "case") {
            Advance();
            CaseValue = ParseExpression();
            Consume(TokenType::Operator, ":", "expected ':' after case value");
        } else if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "default") {
            if (SawDefault) {
                throw std::runtime_error("multiple 'default' labels in switch statement");
            }
            SawDefault = true;
            Advance();
            Consume(TokenType::Operator, ":", "expected ':' after default");
        } else {
            throw std::runtime_error("expected 'case' or 'default' inside switch statement body (got: " + CurrentToken.Text + ")");
        }
        std::vector<std::unique_ptr<ASTNode>> Body{};
        bool Scoped{false};
        if (CurrentToken.Type == TokenType::Curl && CurrentToken.Text == "{") {
            Scoped = true;
            Advance();
            while (CurrentToken.Type != TokenType::Curl || CurrentToken.Text != "}") {
                if (CurrentToken.Type == TokenType::EndOfFile) {
                    throw std::runtime_error("unexpected end of file inside braced case block");
                }
                Body.push_back(ParseStatement(false));
            }
            Consume(TokenType::Curl, "}", "expected '}' to close branced case block");
        } else {
            while ((CurrentToken.Type != TokenType::Curl || CurrentToken.Text != "}") && !(CurrentToken.Type == TokenType::Keyword && (CurrentToken.Text == "case" || CurrentToken.Text == "default"))) {
                if (CurrentToken.Type == TokenType::EndOfFile) {
                    throw std::runtime_error("unexpected end of file inside braced case block");
                }
                Body.push_back(ParseStatement(false));
            }
        }
        Cases.push_back({std::move(CaseValue), std::move(Body), Scoped});
    }
    Consume(TokenType::Curl, "}", "expected '}' to close switch body");
    return std::make_unique<SwitchNode>(std::move(Expression), std::move(Cases));
}

std::unique_ptr<ContractNode> Parser::ParseContract(const std::string& Kind) {
    Consume(TokenType::Curl, "(", "expected '(' after contract kind");
    auto Condition{ParseExpression()};
    Consume(TokenType::Punctuation, ",", "expected ',' after contract condition");
    if (CurrentToken.Type != TokenType::String) {
        throw std::runtime_error("expected message string in contract");
    }
    std::string Message{CurrentToken.Text};
    Advance();
    Consume(TokenType::Punctuation, ",", "expected ',' after contract message");
    if (CurrentToken.Type != TokenType::Identifier && !(CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "escape")) {
        throw std::runtime_error("expected action in contract ('escape' or a function)");
    }
    std::string Action{CurrentToken.Text};
    Advance();
    Consume(TokenType::Curl, ")", "expected ')' after contract action");
    return std::make_unique<ContractNode>(Kind, std::move(Condition), Message, Action);
}

std::unique_ptr<ASTNode> Parser::ParseFunction(bool Exported, std::vector<std::string> TypeParameters, std::vector<std::pair<std::string, std::string>> ValueParameters) {
    std::string ReturnType{ParseTypeName()};

    if (CurrentToken.Type != TokenType::Identifier) {
        throw std::runtime_error("expected an identifier after type");
    }
    std::string FunctionName{CurrentToken.Text};
    Advance();

    Consume(TokenType::Curl, "(", "expected left parenthesis '(' after identifier");

    std::vector<std::unique_ptr<ASTNode>> Parameters{};
    if (CurrentToken.Text == "void") {
        Advance();
    } else if (CurrentToken.Text != ")") {
        bool IsMax{false};
        bool IsNoCopy{false};
        bool IsConst{false};
        bool IsDefault{false};
        while (true) {
            if (IsMax) IsMax = false;
            if (IsNoCopy) IsNoCopy = false;
            if (IsConst) IsConst = false;
            if (IsDefault) IsDefault = false;
            if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "default") {
                IsDefault = true;
                Advance();
            }
            if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "const") {
                if (IsDefault) throw std::runtime_error("'default' cannot be combined with 'const'");
                IsConst = true;
                Advance();
                if (CurrentToken.Type != TokenType::Keyword || CurrentToken.Text != "nocopy") throw std::runtime_error("'const' as a parameter qualifier must be followed by 'nocopy' to promote a read only reference 'const nocopy'");
            }
            if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "nocopy") {
                if (IsDefault) throw std::runtime_error("'default' cannot be combined with 'nocopy'");
                IsNoCopy = true;
                Advance();
            }
            if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "max") {
                IsMax = true;
                Advance();
            }
            if (CurrentToken.Type != TokenType::Type && CurrentToken.Type != TokenType::Identifier) {
                throw std::runtime_error("expected a type in parameter list");
            }
            std::string ParameterType{ParseTypeName()};

            if (CurrentToken.Type != TokenType::Identifier) {
                throw std::runtime_error("expected a parameter name");
            }
            std::string ParameterName{CurrentToken.Text};
            Advance();

            size_t ArrayBound{0};

            if (CurrentToken.Type == TokenType::Curl && CurrentToken.Text == "[") {
                Advance();
                if (CurrentToken.Type == TokenType::Integer) {
                    ArrayBound = CurrentToken.NumberValue;
                    Advance();
                }
                Consume(TokenType::Curl, "]", "expected ']' in array parameter");
            }

            Parameters.push_back(std::make_unique<ParameterNode>(ParameterType, ParameterName, ArrayBound, IsMax, IsNoCopy, IsConst));

            if (CurrentToken.Type == TokenType::Punctuation && CurrentToken.Text == ",") {
                Advance();
            } else {
                break;
            }
        }
    }

    Consume(TokenType::Curl, ")", "expected right parenthesis ')' after parameters");

    std::vector<std::unique_ptr<ContractNode>> PreConditions{};
    std::vector<std::unique_ptr<ContractNode>> PostConditions{};

    if (CurrentToken.Type == TokenType::Operator && CurrentToken.Text == ":") {
        Advance();
        while (true) {
            if (CurrentToken.Text == "pre") {
                Advance();
                PreConditions.push_back(ParseContract("pre"));
            } else if (CurrentToken.Text == "post") {
                Advance();
                PostConditions.push_back(ParseContract("post"));
            } else {
                break;
            }
            if (CurrentToken.Type == TokenType::Punctuation && CurrentToken.Text == ",") Advance();
            else break;
        }
    }
    
    Consume(TokenType::Curl, "{", "expected left brace '{' to begin function body");
    
    std::vector<std::unique_ptr<ASTNode>> Body{};

    while (CurrentToken.Type != TokenType::Curl || CurrentToken.Text != "}") {
        if (CurrentToken.Type == TokenType::EndOfFile) {
            throw std::runtime_error("unexpected end of file inside function body");
        }
        Body.push_back(ParseStatement(Exported));
    }

    Consume(TokenType::Curl, "}", "expected right brace '}' to end function body");
    auto Node{std::make_unique<FunctionNode>(ReturnType, FunctionName, std::move(Parameters), std::move(Body), std::move(PreConditions), std::move(PostConditions), Exported)};
    Node->TypeParameters = TypeParameters;
    Node->ValueParameters = ValueParameters;
    return Node;
}

std::unique_ptr<ASTNode> Parser::ParseReturn() {
    Match(TokenType::Keyword);
    
    std::unique_ptr<ASTNode> ReturnValue{nullptr};

    if (CurrentToken.Type != TokenType::Punctuation || CurrentToken.Text != ";") {
        ReturnValue = ParseExpression();
    }
    Consume(TokenType::Punctuation, "expected ';' after return statement");

    return std::make_unique<ReturnNode>(std::move(ReturnValue));
}

std::unique_ptr<ASTNode> Parser::ParseReturnVal() {
    Match(TokenType::Keyword);
    auto Value{ParseExpression()};
    Consume(TokenType::Punctuation, ";", "expected ';' after returnval");
    return std::make_unique<ReturnValNode>(std::move(Value));
}

std::unique_ptr<ASTNode> Parser::ParseStatement(bool Exported) {
    if (CurrentToken.Type == TokenType::Curl && CurrentToken.Text == "{") {
        return ParseBlock();
    }
    if (CurrentToken.Type == TokenType::Keyword && (CurrentToken.Text == "ostream" || CurrentToken.Text == "istream")) {
        return ParseStream();
    }
    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "return") {
        return ParseReturn();
    }
    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "returnval") {
        return ParseReturnVal();
    }
    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "if") {
        return ParseIf();
    }
    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "for") {
        return ParseFor();
    }
    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "while") {
        return ParseWhile();
    }
    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "break") {
        Match(TokenType::Keyword);
        Consume(TokenType::Punctuation, ";", "expected ';' after break");
        return std::make_unique<BreakNode>();
    }
    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "switch") {
        return ParseSwitch();
    }
    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "contract_assert") {
        Advance();
        return ParseContract("contract_assert");
    }
    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "const") {
        Advance();
        return ParseConstDeclaration(false, Exported);
    }
    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "new") {
        return ParseVariableDeclaration(Exported);
    }
    if (CurrentToken.Type == TokenType::Punctuation && CurrentToken.Text == ".") {
        return ParseThreadBlock();
    }
    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "spawn") {
        return ParseSpawn();
    }
    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "escape") {
        return ParseEscape();
    }
    if (CurrentToken.Type == TokenType::Identifier) {
        auto Left{ParsePrefix()};
        if (CurrentToken.Type == TokenType::Operator && CurrentToken.Text == "=") {
            Advance();
            auto Value{ParseExpression()};
            Consume(TokenType::Punctuation, ";", "expected ';' after assignment");
            return std::make_unique<AssignmentNode>(std::move(Left), std::move(Value));
        }
        if (CurrentToken.Type == TokenType::Operator && CurrentToken.Text == "<<") {
            Advance();
            auto Right{ParseExpression()};
            Consume(TokenType::Punctuation, ";", "expected ';' after device bind");
            return std::make_unique<BinaryOperationNode>("<<", std::move(Left), std::move(Right));
        }
        Consume(TokenType::Punctuation, ";", "expected ';' after expression statement");
        return Left;
    }
    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "delete") {
        return ParseDelete();
    }
    if (CurrentToken.Type == TokenType::Integer || CurrentToken.Type == TokenType::Real) {
        return ParseNumber();
    }
    if (CurrentToken.Type == TokenType::Type && CurrentToken.Text == "id_t") {
        return ParseIdT(Exported);
    }
    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "volatile") {
        return ParseInlineLLVM();
    }
    throw std::runtime_error("unexpected token: " + CurrentToken.Text);
}

std::unique_ptr<ASTNode> Parser::ParseStruct(bool IsPacked, bool Exported, std::vector<std::string> TypeParameters, std::vector<std::pair<std::string, std::string>> ValueParameters) {
    Match(TokenType::Keyword);
    if (CurrentToken.Type != TokenType::Identifier) {
        throw std::runtime_error("expected struct name");
    }
    std::string Name{CurrentToken.Text};
    Advance();
    size_t Alignment{0};
    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "align") {
        Advance();
        Consume(TokenType::Curl, "(", "expected '(' after align");
        if (CurrentToken.Type != TokenType::Integer) {
            throw std::runtime_error("expected alignment value");
        }
        Alignment = CurrentToken.NumberValue;
        Advance();
        Consume(TokenType::Curl, ")", "expected ')' after alignment");
    }
    Consume(TokenType::Curl, "{", "expected '{' after struct name");
    std::vector<Field> Fields{};
    while (CurrentToken.Type != TokenType::Curl || CurrentToken.Text != "}") {
        if (CurrentToken.Type != TokenType::Type && CurrentToken.Type != TokenType::Identifier) {
            throw std::runtime_error("expected a type in struct field");
        }
        std::string FieldType{ParseTypeName()};
        if (CurrentToken.Type != TokenType::Identifier) {
            throw std::runtime_error("expected a field name");
        }
        std::string FieldName{CurrentToken.Text};
        Advance();
        std::string Bound{""};
        if (CurrentToken.Type == TokenType::Curl && CurrentToken.Text == "[") {
            Advance();
            if (CurrentToken.Type == TokenType::Integer) {
                Bound = std::to_string(CurrentToken.NumberValue);
                Advance();
            } else if (CurrentToken.Type == TokenType::Identifier) {
                Bound = CurrentToken.Text;
                Advance();
            } else {
                throw std::runtime_error("expected array bound in struct field");
            }
            Consume(TokenType::Curl, "]", "expected ']' after array bound");
        };
        Consume(TokenType::Punctuation, ";", "expected ';' after field");
        Fields.push_back({FieldType, FieldName, Bound});
    }
    Consume(TokenType::Curl, "}", "expected '}' to close struct");
    Consume(TokenType::Punctuation, ";", "expected ';' after struct");
    auto Node{std::make_unique<StructNode>(Name, IsPacked, Alignment, TypeParameters, std::move(Fields), Exported)};
    Node->ValueParameters = ValueParameters;
    return Node;
}

std::unique_ptr<ASTNode> Parser::ParseClass(bool IsPacked, bool Exported, std::vector<std::string> TypeParameters, std::vector<std::pair<std::string, std::string>> ValueParameters) {
    Match(TokenType::Keyword);
    if (CurrentToken.Type != TokenType::Identifier) {
        throw std::runtime_error("expected class name");
    }
    std::string Name{CurrentToken.Text};
    Advance();
    size_t Alignment{0};
    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "align") {
        Advance();
        Consume(TokenType::Curl, "(", "expected '(' after align");
        if (CurrentToken.Type != TokenType::Integer) {
            throw std::runtime_error("expected alignment value");
        }
        Alignment = CurrentToken.NumberValue;
        Advance();
        Consume(TokenType::Curl, ")", "expected ')' after alignment");
    }
    Consume(TokenType::Curl, "{", "expected '{' after class name");
    std::vector<Field> Fields{};
    std::unique_ptr<FunctionNode> Constructor{};
    std::unique_ptr<FunctionNode> Destructor{};
    std::vector<std::unique_ptr<FunctionNode>> Methods{};
    std::vector<uint8_t> FieldVisibility{};
    std::map<std::string, uint8_t> MethodVisibility{};
    bool CurrentPrivate{false};
    bool SawFirstSection{false};
    bool SawPrivate{false};
    while (CurrentToken.Type != TokenType::Curl || CurrentToken.Text != "}") {
        if (CurrentToken.Type == TokenType::Identifier && (CurrentToken.Text == "public" || CurrentToken.Text == "private")) {
            bool IsPrivate{CurrentToken.Text == "private"};
            Advance();
            Consume(TokenType::Operator, ":", "expected ':' after visibility specifier");
            SawFirstSection = true;
            CurrentPrivate = IsPrivate;
            if (IsPrivate) SawPrivate = true;
            continue;
        }
        if (!SawFirstSection) {
            throw std::runtime_error("class body must begin with 'public:' or 'private:'");
        }
        if (CurrentToken.Type == TokenType::Operator && CurrentToken.Text == "~") {
            Advance();
            if (CurrentToken.Type != TokenType::Identifier || CurrentToken.Text != Name) {
                throw std::runtime_error("expected class name in destructor");
            }
            Advance();
            Consume(TokenType::Curl, "(", "expected '(' in destructor");
            Consume(TokenType::Curl, ")", "expected ')' in destructor");
            Consume(TokenType::Curl, "{", "expected '{' in destructor body");
            std::vector<std::unique_ptr<ASTNode>> Body{};
            while (CurrentToken.Type != TokenType::Curl || CurrentToken.Text != "}") {
                Body.push_back(ParseStatement(false));
            }
            Consume(TokenType::Curl, "}", "expected '}' in destructor body");
            if (CurrentPrivate) {
                throw std::runtime_error("destructor of " + Name + " must be public");
            }
            Destructor = std::make_unique<FunctionNode>("void", "~" + Name, std::vector<std::unique_ptr<ASTNode>>{}, std::move(Body), std::vector<std::unique_ptr<ContractNode>>{}, std::vector<std::unique_ptr<ContractNode>>{}, Exported);
            continue; 
        }
        if (CurrentToken.Type == TokenType::Identifier && CurrentToken.Text == Name) {
            Advance();
            Consume(TokenType::Curl, "(", "expected '(' in constructor");
            std::vector<std::unique_ptr<ASTNode>> Parameters{};
            if (CurrentToken.Text != ")") {
                while (true) {
                    if (CurrentToken.Type != TokenType::Type) {
                        throw std::runtime_error("expected type in constructor parameters");
                    }
                    std::string ParameterType{ParseTypeName()};
                    if (CurrentToken.Type != TokenType::Identifier) {
                        throw std::runtime_error("expected parameter name");
                    }
                    std::string ParameterName{CurrentToken.Text};
                    Advance();
                    Parameters.push_back(std::make_unique<ParameterNode>(ParameterType, ParameterName, 0, false, false));
                    if (CurrentToken.Type == TokenType::Punctuation && CurrentToken.Text == ",") {
                        Advance();
                    } else {
                        break;
                    }
                }
            }
            Consume(TokenType::Curl, ")", "expected ')' in constructor");
            Consume(TokenType::Curl, "{", "expected '{' in constructor body");
            std::vector<std::unique_ptr<ASTNode>> Body{};
            while (CurrentToken.Type != TokenType::Curl || CurrentToken.Text != "}") {
                Body.push_back(ParseStatement(false));
            }
            Consume(TokenType::Curl, "}", "expected '}' in constructor body");
            if (CurrentPrivate) {
                throw std::runtime_error("constructor of " + Name + " must be public");
            }
            Constructor = std::make_unique<FunctionNode>("void", Name, std::move(Parameters), std::move(Body), std::vector<std::unique_ptr<ContractNode>>{}, std::vector<std::unique_ptr<ContractNode>>{}, Exported);
            continue;
        }
        if (CurrentToken.Type == TokenType::Type || CurrentToken.Type == TokenType::Identifier) {
            std::string TypeOrName{ParseTypeName()};
            if (CurrentToken.Type == TokenType::Identifier) {
                if (CurrentToken.Type != TokenType::Identifier) {
                    throw std::runtime_error("expected field or method name");
                }
                std::string MemberName{CurrentToken.Text};
                Advance();
                if (CurrentToken.Type == TokenType::Curl && CurrentToken.Text == "(") {
                    Advance();
                    std::vector<std::unique_ptr<ASTNode>> Parameters{};
                    if (CurrentToken.Text != ")") {
                        while (true) {
                            if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "nocopy") {
                                Advance();
                            }
                            if (CurrentToken.Type != TokenType::Type && CurrentToken.Type != TokenType::Identifier) {
                                throw std::runtime_error("expected parameter type in method");
                            }
                            std::string ParameterType{CurrentToken.Text};
                            Advance();
                            if (CurrentToken.Type != TokenType::Identifier) {
                                throw std::runtime_error("expected parameter name in method");
                            }
                            std::string ParameterName{CurrentToken.Text};
                            Advance();
                            size_t ArrayBound{0};
                            if (CurrentToken.Type == TokenType::Curl && CurrentToken.Text == "[") {
                                Advance();
                                if (CurrentToken.Type == TokenType::Integer) {
                                    ArrayBound = CurrentToken.NumberValue;
                                    Advance();
                                }
                                Consume(TokenType::Curl, "]", "expected ']' in method parameter");
                            }
                            Parameters.push_back(std::make_unique<ParameterNode>(ParameterType, ParameterName, ArrayBound, false, true));
                            if (CurrentToken.Type == TokenType::Punctuation && CurrentToken.Text == ",") {
                                Advance();
                            } else {
                                break;
                            }
                        }
                    }
                    Consume(TokenType::Curl, ")", "expected ')' after method parameters");
                    Consume(TokenType::Curl, "{", "expected '{' to begin method body");
                    std::vector<std::unique_ptr<ASTNode>> Body{};
                    while (CurrentToken.Type != TokenType::Curl || CurrentToken.Text != "}") {
                        Body.push_back(ParseStatement(false));
                    }
                    Consume(TokenType::Curl, "}", "expected '}' to end method body");
                    MethodVisibility[MemberName] = static_cast<uint8_t>(CurrentPrivate);
                    Methods.push_back(std::make_unique<FunctionNode>(TypeOrName, MemberName, std::move(Parameters), std::move(Body), std::vector<std::unique_ptr<ContractNode>>{}, std::vector<std::unique_ptr<ContractNode>>{}, Exported));
                    continue;
                }
                if (CurrentToken.Type == TokenType::Curl && CurrentToken.Text == "[") {
                    Advance();
                    std::string Bound{""};
                    if (CurrentToken.Type == TokenType::Integer) {
                        Bound = std::to_string(CurrentToken.NumberValue);
                        Advance();
                    } else if (CurrentToken.Type == TokenType::Identifier) {
                        Bound = CurrentToken.Text;
                        Advance();
                    } else {
                        throw std::runtime_error("expected array bound in class field");
                    }
                    Consume(TokenType::Curl, "]", "expected ']' after array bound");
                    Consume(TokenType::Punctuation, ";", "expected ';' after field");
                    Fields.push_back({TypeOrName, MemberName, Bound});
                    FieldVisibility.push_back(static_cast<uint8_t>(CurrentPrivate));
                    continue;
                }
                if (CurrentToken.Type == TokenType::Punctuation && CurrentToken.Text == ";") {
                    Advance();
                    Fields.push_back({TypeOrName, MemberName});
                    FieldVisibility.push_back(static_cast<uint8_t>(CurrentPrivate));
                    continue;
                }
                throw std::runtime_error("expected ';' or '(' after field or method name");
            }
        }
    }
    if (!SawFirstSection) {
        throw std::runtime_error("class body must contain 'public:' or 'private:'");
    }
    if (!SawPrivate) {
        throw std::runtime_error("class must contain at least one 'private:' section");
    }
    
    Consume(TokenType::Curl, "}", "expected '}' to close class");
    Consume(TokenType::Punctuation, ";", "expected ';' after class");
    if (!Constructor) {
        throw std::runtime_error("class '" + Name + "' is missing a constructor");
    }
    if (!Destructor) {
        throw std::runtime_error("class '" + Name + "' is missing a destructor");
    }
    auto Node{std::make_unique<ClassNode>(Name, IsPacked, Alignment, TypeParameters, std::move(Fields), std::move(Methods), std::move(Constructor), std::move(Destructor), FieldVisibility, MethodVisibility, Exported)};
    Node->ValueParameters = ValueParameters;
    return Node;
}

std::unique_ptr<ASTNode> Parser::ParseInlineLLVM() {
    Advance();
    if (CurrentToken.Type != TokenType::Identifier || CurrentToken.Text != "llvm") {
        throw std::runtime_error("expected 'llvm' after 'volatile'");
    }
    Advance();
    Consume(TokenType::Curl, "(", "expected '(' after 'volatile llvm'");
    std::vector<std::string> Arguments{};
    if (CurrentToken.Type == TokenType::Identifier) {
        while (true) {
            Arguments.push_back(CurrentToken.Text);
            Advance();
            if (CurrentToken.Type == TokenType::Punctuation && CurrentToken.Text == ",") {
                Advance();
            } else {
                break;
            }
        }
        Consume(TokenType::Curl, ")", "expected ')' after arguments");
        Consume(TokenType::Curl, "(", "expected '(' before IR string");
    }
    if (CurrentToken.Type != TokenType::String) {
        throw std::runtime_error("expected LLVM IR string");
    }
    std::string IRString{CurrentToken.Text};
    Advance();
    Consume(TokenType::Curl, ")", "expected ')' after IR string");
    Consume(TokenType::Punctuation, ";", "expected ';'");
    return std::make_unique<VolatileLLVMNode>(std::move(Arguments), IRString);
}

std::unique_ptr<ASTNode> Parser::ParseStream() {
    bool IsOutput{CurrentToken.Text == "ostream"};
    Advance();
    std::vector<std::unique_ptr<ASTNode>> Segments{};
    while (CurrentToken.Type == TokenType::Operator && ((IsOutput && CurrentToken.Text == "<<") || (!IsOutput && CurrentToken.Text == ">>"))) {
        Advance();
        if (CurrentToken.Type == TokenType::Type) {
            std::string TypeName{CurrentToken.Text};
            Advance();
            if (CurrentToken.Type == TokenType::Curl && CurrentToken.Text == "[") {
                Advance();
                if (CurrentToken.Type == TokenType::Curl && CurrentToken.Text == "]") {
                    Advance();
                    TypeName += "[]";
                } else if (CurrentToken.Type == TokenType::Integer) {
                    std::string Size{std::to_string(CurrentToken.NumberValue)};
                    Advance();
                    Consume(TokenType::Curl, "]", "expected ']' after array size");
                    TypeName += "[" + Size + "]";
                }
            }
            Segments.push_back(std::make_unique<TypeNode>(TypeName));
        } else if (CurrentToken.Type == TokenType::Identifier && CurrentToken.Text == "endl") {
            Advance();
            Segments.push_back(std::make_unique<EndlNode>());
        } else if (CurrentToken.Type == TokenType::Identifier && CurrentToken.Text == "flush") {
            Advance();
            Segments.push_back(std::make_unique<FlushNode>());
        } else {
            Segments.push_back(ParseExpression(71));
        }
    }
    Consume(TokenType::Punctuation, ";", "expected ';' after stream statement");
    return std::make_unique<StreamNode>(IsOutput, std::move(Segments));
}

std::unique_ptr<ASTNode> Parser::ParseBlock() {
    Consume(TokenType::Curl, "{", "expected '{' to begin block");
    std::vector<std::unique_ptr<ASTNode>> Body{};
    while (CurrentToken.Type != TokenType::Curl || CurrentToken.Text != "}") {
        Body.push_back(ParseStatement(false));
    }
    Consume(TokenType::Curl, "}", "expected '}' to close block");
    return std::make_unique<BlockNode>(std::move(Body));
}

std::unique_ptr<ASTNode> Parser::ParseThreadBlock() {
    Consume(TokenType::Punctuation, ".", "expected '.' before thread name");
    if (CurrentToken.Type != TokenType::Identifier) {
        throw std::runtime_error("expected thread identifier after '.'");
    }
    std::string ThreadName{CurrentToken.Text};
    Advance();
    Consume(TokenType::Curl, "{", "expected '{' to start thread block");
    std::vector<std::unique_ptr<ASTNode>> Body{};
    while (CurrentToken.Type != TokenType::Curl || CurrentToken.Text != "}") {
        if (CurrentToken.Type == TokenType::EndOfFile) {
            throw std::runtime_error("unexpected end of file inside thread block");
        }
        Body.push_back(ParseStatement(false));
    }
    Consume(TokenType::Curl, "}", "expected '}' to close thread block");
    return std::make_unique<ThreadBlockNode>(ThreadName, std::move(Body));
}

std::unique_ptr<ASTNode> Parser::ParseSpawn() {
    Match(TokenType::Keyword);
    if (CurrentToken.Type != TokenType::Identifier) {
        throw std::runtime_error("expected thread identifier after 'spawn'");
    }
    std::string ThreadName{CurrentToken.Text};
    Advance();
    Consume(TokenType::Punctuation, ";", "expected ';' after spawn statement");
    return std::make_unique<SpawnNode>(ThreadName);
}

std::unique_ptr<ASTNode> Parser::ParseEscape() {
    Match(TokenType::Keyword);
    Consume(TokenType::Punctuation, ";", "expected ';' after escape");
    return std::make_unique<EscapeNode>();
}

std::unique_ptr<ASTNode> Parser::ParseNamespace(bool IsExported) {
    Match(TokenType::Keyword);
    if (CurrentToken.Type != TokenType::Identifier) {
        throw std::runtime_error("expected namespace name");
    }
    std::string Name{CurrentToken.Text};
    Advance();
    Consume(TokenType::Curl, "{", "expected '{' to begin namespace");
    std::vector<std::unique_ptr<ASTNode>> Body{};
    while (CurrentToken.Type != TokenType::Curl || CurrentToken.Text != "}") {
        Body.push_back(ParseTopLevel());
    }
    Consume(TokenType::Curl, "}", "expected '}' to close namespace");
    Consume(TokenType::Punctuation, ";", "expected ';' after closing namespace");
    return std::make_unique<NamespaceNode>(Name, IsExported, std::move(Body));
}

std::unique_ptr<ASTNode> Parser::ParseModule() {
    bool IsExport{false};
    if (CurrentToken.Text == "export") {
        Advance();
        IsExport = true;
    }
    Consume(TokenType::Keyword, "module", "expected 'module'");
    Consume(TokenType::Operator, "<", "expected '<'");

    if (CurrentToken.Type != TokenType::Identifier) {
        throw std::runtime_error("expected module name");
    }
    std::string ModuleName{CurrentToken.Text};
    Advance();

    Consume(TokenType::Operator, ">", "expected '>'");
    Consume(TokenType::Punctuation, ";", "expected ';'");

    return std::make_unique<ModuleNode>(ModuleName, IsExport);
}

std::unique_ptr<ASTNode> Parser::ParseImport() {
    Match(TokenType::Keyword);
    Consume(TokenType::Operator, "<", "expected '<' after import");
    if (CurrentToken.Type != TokenType::Identifier) {
        throw std::runtime_error("expected module name after 'import <'");
    }
    std::string Name{CurrentToken.Text};
    Advance();
    Consume(TokenType::Operator, ">", "expected '>' after module name");
    Consume(TokenType::Punctuation, ";", "expected ';' after import");
    return std::make_unique<ImportNode>(Name);
}

std::unique_ptr<ASTNode> Parser::ParseTopLevel() {
    bool IsExported{false};

    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "module") {
        return ParseModule();
    }

    if (CurrentToken.Text == "export") {
        Advance();
        IsExported = true;
        if (CurrentToken.Text == "id_t") {
            return ParseIdT(true);
        }
        if (CurrentToken.Text == "define") {
            return ParseDefine(true);
        }
        if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "struct") {
            return ParseStruct(false, true);
        }
        if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "class") {
            return ParseClass(false, true);
        }
        if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "packed") {
            Advance();
            if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "struct") {
                return ParseStruct(true, true);
            }
            if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "class") {
                return ParseClass(true, true);
            }
            throw std::runtime_error("expected 'struct' or 'class' after 'packed'");
        }
        if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "namespace") {
            return ParseNamespace(true);
        }
    }

    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "generic") {
        Advance();
        Consume(TokenType::Operator, "<", "expected '<' after 'generic'");
        std::vector<std::string> TypeParameters{};
        std::vector<std::pair<std::string, std::string>> ValueParameters{};
        while (true) {
            if (CurrentToken.Type == TokenType::Type) {
                std::string ParameterType{CurrentToken.Text};
                Advance();
                if (CurrentToken.Type != TokenType::Identifier) {
                    throw std::runtime_error("expected value parameter name after type");
                }
                std::string ParameterName{CurrentToken.Text};
                Advance();
                ValueParameters.push_back({ParameterType, ParameterName});
            } else if (CurrentToken.Type == TokenType::Identifier) {
                TypeParameters.push_back(CurrentToken.Text);
                Advance();
            } else {
                throw std::runtime_error("expected type or value parameter in generic parameter list");
            }
            if (CurrentToken.Type == TokenType::Punctuation && CurrentToken.Text == ",") {
                Advance();
            } else {
                break;
            }
        }
        Consume(TokenType::Operator, ">", "expected '>' after type parameters");
        if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "struct") {
            return ParseStruct(false, IsExported, TypeParameters, ValueParameters);
        }

        if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "class") {
            return ParseClass(false, IsExported, TypeParameters, ValueParameters);
        }

        if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "packed") {
            Advance();
            if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "struct") {
                return ParseStruct(true, IsExported, TypeParameters, ValueParameters);
            }
            if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "class") {
                return ParseClass(true, IsExported, TypeParameters, ValueParameters);
            }
            throw std::runtime_error("expected 'struct' or 'class' after 'packed'");
        }

        if (CurrentToken.Type == TokenType::Type || CurrentToken.Type == TokenType::Identifier) {
            auto Function{ParseFunction(IsExported, TypeParameters, ValueParameters)};;
            return Function;
        }

        throw std::runtime_error("expected 'struct' or 'class' after 'generic<...>'");
    }

    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "struct") {
        return ParseStruct(false, false);
    }

    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "class") {
        return ParseClass(false, false);
    }

    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "packed") {
        Advance();
        if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "struct") {
            return ParseStruct(true, false);
        }
        if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "class") {
            return ParseClass(true, false);
        }
        throw std::runtime_error("expected 'struct' or 'class' after 'packed'");
    }

    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "namespace") {
        return ParseNamespace(false);
    }

    if (CurrentToken.Text == "import") {
        return ParseImport();
    }

    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "const") {
        Advance();
        return ParseConstDeclaration(false, true);
    }

    if (CurrentToken.Text == "new") {
        throw std::runtime_error("'new' declarations are not allowed at top level\nnote: declare them inside a function to slience the issue");
    }

    if (CurrentToken.Type == TokenType::Type && CurrentToken.Text == "id_t") {
        return ParseIdT(false);
    }

    if (CurrentToken.Type == TokenType::Keyword && CurrentToken.Text == "define") {
        return ParseDefine(false);
    }

    if (CurrentToken.Type == TokenType::Type || CurrentToken.Text == "id_t") {
        return ParseFunction(IsExported);
    }

    throw std::runtime_error("expected a function, module, structure, class or declaration at top level");
}

std::vector<std::unique_ptr<ASTNode>> Parser::ParseProgram(bool RequireModule) {
    std::vector<std::unique_ptr<ASTNode>> Program{};
    bool SawModule{false};

    while (CurrentToken.Type != TokenType::EndOfFile) {
        auto Node{ParseTopLevel()};
        if (dynamic_cast<ModuleNode*>(Node.get())) SawModule = true;
        Program.push_back(std::move(Node));
    }

    if (RequireModule && !SawModule) {
        throw std::runtime_error(".jcm file must declare 'module <name>;'");
    }
    if (!RequireModule && SawModule) {
        throw std::runtime_error(".jc file must not declare 'module'");
    }
    return Program;
}
