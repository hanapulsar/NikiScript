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

// start

bool Parser::parse() {
	poliz.clear();
	pos = 0;
	errorPos = -1;
	errorMsg.clear();
	labels.clear();
	pendingGotos.clear();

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

// <Program> -> [ var <VarList> ; ] begin <StmtList> end .
bool Parser::Program() {
	if (check(ELexType::VarKey)) {
		next(); // съели var
		if (!VarList()) return false;

		if (check(ELexType::Semicolon)) {
			next();
		} else {
			setError("Syntax error: Expected ';' after variable declarations");
			return false;
		}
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

	// Семантика: Проверка на повторное объявление
	int idx = varTable.find(current()->raw);
	if (idx != -1 && varTable.getByIndex(idx).declared) {
		setError("Semantic error: Duplicate variable declaration '" + current()->raw + "'");
		return false;
	}
	varTable.getByIndex(idx).declared = true;
	next();

	while (check(ELexType::Comma)) {
		next(); // съели ','
		if (!check(ELexType::Var)) {
			setError("Syntax error: Expected identifier after ','");
			return false;
		}

		idx = varTable.find(current()->raw);
		if (idx != -1 && varTable.getByIndex(idx).declared) {
			setError("Semantic error: Duplicate variable declaration '" + current()->raw + "'");
			return false;
		}
		varTable.getByIndex(idx).declared = true;
		next();
	}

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

// <Statement> -> assignment | while | if | block | read | write
bool Parser::Statement() {
	syncLine();
	const Token* statementToken = current();
	if (statementToken == nullptr) {
		setError("Syntax error: Unexpected end of file inside statement list");
		return false;
	}
	const int stmtLine = statementToken->line;

	// 1. Присваивание: var := <Expr> (или метка : )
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

		int idx = varTable.find(current()->raw);
		// Семантика: проверка объявления
		if (idx == -1 || !varTable.getByIndex(idx).declared) {
			setError("Semantic error: Use of undeclared variable '" + current()->raw + "'");
			return false;
		}

		poliz.writeVar(idx);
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

	// 2. Переход: goto <label>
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

	// 3. Оператор выбора: case <Expr>
	if (check(ELexType::Case)) {
		return CaseStatement();
	}

	// 4. Цикл: while <Expr> do <Statement>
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

	// 5. Условный оператор: if <Expr> then <Statement> [ else <Statement> ]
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

	// 6. Блок: begin <StmtList> end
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

	// 7. Ввод: read ( var )
	if (check(ELexType::Read)) {
		next();
		if (check(ELexType::OpenParen)) next(); else { setError("Expected '('"); return false; }

		if (!check(ELexType::Var)) { setError("Expected variable inside read()"); return false; }
		int idx = varTable.find(current()->raw);
		if (idx == -1 || !varTable.getByIndex(idx).declared) {
			setError("Semantic error: Undeclared variable '" + current()->raw + "'");
			return false;
		}
		poliz.writeVar(idx);
		next();

		if (check(ELexType::CloseParen)) next(); else { setError("Expected ')'"); return false; }
		poliz.setCurrentLine(stmtLine);
		poliz.writeCmd(ECmd::INP);
		return true;
	}

	// 8. Вывод: write ( <Expr> )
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
		int idx = varTable.find(current()->raw);
		if (idx == -1 || !varTable.getByIndex(idx).declared) {
			setError("Semantic error: Use of undeclared variable '" + current()->raw + "'");
			return false;
		}
		poliz.writeVar(idx);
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
