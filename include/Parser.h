#pragma once
#include "Token.h"
#include "HashTable.h"
#include "Poliz.h"
#include <vector>
#include <string>

class Parser {
private:
    const std::vector<Token>& tokens;
    IdentifierHashTable& varTable;
    Poliz& poliz;

    size_t pos = 0;
    std::string errorMsg;
    int errorPos = -1;

    const Token* current() const;
    bool check(ELexType type) const;
    void next();
    void setError(const std::string& msg);

public:

    bool parse();

    const std::string& getErrorMsg() const { return errorMsg; }
    int getErrorPos() const { return errorPos; }
};
