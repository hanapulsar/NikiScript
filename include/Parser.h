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

    bool Program();
    bool VarList();
    bool StmtList();
    bool Statement();
    bool Expr();
    bool OrExpr();
    bool AndExpr();
    bool NotExpr();
    bool RelExpr();
    bool ArithExpr();
    bool Term();
    bool Factor();

public:
    Parser(const std::vector<Token>& toks,
           IdentifierHashTable& vars,
           Poliz& outPoliz);

    bool parse();

    const std::string& getErrorMsg() const { return errorMsg; }
    int getErrorPos() const { return errorPos; }
};
