// token.hpp
#pragma once

#include <cstdint>
#include <iostream>
#include <string>
#include <cctype>
#include <algorithm>

enum class TokenType : uint8_t {
    EndOfFile,
    Integer,
    Punctuation, // . , ;
    Identifier,
    Operator, // + - * / >> << > < >= <= == ! != <-
    Keyword,
    Type,
    Curl, // () [] {}
    Real,
    Character,
    String,
    Unknown
};

struct Token {
    TokenType Type{};
    std::string Text{};
    int NumberValue{};
    uint64_t RawBits{0};
    unsigned int BitWidth{0};
};

const std::string KeywordList[] {
    "new",
    "delete",
    "if",
    "else",
    "return",
    "returnval",
    "continue",
    "break",
    "case",
    "for",
    "while",
    "default",
    "const",
    "static",
    "nocopy",
    "nocontainer",
    "noexcept",
    "volatile",
    "align",
    "packed",
    "class",
    "struct",
    "enum",
    "spawn",
    "escape",
    "size_cast",
    "bit_cast",
    "addr_cast",
    "define",
    "import",
    "export",
    "module",
    "max",
    "ostream",
    "istream",
    "switch",
    "contract_assert",
    "nil",
    "namespace",
    "generic"
};

const std::string OperatorList[] {
    "+",
    "-",
    "*",
    "/",
    "<<",
    ">>",
    "<",
    ">",
    "!",
    "=",
    "==",
    ">=",
    "<=",
    "!=",
    "^",
    "%",
    "&&",
    "||",
    "&",
    "%",
    "|",
    "<-",
    "~",
    ":",
    "@"
};

const std::string TypeList[] {
    "int",
    "char",
    "float",
    "double",
    "long",
    "short",
    "void",
    "id_t",
    "monitor_t",
    "kb_t",
    "spk_t",
    "sport_t",
    "pport_t",
    "pstore_t",
    "sstore_t",
    "nic_t",
    "mic_t",
    "camera_t",
    "mouse_t",
    "thread",
    "addr_t",
    "int8_t",
    "int16_t",
    "int32_t",
    "int64_t",
    "uint8_t",
    "uint16_t",
    "uint32_t",
    "uint64_t"
};

const std::string CurlList[] {
    "(",
    ")",
    "{",
    "}",
    "[",
    "]"
};

const std::string PunctuationList[] {
    ".",
    ",",
    ";"
};
