#pragma once
#include "HashTable.h"
#include "Value.h"
#include <vector>
#include <string>

enum class EEntryType {
    Cmd,
    Var,
    Const,
    CmdPtr
};

enum class ECmd {
    JMP, JZ, SET,
    ADD, SUB, MUL, DIV, NEG,
    AND, OR, NOT,
    CMPE, CMPNE, CMPL, CMPLE, CMPG, CMPGE,
    INP, OUT,
    DUP, POP
};

struct PostfixEntry {
    EEntryType type;
    int index;
    int line = 0;
};

class Poliz {
private:
    std::vector<PostfixEntry> entries;
    int currentLine = 1;

public:
    void clear() { entries.clear(); }

    int writeCmd(ECmd cmd);
    int writeVar(int varIndex);
    int writeConst(int constIndex);
    int writeCmdPtr(int ptr);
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
