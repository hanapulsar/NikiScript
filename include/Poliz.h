#pragma once
#include "HashTable.h"
#include "Value.h"
#include <vector>
#include <string>

enum class EEntryType {
    Cmd,
    Var,
    LocalVar,
    Const,
    CmdPtr,
    Func
};

enum class ECmd {
    JMP, JZ, SET,
    ADD, SUB, MUL, DIV, NEG,
    AND, OR, NOT,
    CMPE, CMPNE, CMPL, CMPLE, CMPG, CMPGE,
    DUP, POP,
    CALL, RET, RET_VOID,
    INP, OUT
};

struct FuncInfo {
    std::string name;
    int startAddr;
    int paramCount;
    int localCount;
};

struct PostfixEntry {
    EEntryType type;
    int index;
    int line = 0;
};

class Poliz {
private:
    std::vector<PostfixEntry> entries;
    std::vector<FuncInfo> functions;
    int currentLine = 1;

public:
    void clear() {
        entries.clear();
        functions.clear();
    }

    int writeCmd(ECmd cmd);
    int writeVar(int varIndex);
    int writeLocalVar(int localIndex);
    int writeConst(int constIndex);
    int writeCmdPtr(int ptr);
    int writeFuncRef(int funcIndex);
    int addFunction(const FuncInfo& info);
    int findFunction(const std::string& name) const;
    const FuncInfo& getFunction(int idx) const { return functions.at(idx); }
    void setCmdPtr(int entryIndex, int newPtr);
    void setCurrentLine(int line) { currentLine = line; }
    
    int size() const { return static_cast<int>(entries.size()); }
    const PostfixEntry& at(int idx) const { return entries.at(idx); }
    const std::vector<PostfixEntry>& getEntries() const { return entries; }

    static const char* cmdToString(ECmd cmd);
    void print(const IdentifierHashTable& varTable,
               const std::vector<Value>& constTable,
               int highlightPos = -1) const;
};
