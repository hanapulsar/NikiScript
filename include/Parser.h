#pragma once
#include "Token.h"
#include "HashTable.h"
#include "Poliz.h"
#include <vector>
#include <string>
#include <unordered_map>

class Parser {
private:
    const std::vector<Token>& tokens;
    IdentifierHashTable& varTable;
    Poliz& poliz;

    size_t pos = 0;
    std::string errorMsg;
    int errorPos = -1;
    bool inFunction = false;
    std::unordered_map<std::string, int> localVars;

    struct PendingGoto {
        std::string label;
        int polizPtrIndex;
        int pos;
    };

    std::unordered_map<std::string, int> labels;
    std::vector<PendingGoto> pendingGotos;

    const Token* current() const;
    const Token* peek(int offset = 1) const;
    bool check(ELexType type) const;
    void next();
    void setError(const std::string& msg);
    void syncLine();

    bool Program();
    bool VarList();
    bool FuncDecl();
    bool FuncCall();
    bool emitVarRef(const std::string& name);
    bool StmtList();
    bool Statement();
    bool CaseStatement();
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
