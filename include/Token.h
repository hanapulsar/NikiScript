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
    If,         // if
    Then,       // then
    Else,       // else
    Goto,       // goto
    Case,       // case
    Of,         // of
    And,        // and
    Or,         // or
    Not,        // not
    Function,   // function
    Return,     // return
    Assign,     // :=
    Ao,         // + -
    Mul,        // * /
    Rel,        // < > =
    Semicolon,  // ;
    Comma,      // ,
    Colon,      // :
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
    int line = 1;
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
        case ELexType::If:         return "If";
        case ELexType::Then:       return "Then";
        case ELexType::Else:       return "Else";
        case ELexType::Goto:       return "Goto";
        case ELexType::Case:       return "Case";
        case ELexType::Of:         return "Of";
        case ELexType::And:        return "And";
        case ELexType::Or:         return "Or";
        case ELexType::Not:        return "Not";
        case ELexType::Function:   return "Function";
        case ELexType::Return:     return "Return";
        case ELexType::Assign:     return "Assign";
        case ELexType::Ao:         return "Ao";
        case ELexType::Mul:        return "Mul";
        case ELexType::Rel:        return "Rel";
        case ELexType::Semicolon:  return "Semicolon";
        case ELexType::Comma:      return "Comma";
        case ELexType::Colon:      return "Colon";
        case ELexType::Dot:        return "Dot";
        case ELexType::OpenParen:  return "OpenParen";
        case ELexType::CloseParen: return "CloseParen";
        case ELexType::Var:        return "Var";
        case ELexType::Const:      return "Const";
    }
    return "Unknown";
}
