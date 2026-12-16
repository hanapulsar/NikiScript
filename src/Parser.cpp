#include "Parser.h"
#include <iostream>

Parser::Parser(const std::vector<Token>& toks, IdentifierHashTable& vars, Poliz& outPoliz)
	: tokens(toks), varTable(vars), poliz(outPoliz), pos(0), errorPos(-1) {}

// navigation

const Token* Parser::current() const {
	if (pos < tokens.size()) {
		return &tokens[pos];
	}
	return nullptr;
}

const Token* Parser::peek(int offset) const {
    if (pos + offset < tokens.size()) {
        return &tokens[pos + offset];
    }
    return nullptr;
}

bool Parser::check(ELexType type) const {
    const Token* tok = current();
    return tok != nullptr && tok->type == type;
}

void Parser::next() {
    if (pos < tokens.size()) {
        pos++;
    }
}

void Parser::setError(const std::string& msg) {
    if (errorPos != -1) return;

    errorMsg = msg;
    const Token* tok = current();

    if (tok != nullptr) {
        errorPos = static_cast<int>(tok->pos);
    } else if (!tokens.empty()) {
        errorPos = static_cast<int>(tokens.back().pos + tokens.back().raw.size());
    } else {
        errorPos = 0;
    }
}

void Parser::syncLine() {
    if (current() != nullptr) {
        poliz.setCurrentLine(current()->line);
    }
}

bool Parser::emitVarRef(const std::string& name) {
    if (inFunction && localVars.count(name)) {
        poliz.writeLocalVar(localVars[name]);
        return true;
    }
    int idx = varTable.find(name);
    if (idx == -1 || !varTable.getByIndex(idx).declared) {
        setError("Semantic error: Use of undeclared variable '" + name + "'");
        return false;
    }
    poliz.writeVar(idx);
    return true;
}

// start

bool Parser::parse() {
    poliz.clear();
    pos = 0;
    errorPos = -1;
    errorMsg.clear();
    labels.clear();
    pendingGotos.clear();
    localVars.clear();
    inFunction = false;

    if (!Program()) return false;

    for (const auto& g : pendingGotos) {
        auto it = labels.find(g.label);
        if (it == labels.end()) {
            errorPos = g.pos;
            errorMsg = "Semantic error: Undefined label '" + g.label + "'";
            return false;
        }
        poliz.setCmdPtr(g.polizPtrIndex, it->second);
    }

    // leftover tokens
    if (current() != nullptr) {
        setError("Syntax error: Unexpected tokens after program end");
        return false;
    }

    return true;
}

// Rules

// <Program> -> { var <VarList> ; | <FuncDecl> } begin <StmtList> end .
bool Parser::Program() {
    int mainJump = -1;

    while (check(ELexType::VarKey) || check(ELexType::Function)) {
        if (check(ELexType::VarKey)) {
            next();
            if (!VarList()) return false;
            if (!check(ELexType::Semicolon)) {
                setError("Syntax error: Expected ';' after variable declarations");
                return false;
            }
            next();
        } else {
            if (mainJump == -1) {
                mainJump = poliz.writeCmdPtr(-1);
                poliz.writeCmd(ECmd::JMP);
            }
            if (!FuncDecl()) return false;
        }
    }

    if (mainJump != -1) {
        poliz.setCmdPtr(mainJump, poliz.size());
    }

    if (check(ELexType::Begin)) {
        next();
    } else {
        setError("Syntax error: Expected 'begin'");
        return false;
    }

    if (!StmtList()) return false;

    if (check(ELexType::End)) {
        next();
    } else {
        setError("Syntax error: Expected 'end'");
        return false;
    }

    if (check(ELexType::Dot)) {
        next();
    } else {
        setError("Syntax error: Expected '.' at the end of program");
        return false;
    }

    return true;
}

