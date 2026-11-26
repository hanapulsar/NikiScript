#pragma once
#include <string>

enum class ELexType {
    Begin,
    End
    //
};

struct Token {
    ELexType type;
    std::string raw;
};