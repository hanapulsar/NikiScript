#pragma once
#include "Token.h"
#include "HashTable.h"
#include <string>
#include <vector>

class Lexer {
private:
    enum class EState { S, Ai, Ac, Acol, Adot, Areal, Aless, Agreater, Astr, E, F };

    std::vector<Token> tokens;
    IdentifierHashTable varTable;
    std::vector<Value> constTable;
    
    std::string errorMsg;
    int errorPos = -1;

    static bool isSpecChar(char c);

    int addConst(Value value);

    bool addWordToken(const std::string& word, int pos);
    bool addConstToken(const std::string& numStr, int pos);
    bool addSpecToken(char c, int pos);

public:
    bool analyze(const std::string& input);

    const std::vector<Token>& getTokens() const { return tokens; }
    
    IdentifierHashTable& getVarTable() { return varTable; }
    const IdentifierHashTable& getVarTable() const { return varTable; }

    const std::vector<Value>& getConstTable() const { return constTable; }

    const std::string& getErrorMsg() const { return errorMsg; }
    int getErrorPos() const { return errorPos; }
};
