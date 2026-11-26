#pragma once
#include "Token.h"
#include <vector>
#include <string>

class Lexer {
private:
    enum class EState { S, Ai, Ac, Acol, Assign, Aspec, E, F };

    std::vector<Token> tokens;
    std::vector<std::string> tempVarNames; // TODO change to HashTable
    std::vector<int> constTable;
    
    std::string errorMsg;
    int errorPos = -1;

    static bool isSpecChar(char c);

    int addVar(const std::string& name);
    int addConst(int value);

    bool addWordToken(const std::string& word, int pos);
    bool addConstToken(const std::string& numStr, int pos);
    bool addSpecToken(char c, int pos);

public:
    bool analyze(const std::string& input);

    //getters
    
};
