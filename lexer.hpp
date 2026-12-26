// lexer.hpp
#pragma once

#include "token.hpp"

class Lexer {
private:
    std::string Source{};
    int Cursor{};
public:
    Lexer(std::string SomeSource) {
        Source = SomeSource;
        Cursor = 0;
    }

    Token GetNextToken() {
        while (Cursor < Source.length() && std::isspace(Source[Cursor])) {
            Cursor++;
        }

        if (Cursor >= Source.length()) {
            return {TokenType::EndOfFile, "", 0};
        }

        char CurrentCharacter{Source[Cursor]};

        if (CurrentCharacter == '/' && Cursor + 1 < Source.length() && Source[Cursor + 1] == '/') {
            while (Cursor < Source.length() && Source[Cursor] != '\n') {
                Cursor++;
            }
            return GetNextToken();
        }

        if (CurrentCharacter == '/' && Cursor + 1 < Source.length() && Source[Cursor + 1] == '*') {
            Cursor += 2;
            bool Closed{false};
            while (Cursor + 1 < Source.length()) {
                if (Source[Cursor] == '*' && Source[Cursor + 1] == '/') {
                    Cursor += 2;
                    Closed = true;
                    break;
                }
                Cursor++;
            }
            if (!Closed) throw std::runtime_error("unterminated block comment");
            return GetNextToken();
        }

        if (Cursor + 1 < Source.length()) {
            std::string TwoCharacters{Source.substr(Cursor, 2)};
            for (const auto& O : OperatorList) {
                if (TwoCharacters == O) {
                    Cursor += 2;
                    return {TokenType::Operator, TwoCharacters, 0};
                }
            }
        }

        std::string StringCharacter{CurrentCharacter};
        for (const auto& O : OperatorList) {
            if (StringCharacter == O) {
                Cursor++;
                return {TokenType::Operator, StringCharacter, 0};
            }
        }

        for (const auto& P : PunctuationList) {
            if (StringCharacter == P) {
                Cursor++;
                return {TokenType::Punctuation, StringCharacter, 0};
            }
        }

        for (const auto& C : CurlList) {
            if (StringCharacter == C) {
                Cursor++;
                return {TokenType::Curl, StringCharacter, 0};
            }
        }

        if (std::isdigit(CurrentCharacter)) {
            if (CurrentCharacter == '0' && Cursor + 1 < Source.length() && (Source[Cursor + 1] == 'x' || Source[Cursor + 1] == 'X')) {
                Cursor += 2;
                std::string HexString{};
                while (Cursor < Source.length() && std::isxdigit(Source[Cursor])) {
                    HexString += Source[Cursor++];
                }
                if (HexString.empty()) throw std::runtime_error("invalid hex literal");
                return {TokenType::Integer, "0x" + HexString, std::stoi(HexString, nullptr, 16)};
            }
            if (CurrentCharacter == '0' && Cursor + 1 < Source.length() && (Source[Cursor + 1] == 'b' || Source[Cursor + 1] == 'B')) {
                std::string BinaryString{};
                while (Cursor < Source.length()) {
                    if (Source[Cursor] == '0' && Cursor + 1 < Source.length() && (Source[Cursor + 1] == 'b' || Source[Cursor + 1] == 'B')) {
                        Cursor += 2;
                        continue;
                    }
                    if (Source[Cursor] == '_') {
                        Cursor++;
                        continue;
                    }
                    if (Source[Cursor] == '0' || Source[Cursor] == '1') {
                        BinaryString += Source[Cursor++];
                    } else {
                        break;
                    }
                }
                if (BinaryString.empty() || BinaryString.length() > 64) {
                    throw std::runtime_error("binary literal must be between 1 and 64 bits");
                }
                uint64_t Bits{std::stoull(BinaryString, nullptr, 2)};
                return {TokenType::Integer, "0b" + BinaryString, static_cast<int>(Bits), Bits, static_cast<unsigned int>(BinaryString.length())};
            }
            std::string NumberString{""};
            size_t DotCount{0};

            while (Cursor < Source.length() && (std::isdigit(Source[Cursor]) || Source[Cursor] == '.')) {
                if (Source[Cursor] == '.') {
                    DotCount++;
                }
                NumberString += Source[Cursor];
                Cursor++;
            }

            if (DotCount == 1) {
                return {TokenType::Real, NumberString, 0};
            } else if (DotCount == 0) {
                int Value{std::stoi(NumberString)};
                return {TokenType::Integer, NumberString, Value};
            } else {
                throw std::runtime_error(NumberString + " is not a valid number representation");
            }
        }

        if (CurrentCharacter == 'R' && Cursor + 1 < Source.length() && Source[Cursor + 1] == '"') {
            Cursor += 3;
            std::string RawString{""};
            while (Cursor < Source.length() && !(Source[Cursor] == ')' && Source[Cursor + 1] == '"')) {
                RawString += Source[Cursor];
                Cursor++;
            }
            if (Cursor < Source.length()) Cursor += 2;
            return {TokenType::String, RawString, 0};
        }

        if (CurrentCharacter == '\'') {
            Cursor++;
            if (Cursor >= Source.length()) throw std::runtime_error("unterminated character literal");
            char Value{Source[Cursor++]};
            if (Value == '\\') {
                if (Cursor >= Source.length()) throw std::runtime_error("unterminated escape sequence in character literal");
                char Escape{Source[Cursor++]};
                switch (Escape) {
                    case 'n': Value = '\n'; break;
                    case 'r': Value = '\r'; break;
                    case 't': Value = '\t'; break;
                    case '0': Value = '\0'; break;
                    case '\\': Value = '\\'; break;
                    case '\'': Value = '\''; break;
                    case '"': Value = '"'; break;
                    default: throw std::runtime_error(std::string("unknown escape sequence: \\") + Escape);
                }
            }
            if (Cursor >= Source.length() || Source[Cursor] != '\'') {
                throw std::runtime_error("expected closing single quote in character literal");
            }
            Cursor++;
            return {TokenType::Character, std::string(1, Value), static_cast<unsigned char>(Value)};
        }

        if (CurrentCharacter == '"') {
            Cursor++;
            std::string String{};
            while (Cursor < Source.length() && Source[Cursor] != '"') {
                char Character{Source[Cursor++]};
                if (Character == '\\') {
                    if (Cursor >= Source.length()) throw std::runtime_error("unterminated escape sequence in string literal");
                    char Escape{Source[Cursor++]};
                    switch (Escape) {
                        case 'n': String += '\n'; break;
                        case 'r': String += '\r'; break;
                        case 't': String += '\t'; break;
                        case '0': String += '\0'; break;
                        case '\\': String += '\\'; break;
                        case '"': String += '"'; break;
                        case '\'': String += '\''; break;
                        default: throw std::runtime_error(std::string("unknown escape sequence: \\") + Escape);
                    }
                } else {
                    String += Character;
                }
            }
            if (Cursor >= Source.length() || Source[Cursor] != '"') {
                throw std::runtime_error("unterminated string literal");
            }
            Cursor++;
            return {TokenType::String, String, 0};
        }
        
        if (std::isalnum(CurrentCharacter) || CurrentCharacter == '_') {
            std::string IdentifierString{""};
            while (Cursor < Source.length() && (std::isalnum(Source[Cursor]) || Source[Cursor] == '_')) {
                IdentifierString += Source[Cursor];
                Cursor++;
            }

            for (const auto& T : TypeList) {
                if (IdentifierString == T) {
                    return {TokenType::Type, IdentifierString, 0};
                }
            }

            for (const auto& K : KeywordList) {
                if (IdentifierString == K) {
                    return {TokenType::Keyword, IdentifierString, 0};
                }
            }

            for (const auto& O : OperatorList) {
                if (IdentifierString == O) {
                    return {TokenType::Operator, IdentifierString, 0};
                }
            }

            return {TokenType::Identifier, IdentifierString, 0};
        }

        Cursor++;
        return {TokenType::Unknown, std::string(1, CurrentCharacter), 0};
    }
};