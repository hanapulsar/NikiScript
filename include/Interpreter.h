#pragma once
#include "Poliz.h"
#include "HashTable.h"
#include "Value.h"
#include <vector>

class Interpreter {
private:
    struct StackItem {
        enum class Kind { VarRef, Val } kind;
        Value val;
        int varRef = -1;
    };

    const Poliz& poliz;
    IdentifierHashTable& varTable;
    const std::vector<Value>& constTable;

    std::vector<StackItem> stack;
    int pos = 0;

    Value popVal();
    void pushVal(const Value& val);
    void pushElm(const PostfixEntry& entry);
    void setVarAndPop(const Value& val);

    void printDebugState() const;

public:
    Interpreter(const Poliz& p,
                IdentifierHashTable& vars,
                const std::vector<Value>& consts);

    void run(bool stepByStep = false);
};
