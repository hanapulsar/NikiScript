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