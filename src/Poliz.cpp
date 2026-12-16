#include "Poliz.h"
#include <iostream>
#include <iomanip>

int Poliz::writeCmd(ECmd cmd) {
    entries.push_back({EEntryType::Cmd, static_cast<int>(cmd), currentLine});
    return static_cast<int>(entries.size()) - 1;
}

int Poliz::writeVar(int varIndex) {
    entries.push_back({EEntryType::Var, varIndex, currentLine});
    return static_cast<int>(entries.size()) - 1;
}

int Poliz::writeConst(int constIndex) {
    entries.push_back({EEntryType::Const, constIndex, currentLine});
    return static_cast<int>(entries.size()) - 1;
}

int Poliz::writeCmdPtr(int ptr) {
    entries.push_back({EEntryType::CmdPtr, ptr, currentLine});
    return static_cast<int>(entries.size()) - 1;
}

void Poliz::setCmdPtr(int entryIndex, int newPtr) {
    entries.at(entryIndex).index = newPtr;
}

const char* Poliz::cmdToString(ECmd cmd) {
    switch (cmd) {
        case ECmd::JMP:  return "JMP";
        case ECmd::JZ:   return "JZ";
        case ECmd::SET:  return "SET";
        case ECmd::ADD:  return "ADD";
        case ECmd::SUB:  return "SUB";
        case ECmd::MUL:  return "MUL";
        case ECmd::DIV:  return "DIV";
        case ECmd::NEG:  return "NEG";
        case ECmd::AND:  return "AND";
        case ECmd::OR:   return "OR";
        case ECmd::NOT:  return "NOT";
        case ECmd::CMPE: return "CMPE";
        case ECmd::CMPNE: return "CMPNE";
        case ECmd::CMPL: return "CMPL";
        case ECmd::CMPLE: return "CMPLE";
        case ECmd::CMPG: return "CMPG";
        case ECmd::CMPGE: return "CMPGE";
        case ECmd::INP:  return "INP";
        case ECmd::OUT:  return "OUT";
        case ECmd::DUP:  return "DUP";
        case ECmd::POP:  return "POP";
    }
    return "?";
}

void Poliz::print(const IdentifierHashTable& varTable,
                  const std::vector<Value>& constTable,
                  int highlightPos) const {
    std::cout << "\n=== POLIZ ===\n";
    for (int i = 0; i < static_cast<int>(entries.size()); ++i) {
        const auto& e = entries[i];
        std::cout << (i == highlightPos ? " -> " : "    ")
                  << "[" << std::setw(2) << i << "] ";

        switch (e.type) {
            case EEntryType::Cmd:
                std::cout << cmdToString(static_cast<ECmd>(e.index));
                break;
            case EEntryType::Var:
                std::cout << varTable.getByIndex(e.index).name << " (var)";
                break;
            case EEntryType::Const: {
                const Value& val = constTable.at(e.index);
                std::string str = val.isString() ? ("'" + val.toString() + "'") : val.toString();
                std::cout << str;
                break;
            }
            case EEntryType::CmdPtr:
                std::cout << "@" << e.index;
                break;
        }
        std::cout << "\n";
    }
    std::cout << "=============\n";
}
