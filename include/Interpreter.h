#pragma once
#include "Poliz.h"
#include "HashTable.h"
#include "Value.h"
#include <vector>
#include <string>

class Interpreter {
public:
    struct StackItem {
        enum class Kind { VarRef, LocalVarRef, Val } kind = Kind::Val;
        Value val;
        int varRef = -1;
    };

    enum class EStatus {
        Running,
        WaitingInput,
        Finished
    };

private:
    struct CallFrame {
        int returnAddr = 0;
        std::vector<Value> locals;
        std::vector<bool> initialized;
    };

    const Poliz& poliz;
    IdentifierHashTable& varTable;
    const std::vector<Value>& constTable;

    std::vector<StackItem> stack;
    std::vector<CallFrame> callStack;
    std::vector<std::string> outputs;
    int pos = 0;
    int pendingInputVar = -1;
    bool pendingInputIsLocal = false;

    Value popVal();
    void pushVal(const Value& val);
    void pushElm(const PostfixEntry& entry);
    void setVarAndPop(const Value& val);

    void printDebugState() const;

public:
    Interpreter(const Poliz& p,
                IdentifierHashTable& vars,
                const std::vector<Value>& consts);

    void reset();
    EStatus step();
    void provideInput(const std::string& inputStr);

    // Консольный запуск 
    void run(bool stepByStep = false);

    // GUI
    int getPos() const { return pos; }
    const std::vector<StackItem>& getStack() const { return stack; }
    const std::vector<std::string>& getOutputs() const { return outputs; }
    std::string getPendingInputVarName() const;
};
