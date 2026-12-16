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
    {7,  "if",    ELexType::If},
    {8,  "then",  ELexType::Then},
    {9,  "else",  ELexType::Else},
    {10, "goto",  ELexType::Goto},
    {11, "case",  ELexType::Case},
    {12, "of",    ELexType::Of},
    {13, "and",   ELexType::And},
    {14, "or",    ELexType::Or},
    {15, "not",   ELexType::Not},
    {16, "function", ELexType::Function},
    {17, "return", ELexType::Return},
    {18, ":=",    ELexType::Assign},
    {19, "+",     ELexType::Ao},
    {20, "-",     ELexType::Ao},
    {21, "*",     ELexType::Mul},
    {22, "/",     ELexType::Mul},
    {23, "<",     ELexType::Rel},
    {24, ">",     ELexType::Rel},
    {25, "=",     ELexType::Rel},
    {26, "<=",    ELexType::Rel},
    {27, ">=",    ELexType::Rel},
    {28, "<>",    ELexType::Rel},
    {29, ";",     ELexType::Semicolon},
    {30, ",",     ELexType::Comma},
    {31, ":",     ELexType::Colon},
    {32, ".",     ELexType::Dot},
    {33, "(",     ELexType::OpenParen},
    {34, ")",     ELexType::CloseParen}
};

const int TERMINAL_COUNT = sizeof(TERMINAL_TABLE) / sizeof(TERMINAL_TABLE[0]);
const int KEYWORD_COUNT = 18;

bool Lexer::isSpecChar(char c) {
    return c == '+' || c == '-' || c == '*' || c == '/' || c == '=' ||
           c == ';' || c == ',' || c == '.' || c == '(' || c == ')';
}

int Lexer::addConst(Value value) {
    for (int i = 0; i < static_cast<int>(constTable.size()); ++i) {
        if (constTable[i].type == value.type && constTable[i] == value) return i;
    }
    constTable.push_back(value);
    return static_cast<int>(constTable.size()) - 1;
}

bool Lexer::addWordToken(const std::string& word, int pos, int line) {
    if (word.size() > 255) {
        errorMsg = "Слишком длинный идентификатор (максимум 255 символов): " + word;
        errorPos = pos;
        return false;
    }

    for (int i = 0; i < KEYWORD_COUNT; ++i) {
        if (word == TERMINAL_TABLE[i].symbol) {
            tokens.push_back({TERMINAL_TABLE[i].type, TERMINAL_TABLE[i].index, pos, line, word});
            return true;
        }
    }

    int varIndex = varTable.insertOrGet(word);
    tokens.push_back({ELexType::Var, varIndex, pos, line, word});
    return true;
}

bool Lexer::addConstToken(const std::string& numStr, int pos, int line) {
    try {
        if (numStr.find('.') != std::string::npos) {
            double val = std::stod(numStr);
            int constIndex = addConst(Value(val));
            tokens.push_back({ELexType::Const, constIndex, pos, line, numStr});
        } else {
            long long val = std::stoll(numStr);
            if (val > 32767) {
                errorMsg = "Константа превышает допустимый предел 32767: " + numStr;
                errorPos = pos;
                return false;
            }
            int constIndex = addConst(Value(static_cast<int>(val)));
            tokens.push_back({ELexType::Const, constIndex, pos, line, numStr});
        }
        return true;
    } catch (...) {
        errorMsg = "Некорректная числовая константа: " + numStr;
        errorPos = pos;
        return false;
    }
}

bool Lexer::addSpecToken(char c, int pos, int line) {
    std::string sym(1, c);
    for (int i = KEYWORD_COUNT; i < TERMINAL_COUNT; ++i) {
        if (sym == TERMINAL_TABLE[i].symbol) {
            tokens.push_back({TERMINAL_TABLE[i].type, TERMINAL_TABLE[i].index, pos, line, sym});
            return true;
        }
    }
    errorMsg = "Неизвестный спецсимвол: " + sym;
    errorPos = pos;
    return false;
}