// <VarList> -> var { , var }
bool Parser::VarList() {
    if (!check(ELexType::Var)) {
        setError("Syntax error: Expected identifier in var list");
        return false;
    }

    auto declareOne = [&](const std::string& name) -> bool {
        if (inFunction) {
            if (localVars.count(name)) {
                setError("Semantic error: Duplicate local variable '" + name + "'");
                return false;
            }
            int slot = static_cast<int>(localVars.size());
            localVars[name] = slot;
            return true;
        }
        int idx = varTable.find(name);
        if (idx != -1 && varTable.getByIndex(idx).declared) {
            setError("Semantic error: Duplicate variable declaration '" + name + "'");
            return false;
        }
        varTable.getByIndex(idx).declared = true;
        return true;
    };

    if (!declareOne(current()->raw)) return false;
    next();

    while (check(ELexType::Comma)) {
        next(); // съели ','
        if (!check(ELexType::Var)) {
            setError("Syntax error: Expected identifier after ','");
            return false;
        }
        if (!declareOne(current()->raw)) return false;
        next();
    }

    return true;
}

bool Parser::FuncDecl() {
    syncLine();
    next(); // 'function'

    if (!check(ELexType::Var)) {
        setError("Syntax error: Expected function name");
        return false;
    }
    std::string fnName = current()->raw;
    if (poliz.findFunction(fnName) != -1) {
        setError("Semantic error: Duplicate function '" + fnName + "'");
        return false;
    }
    int globalIdx = varTable.find(fnName);
    if (globalIdx != -1 && varTable.getByIndex(globalIdx).declared) {
        setError("Semantic error: Function name '" + fnName + "' conflicts with global variable");
        return false;
    }
    next();

    if (!check(ELexType::OpenParen)) {
        setError("Syntax error: Expected '(' after function name");
        return false;
    }
    next();

    localVars.clear();
    inFunction = true;

    // Параметры функции
    if (check(ELexType::Var)) {
        localVars[current()->raw] = 0;
        next();
        while (check(ELexType::Comma)) {
            next();
            if (!check(ELexType::Var)) {
                setError("Syntax error: Expected parameter name after ','");
                inFunction = false;
                return false;
            }
            if (localVars.count(current()->raw)) {
                setError("Semantic error: Duplicate parameter '" + current()->raw + "'");
                inFunction = false;
                return false;
            }
            int slot = static_cast<int>(localVars.size());
            localVars[current()->raw] = slot;
            next();
        }
    }
    int paramCount = static_cast<int>(localVars.size());

    if (!check(ELexType::CloseParen)) {
        setError("Syntax error: Expected ')' after parameters");
        inFunction = false;
        return false;
    }
    next();

    if (!check(ELexType::Semicolon)) {
        setError("Syntax error: Expected ';' after function header");
        inFunction = false;
        return false;
    }
    next();

    // Необязательные локальные переменные: var x, y;
    if (check(ELexType::VarKey)) {
        next();
        if (!VarList()) { inFunction = false; return false; }
        if (!check(ELexType::Semicolon)) {
            setError("Syntax error: Expected ';' after local var");
            inFunction = false;
            return false;
        }
        next();
    }

    int localCount = static_cast<int>(localVars.size());
    int startAddr = poliz.size();

    // поддержка рекурсии
    poliz.addFunction({fnName, startAddr, paramCount, localCount});

    // Изолируем метки goto внутри функции
    auto savedLabels = std::move(labels);
    auto savedGotos = std::move(pendingGotos);
    labels.clear();
    pendingGotos.clear();

    if (!check(ELexType::Begin)) {
        setError("Syntax error: Expected 'begin' in function body");
        inFunction = false;
        return false;
    }
    next();

    if (!StmtList()) { inFunction = false; return false; }

    if (!check(ELexType::End)) {
        setError("Syntax error: Expected 'end' after function body");
        inFunction = false;
        return false;
    }
    next();

    if (!check(ELexType::Semicolon)) {
        setError("Syntax error: Expected ';' after function 'end'");
        inFunction = false;
        return false;
    }
    next();

    // Проверяем goto внутри функции
    for (const auto& g : pendingGotos) {
        auto it = labels.find(g.label);
        if (it == labels.end()) {
            errorPos = g.pos;
            errorMsg = "Semantic error: Undefined label '" + g.label + "' in function '" + fnName + "'";
            inFunction = false;
            return false;
        }
        poliz.setCmdPtr(g.polizPtrIndex, it->second);
    }

    labels = std::move(savedLabels);
    pendingGotos = std::move(savedGotos);

    poliz.writeCmd(ECmd::RET_VOID);
    localVars.clear();
    inFunction = false;
    return true;
}

