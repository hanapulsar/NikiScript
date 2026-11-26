#include "Lexer.h"
#include <cctype>

struct TermEntry {
    int index;
    const char* symbol;
    ELexType type;
};

const TermEntry TERMINAL_TABLE[] = {
    {0,  "var",   ELexType::VarKey},
    {1,  "begin", ELexType::Begin},
    {2,  "end",   ELexType::End},
    {3,  "while", ELexType::While},
    {4,  "do",    ELexType::Do},
    {5,  "read",  ELexType::Read},
    {6,  "write", ELexType::Write},
    {7,  ":=",    ELexType::Assign},
    {8,  "+",     ELexType::Ao},
    {9,  "-",     ELexType::Ao},
    {10, "<",     ELexType::Rel},
    {11, ">",     ELexType::Rel},
    {12, "=",     ELexType::Rel},
    {13, ";",     ELexType::Semicolon},
    {14, ",",     ELexType::Comma},
    {15, ".",     ELexType::Dot},
    {16, "(",     ELexType::OpenParen},
    {17, ")",     ELexType::CloseParen}
};

const int TERMINAL_COUNT = sizeof(TERMINAL_TABLE) / sizeof(TERMINAL_TABLE[0]);

bool Lexer::isSpecChar(char c) {
    return c == '+' || c == '-' || c == '<' || c == '>' || c == '=' ||
           c == ';' || c == ',' || c == '.' || c == '(' || c == ')';
}

int Lexer::addVar(const std::string& name) {
    for (int i = 0; i < static_cast<int>(tempVarNames.size()); ++i) {
        if (tempVarNames[i] == name) return i;
    }
    tempVarNames.push_back(name);
    return static_cast<int>(tempVarNames.size()) - 1;
}

int Lexer::addConst(int value) {
    for (int i = 0; i < static_cast<int>(constTable.size()); ++i) {
        if (constTable[i] == value) return i;
    }
    constTable.push_back(value);
    return static_cast<int>(constTable.size()) - 1;
}

bool Lexer::addWordToken(const std::string& word, int pos) {
    if (word.size() > 255) {
        errorMsg = "Слишком длинный идентификатор (максимум 255 символов): " + word;
        errorPos = pos;
        return false;
    }

    for (int i = 0; i <= 6; ++i) {
        if (word == TERMINAL_TABLE[i].symbol) {
            tokens.push_back({TERMINAL_TABLE[i].type, TERMINAL_TABLE[i].index, pos, word});
            return true;
        }
    }

    int varIndex = addVar(word);
    tokens.push_back({ELexType::Var, varIndex, pos, word});
    return true;
}

bool Lexer::addConstToken(const std::string& numStr, int pos) {
    try {
        long long val = std::stoll(numStr);
        if (val > 32767) {
            errorMsg = "Константа превышает допустимый предел 32767: " + numStr;
            errorPos = pos;
            return false;
        }
        int constIndex = addConst(static_cast<int>(val));
        tokens.push_back({ELexType::Const, constIndex, pos, numStr});
        return true;
    } catch (...) {
        errorMsg = "Некорректная числовая константа: " + numStr;
        errorPos = pos;
        return false;
    }
}

bool Lexer::addSpecToken(char c, int pos) {
    std::string sym(1, c);
    for (int i = 7; i < TERMINAL_COUNT; ++i) {
        if (sym == TERMINAL_TABLE[i].symbol) {
            tokens.push_back({TERMINAL_TABLE[i].type, TERMINAL_TABLE[i].index, pos, sym});
            return true;
        }
    }
    errorMsg = "Неизвестный спецсимвол: " + sym;
    errorPos = pos;
    return false;
}

bool Lexer::analyze(const std::string& input) {
    tokens.clear();
    tempVarNames.clear();
    constTable.clear();
    errorMsg.clear();
    errorPos = -1;

    EState state = EState::S;
    std::string buf = "";
    size_t startPos = 0;
    size_t i = 0;

    while (state != EState::E && state != EState::F) {
        char c = (i < input.size()) ? input[i] : '\0';
        unsigned char uc = static_cast<unsigned char>(c);

        switch (state) {
            case EState::S: {
                if (std::isspace(uc)) {
                    i++;
                } else if (std::isalpha(uc)) {
                    buf += c;
                    startPos = i;
                    state = EState::Ai;
                    i++;
                } else if (std::isdigit(uc)) {
                    buf += c;
                    startPos = i;
                    state = EState::Ac;
                    i++;
                } else if (c == ':') {
                    buf += c;
                    startPos = i;
                    state = EState::Acol;
                    i++;
                } else if (isSpecChar(c)) {
                    if (!addSpecToken(c, static_cast<int>(i))) {
                        state = EState::E;
                    }
                    i++;
                } else if (c == '\0') {
                    state = EState::F;
                } else {
                    errorMsg = "Err in Lexer in '" + std::string(1, c) +"'";
                    errorPos = static_cast<int>(i);
                    state = EState::E;
                }
                break;
            }
            case EState::Ai:
                if (std::isalnum(uc)) {
                    buf += c;
                    i++;
                } else  {
                    if (!addWordToken(buf, static_cast<int>(startPos))) {
                        state = EState::E;
                    } else {
                        buf.clear();
                        state = EState::S;
                    }
                }
                break;
                
            case EState::Ac:
                if (std::isdigit(uc)) {
                    buf += c;
                    i++;
                } else if (std::isalpha(uc)) {
                    errorMsg = "Идентификатор не может начинаться с цифры (символ '" + std::string(1, c) + "')";
                    errorPos = static_cast<int>(i);
                    state = EState::E;
                } else {
                    if (!addConstToken(buf, static_cast<int>(startPos))) {
                        state = EState::E;
                    } else {
                        buf.clear();
                        state = EState::S;
                    }
                }
                break;

            case EState::Acol:
                if (c == '=') {
                    tokens.push_back({ELexType::Assign, 7, static_cast<int>(startPos), ":="});
                    buf.clear();
                    state = EState::S;
                    i++;
                } else {
                    errorMsg = "После ':' ожидается '='";
                    errorPos = static_cast<int>(i);
                    state = EState::E;
                }
                break;

            default:
                state = EState::E;
                break;
        }
    }

   return state == EState::F;
}