bool Lexer::analyze(const std::string& input) {
    tokens.clear();
    varTable.clear();
    constTable.clear();
    errorMsg.clear();
    errorPos = -1;

    EState state = EState::S;
    std::string buf = "";
    size_t startPos = 0;
    int curLine = 1;
    int startLine = 1;
    size_t i = 0;
    char quoteChar = '\'';

    while (state != EState::E && state != EState::F) {
        char c = (i < input.size()) ? input[i] : '\0';
        unsigned char uc = static_cast<unsigned char>(c);

        switch (state) {
            case EState::S: {
                if (std::isspace(uc)) {
                    if (c == '\n') curLine++;
                    i++;
                } else if (std::isalpha(uc)) {
                    buf += c;
                    startPos = i;
                    startLine = curLine;
                    state = EState::Ai;
                    i++;
                } else if (std::isdigit(uc)) {
                    buf += c;
                    startPos = i;
                    startLine = curLine;
                    state = EState::Ac;
                    i++;
                } else if (c == ':') {
                    buf += c;
                    startPos = i;
                    startLine = curLine;
                    state = EState::Acol;
                    i++;
                } else if (c == '<') {
                    buf = c;
                    startPos = i;
                    startLine = curLine;
                    state = EState::Aless;
                    i++;
                } else if (c == '>') {
                    buf = c;
                    startPos = i;
                    startLine = curLine;
                    state = EState::Agreater;
                    i++;
                } else if (c == '\'' || c == '\"') {
                    quoteChar = c;
                    buf.clear();
                    startPos = i;
                    startLine = curLine;
                    state = EState::Astr;
                    i++;
                } else if (isSpecChar(c)) {
                    if (!addSpecToken(c, static_cast<int>(i), curLine)) {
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
                    if (!addWordToken(buf, static_cast<int>(startPos), startLine)) {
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
                } else if (c == '.') {
                    buf += c;
                    state = EState::Adot;
                    i++;
                } else if (std::isalpha(uc)) {
                    errorMsg = "Идентификатор не может начинаться с цифры (символ '" + std::string(1, c) + "')";
                    errorPos = static_cast<int>(i);
                    state = EState::E;
                } else {
                    if (!addConstToken(buf, static_cast<int>(startPos), startLine)) {
                        state = EState::E;
                    } else {
                        buf.clear();
                        state = EState::S;
                    }
                }
                break;

            case EState::Adot:
                if (std::isdigit(uc)) {
                    buf += c;
                    state = EState::Areal;
                    i++;
                } else {
                    errorMsg = "После точки в числе ожидается цифра";
                    errorPos = static_cast<int>(i);
                    state = EState::E;
                }
                break;

            case EState::Areal:
                if (std::isdigit(uc)) {
                    buf += c;
                    i++;
                } else if (std::isalpha(uc) || c == '.') {
                    errorMsg = "Некорректная запись вещественного числа";
                    errorPos = static_cast<int>(i);
                    state = EState::E;
                } else {
                    if (!addConstToken(buf, static_cast<int>(startPos), startLine)) {
                        state = EState::E;
                    } else {
                        buf.clear();
                        state = EState::S;
                    }
                }
                break;

            case EState::Acol:
                if (c == '=') {
                    tokens.push_back({ELexType::Assign, 18, static_cast<int>(startPos), startLine, ":="});
                    buf.clear();
                    state = EState::S;
                    i++;
                } else {
                    tokens.push_back({ELexType::Colon, 31, static_cast<int>(startPos), startLine, ":"});
                    buf.clear();
                    state = EState::S;
                }
                break;

            case EState::Aless:
                if (c == '=') {
                    tokens.push_back({ELexType::Rel, 26, static_cast<int>(startPos), startLine, "<="});
                    buf.clear();
                    state = EState::S;
                    i++;
                } else if (c == '>') {
                    tokens.push_back({ELexType::Rel, 28, static_cast<int>(startPos), startLine, "<>"});
                    buf.clear();
                    state = EState::S;
                    i++;
                } else {
                    tokens.push_back({ELexType::Rel, 23, static_cast<int>(startPos), startLine, "<"});
                    buf.clear();
                    state = EState::S;
                }
                break;

            case EState::Agreater:
                if (c == '=') {
                    tokens.push_back({ELexType::Rel, 27, static_cast<int>(startPos), startLine, ">="});
                    buf.clear();
                    state = EState::S;
                    i++;
                } else {
                    tokens.push_back({ELexType::Rel, 24, static_cast<int>(startPos), startLine, ">"});
                    buf.clear();
                    state = EState::S;
                }
                break;
            
            case EState::Astr:
                if (c == '\0' || c == '\n') {
                    errorMsg = "Незакрытая строковая константа";
                    errorPos = static_cast<int>(startPos);
                    state = EState::E;
                } else if (c == quoteChar) {
                    int constIdx = addConst(Value(buf));
                    tokens.push_back({ELexType::Const, constIdx, static_cast<int>(startPos), startLine, quoteChar + buf + quoteChar});
                    buf.clear();
                    state = EState::S;
                    i++;
                } else {
                    buf += c;
                    i++;
                }
                break;

            default:
                state = EState::E;
                break;
        }
    }

   return state == EState::F;
}