bool Parser::FuncCall() {
    syncLine();
    std::string fnName = current()->raw;
    int funcIdx = poliz.findFunction(fnName);
    if (funcIdx == -1) {
        setError("Semantic error: Undefined function '" + fnName + "'");
        return false;
    }
    const FuncInfo& fn = poliz.getFunction(funcIdx);
    next(); // имя
    next(); // '('

    int argCount = 0;
    if (!check(ELexType::CloseParen)) {
        if (!Expr()) return false;
        argCount++;
        while (check(ELexType::Comma)) {
            next();
            if (!Expr()) return false;
            argCount++;
        }
    }

    if (!check(ELexType::CloseParen)) {
        setError("Syntax error: Expected ')' in function call");
        return false;
    }
    next();

    if (argCount != fn.paramCount) {
        setError("Semantic error: Function '" + fnName + "' expects " +
                 std::to_string(fn.paramCount) + " args, got " + std::to_string(argCount));
        return false;
    }

    poliz.writeFuncRef(funcIdx);
    poliz.writeCmd(ECmd::CALL);
    return true;
}

// <StmtList> -> <Statement> { ; <Statement> } [ ; ]
bool Parser::StmtList() {
    if (!Statement()) return false;

    while (check(ELexType::Semicolon)) {
        next();
		// Разрешаем опциональную точку с запятой перед 'end'
        if (check(ELexType::End)) {
            break;
        }
        if (!Statement()) return false;
    }

    return true;
}

