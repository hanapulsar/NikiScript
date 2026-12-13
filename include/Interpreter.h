#pragma once
#include "Poliz.h"
#include "HashTable.h"
#include <vector>

class Interpreter {
private:
    struct StackItem {
        enum class Kind { VarRef, IntVal } kind;
        int data;
    };

    const Poliz& poliz;
    IdentifierHashTable& varTable;
    const std::vector<int>& constTable;

    std::vector<StackItem> stack;
    int pos = 0;

    int popVal();
    void pushVal(int val);
    void pushElm(const PostfixEntry& entry);
    void setVarAndPop(int val);
    void printDebugState() const;

public:
    Interpreter(const Poliz& p,
                IdentifierHashTable& vars,
                const std::vector<int>& consts);

    void run(bool stepByStep = false);
};
