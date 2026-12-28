// parser.hpp
#pragma once

#include "lexer.hpp"
#include "ast.hpp"
#include <iostream>

class Parser {
private:
    Lexer& SomeLexer;
    Token CurrentToken;

    std::string ParseTypeName();
public:
    std::map<std::string, std::vector<std::string>> GenericInstantiations{};
    std::map<std::string, std::string> GenericBaseNames{};
    
    Parser(Lexer& L) : SomeLexer(L) {
        Advance();
    }

    void Advance() {
        CurrentToken = SomeLexer.GetNextToken();
    }

    bool Match(TokenType Type) {
        if (CurrentToken.Type == Type) {
            Advance();
            return true;
        }
        return false;
    }

    void Consume(TokenType Expected, const std::string& Text, const std::string& ErrorMessage) {
        if (CurrentToken.Type != Expected || CurrentToken.Text != Text) {
            throw std::runtime_error(ErrorMessage + " (got: " + CurrentToken.Text + ")");
        }
        Advance();
    }

    void Consume(TokenType Expected, const std::string& ErrorMessage) {
        if (CurrentToken.Type != Expected) {
            throw std::runtime_error(ErrorMessage + " (got: " + CurrentToken.Text + ")");
        }
        Advance();
    }

    std::unique_ptr<ASTNode> ParseNumber();
    std::unique_ptr<ASTNode> ParseIdT(bool IsExported);
    std::unique_ptr<ASTNode> ParseDefine(bool IsExported);
    std::unique_ptr<ASTNode> ParsePrimary();
    std::unique_ptr<ASTNode> ParseExpression(int MinimumPrecedence = 0);
    std::unique_ptr<ASTNode> ParsePrefix();
    std::unique_ptr<ASTNode> ParseInfix(std::unique_ptr<ASTNode> Left, int Precedence);
    std::unique_ptr<ASTNode> ParseConstDeclaration(bool IsModDefined, bool IsExported);
    std::unique_ptr<ASTNode> ParseVariableDeclaration(bool Exported);
    std::unique_ptr<ASTNode> ParseAssignment();
    std::unique_ptr<ASTNode> ParseDelete();
    std::unique_ptr<ASTNode> ParseIf();
    std::unique_ptr<ASTNode> ParseFor();
    std::unique_ptr<ASTNode> ParseWhile();
    std::unique_ptr<ASTNode> ParseSwitch();
    std::unique_ptr<ContractNode> ParseContract(const std::string& Kind);
    std::unique_ptr<ASTNode> ParseFunction(bool Exported, std::vector<std::string> TypeParameters = {}, std::vector<std::pair<std::string, std::string>> ValueParameters = {});
    std::unique_ptr<ASTNode> ParseReturn();
    std::unique_ptr<ASTNode> ParseReturnVal();
    std::unique_ptr<ASTNode> ParseStatement(bool Exported);
    std::unique_ptr<ASTNode> ParseStruct(bool IsPacked, bool Exported = false, std::vector<std::string> TypeParameters = {}, std::vector<std::pair<std::string, std::string>> ValueParameters = {});
    std::unique_ptr<ASTNode> ParseClass(bool IsPacked, bool Exported = false, std::vector<std::string> TypeParameters = {}, std::vector<std::pair<std::string, std::string>> ValueParameters = {});
    std::unique_ptr<ASTNode> ParseInlineLLVM();
    std::unique_ptr<ASTNode> ParseStream();
    std::unique_ptr<ASTNode> ParseBlock();
    std::unique_ptr<ASTNode> ParseThreadBlock();
    std::unique_ptr<ASTNode> ParseSpawn();
    std::unique_ptr<ASTNode> ParseEscape();
    std::unique_ptr<ASTNode> ParseNamespace(bool IsExported);
    std::unique_ptr<ASTNode> ParseModule();
    std::unique_ptr<ASTNode> ParseImport();
    std::unique_ptr<ASTNode> ParseTopLevel();
    std::vector<std::unique_ptr<ASTNode>> ParseProgram(bool RequireModule = false);
    int GetPrecedence(const Token& SomeToken);
};