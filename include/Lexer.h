#pragma once
#include "Token.h"
#include <vector>
#include <string>

class Lexer {
private:
    enum class EState { S, Ai, Ac, Acol, Assign, Aspec, E, F };
    std::vector<Token> tokens;
    std::vector<std::string> tempVarNames; //change to HashTable

    std::string errorMsg;
    int errorPos = -1;

    int addVar(const std::string& name);
    int addConst(int value);
public:

    bool analyze(const std::string& input);
};