// <Statement> -> assignment | call | label | return | goto | case | while | if | block | read | write
bool Parser::Statement() {
    syncLine();
    const Token* statementToken = current();
    if (statementToken == nullptr) {
        setError("Syntax error: Unexpected end of file inside statement list");
        return false;
    }
    const int stmtLine = statementToken->line;

    // 1. Идентификатор: метка (var :), вызов функции (var (...)) или присваивание (var := <Expr>)
    if (check(ELexType::Var)) {
        if (peek(1) != nullptr && peek(1)->type == ELexType::Colon) {
            std::string lbl = current()->raw;
            if (labels.count(lbl)) {
                setError("Semantic error: Duplicate label '" + lbl + "'");
                return false;
            }
            labels[lbl] = poliz.size();
            next();
            next();
            return Statement();
        }

        if (peek(1) != nullptr && peek(1)->type == ELexType::OpenParen) {
            if (!FuncCall()) return false;
            poliz.setCurrentLine(stmtLine);
            poliz.writeCmd(ECmd::POP);
            return true;
        }

        if (!emitVarRef(current()->raw)) return false;
        next();

        if (check(ELexType::Assign)) {
            next();
        } else {
            setError("Syntax error: Expected ':='");
            return false;
        }

        if (!Expr()) return false;

        poliz.setCurrentLine(stmtLine);
        poliz.writeCmd(ECmd::SET);
        return true;
    }

    // 2. Возврат из функции: return [ <Expr> ]
    if (check(ELexType::Return)) {
        if (!inFunction) {
            setError("Semantic error: 'return' is allowed only inside a function");
            return false;
        }
        next();
        if (!check(ELexType::Semicolon) && !check(ELexType::End) && !check(ELexType::Else)) {
            if (!Expr()) return false;
            poliz.setCurrentLine(stmtLine);
            poliz.writeCmd(ECmd::RET);
        } else {
            poliz.setCurrentLine(stmtLine);
            poliz.writeCmd(ECmd::RET_VOID);
        }
        return true;
    }

    // 3. Переход: goto <label>
    if (check(ELexType::Goto)) {
        next();
        if (!check(ELexType::Var)) {
            setError("Syntax error: Expected label name after 'goto'");
            return false;
        }
        int ptrIdx = poliz.writeCmdPtr(-1);
        poliz.writeCmd(ECmd::JMP);
        pendingGotos.push_back({current()->raw, ptrIdx, current()->pos});
        next();
        return true;
    }

    // 4. Оператор выбора: case <Expr>
    if (check(ELexType::Case)) {
        return CaseStatement();
    }

    // 5. Цикл: while <Expr> do <Statement>
    if (check(ELexType::While)) {
        next();
        int indFirst = poliz.size();

        if (!Expr()) return false;

        if (check(ELexType::Do)) {
            next();
        } else {
            setError("Syntax error: Expected 'do' after condition");
            return false;
        }

        int indJmp = poliz.writeCmdPtr(-1);
        poliz.writeCmd(ECmd::JZ);

        if (!Statement()) return false;

        poliz.setCurrentLine(stmtLine);
        poliz.writeCmdPtr(indFirst);
        int indLast = poliz.writeCmd(ECmd::JMP);

        poliz.setCmdPtr(indJmp, indLast + 1);
        return true;
    }

    // 6. Условный оператор: if <Expr> then <Statement> [ else <Statement> ]
    if (check(ELexType::If)) {
        next();
        if (!Expr()) return false;

        if (check(ELexType::Then)) {
            next();
        } else {
            setError("Syntax error: Expected 'then' after condition");
            return false;
        }

        int elseJump = poliz.writeCmdPtr(-1);
        poliz.writeCmd(ECmd::JZ);
        if (!Statement()) return false;

        if (check(ELexType::Else)) {
            int endJump = poliz.writeCmdPtr(-1);
            poliz.writeCmd(ECmd::JMP);
            poliz.setCmdPtr(elseJump, poliz.size());
            next();

            if (!Statement()) return false;
            poliz.setCmdPtr(endJump, poliz.size());
        } else {
            poliz.setCmdPtr(elseJump, poliz.size());
        }
        return true;
    }

    // 7. Блок: begin <StmtList> end
    if (check(ELexType::Begin)) {
        next();
        if (!StmtList()) return false;
        if (check(ELexType::End)) {
            next();
            return true;
        } else {
            setError("Syntax error: Expected 'end' to close block");
            return false;
        }
    }

    // 8. Ввод: read ( var )
    if (check(ELexType::Read)) {
        next();
        if (check(ELexType::OpenParen)) next(); else { setError("Expected '('"); return false; }

        if (!check(ELexType::Var)) { setError("Expected variable inside read()"); return false; }
        if (!emitVarRef(current()->raw)) return false;
        next();

        if (check(ELexType::CloseParen)) next(); else { setError("Expected ')'"); return false; }
        poliz.setCurrentLine(stmtLine);
        poliz.writeCmd(ECmd::INP);
        return true;
    }

    // 9. Вывод: write ( <Expr> )
    if (check(ELexType::Write)) {
        next();
        if (check(ELexType::OpenParen)) next(); else { setError("Expected '('"); return false; }

        if (!Expr()) return false;

        if (check(ELexType::CloseParen)) next(); else { setError("Expected ')'"); return false; }
        poliz.setCurrentLine(stmtLine);
        poliz.writeCmd(ECmd::OUT);
        return true;
    }

    setError("Syntax error: Unknown statement start");
    return false;
}

bool Parser::CaseStatement() {
    syncLine();
    next();
    if (!Expr()) return false;

    if (!check(ELexType::Of)) {
        setError("Syntax error: Expected 'of' in case statement");
        return false;
    }
    next();

    std::vector<int> endJumps;
    int branchCount = 0;

    while (check(ELexType::Const) || (check(ELexType::Ao) && current()->raw == "-")) {
        syncLine();
        branchCount++;
        poliz.writeCmd(ECmd::DUP);

        bool hasMinus = false;
        if (check(ELexType::Ao) && current()->raw == "-") {
            hasMinus = true;
            next();
        }

        if (!check(ELexType::Const)) {
            setError("Syntax error: Expected constant in case branch");
            return false;
        }
        poliz.writeConst(current()->index);
        next();
        if (hasMinus) {
            poliz.writeCmd(ECmd::NEG);
        }

        poliz.writeCmd(ECmd::CMPE);
        int nextBranchJz = poliz.writeCmdPtr(-1);
        poliz.writeCmd(ECmd::JZ);
        poliz.writeCmd(ECmd::POP);

        if (!check(ELexType::Colon)) {
            setError("Syntax error: Expected ':' after case constant");
            return false;
        }
        next();

        if (!Statement()) return false;

        endJumps.push_back(poliz.writeCmdPtr(-1));
        poliz.writeCmd(ECmd::JMP);
        poliz.setCmdPtr(nextBranchJz, poliz.size());

        if (check(ELexType::Semicolon)) {
            next();
        } else if (!check(ELexType::Else) && !check(ELexType::End)) {
            setError("Syntax error: Expected ';', 'else' or 'end' in case");
            return false;
        }
    }

    if (branchCount == 0) {
        setError("Syntax error: Expected at least one branch in case");
        return false;
    }

    poliz.writeCmd(ECmd::POP);

    if (check(ELexType::Else)) {
        next();
        if (!StmtList()) return false;
    }

    if (!check(ELexType::End)) {
        setError("Syntax error: Expected 'end' to close case");
        return false;
    }
    next();

    for (int jmpPtr : endJumps) {
        poliz.setCmdPtr(jmpPtr, poliz.size());
    }
    return true;
}

