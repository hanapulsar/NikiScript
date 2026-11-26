#pragma once
#include <string>

enum class ELexType {
    VarKey,     // var
    Begin,      // begin
    End,        // end
    While,      // while
    Do,         // do
    Read,       // read
    Write,      // write
    Assign,     // :=
    Ao,         // + -
    Rel,        // < > =
    Semicolon,  // ;
    Comma,      // ,
    Dot,        // .
    OpenParen,  // (
    CloseParen, // )
    Var,
    Const
};

struct Token {
    ELexType type;
    int index;
    int pos;
    std::string raw;
};

inline const char* tokenTypeToString(ELexType type) {
    switch (type) {
        case ELexType::VarKey:     return "VarKey";
        case ELexType::Begin:      return "Begin";
        case ELexType::End:        return "End";
        case ELexType::While:      return "While";
        case ELexType::Do:         return "Do";
        case ELexType::Read:       return "Read";
        case ELexType::Write:      return "Write";
        case ELexType::Assign:     return "Assign";
        case ELexType::Ao:         return "Ao";
        case ELexType::Rel:        return "Rel";
        case ELexType::Semicolon:  return "Semicolon";
        case ELexType::Comma:      return "Comma";
        case ELexType::Dot:        return "Dot";
        case ELexType::OpenParen:  return "OpenParen";
        case ELexType::CloseParen: return "CloseParen";
        case ELexType::Var:        return "Var";
        case ELexType::Const:      return "Const";
    }
    return "Unknown";
};