bool Parser::Expr() {
    return OrExpr();
}

bool Parser::OrExpr() {
    if (!AndExpr()) return false;
    while (check(ELexType::Or)) {
        next();
        if (!AndExpr()) return false;
        poliz.writeCmd(ECmd::OR);
    }
    return true;
}

bool Parser::AndExpr() {
    if (!NotExpr()) return false;
    while (check(ELexType::And)) {
        next();
        if (!NotExpr()) return false;
        poliz.writeCmd(ECmd::AND);
    }
    return true;
}

bool Parser::NotExpr() {
    if (check(ELexType::Not)) {
        next();
        if (!NotExpr()) return false;
        poliz.writeCmd(ECmd::NOT);
        return true;
    }
    return RelExpr();
}

bool Parser::RelExpr() {
    syncLine();
    if (!ArithExpr()) return false;

    if (check(ELexType::Rel)) {
        std::string op = current()->raw;
        next();
        if (!ArithExpr()) return false;

        if (op == "=") poliz.writeCmd(ECmd::CMPE);
        else if (op == "<>") poliz.writeCmd(ECmd::CMPNE);
        else if (op == "<") poliz.writeCmd(ECmd::CMPL);
        else if (op == "<=") poliz.writeCmd(ECmd::CMPLE);
        else if (op == ">") poliz.writeCmd(ECmd::CMPG);
        else if (op == ">=") poliz.writeCmd(ECmd::CMPGE);
    }
    return true;
}

bool Parser::ArithExpr() {
    syncLine();
    if (!Term()) return false;
    while (check(ELexType::Ao)) {
        std::string op = current()->raw;
        next();
        if (!Term()) return false;
        if (op == "+") poliz.writeCmd(ECmd::ADD);
        else if (op == "-") poliz.writeCmd(ECmd::SUB);
    }
    return true;
}

bool Parser::Term() {
    syncLine();
    if (!Factor()) return false;
    while (check(ELexType::Mul)) {
        std::string op = current()->raw;
        next();
        if (!Factor()) return false;
        if (op == "*") poliz.writeCmd(ECmd::MUL);
        else if (op == "/") poliz.writeCmd(ECmd::DIV);
    }
    return true;
}

bool Parser::Factor() {
    syncLine();
    if (check(ELexType::Var)) {
        if (peek(1) != nullptr && peek(1)->type == ELexType::OpenParen) {
            return FuncCall();
        }
        if (!emitVarRef(current()->raw)) return false;
        next();
        return true;
    }

    if (check(ELexType::Const)) {
        poliz.writeConst(current()->index);
        next();
        return true;
    }

    if (check(ELexType::OpenParen)) {
        next();
        if (!Expr()) return false;
        if (check(ELexType::CloseParen)) {
            next();
            return true;
        }
        setError("Syntax error: Expected ')' after expression");
        return false;
    }

    if (check(ELexType::Ao)) {
        std::string op = current()->raw;
        next();
        if (!Factor()) return false;
        if (op == "-") poliz.writeCmd(ECmd::NEG);
        return true;
    }

    setError("Syntax error: Expected variable, constant, parenthesized expression, or unary sign");
    return false;
}
