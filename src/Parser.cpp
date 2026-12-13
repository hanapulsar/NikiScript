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

// start

bool Parser::parse() {
	poliz.clear();
	pos = 0;
	errorPos = -1;
	errorMsg.clear();

	if (!Program()) return false;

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

// <Statement> -> var := <ArithExpr> | while <Condition> do <Statement> | begin <StmtList> end | read ( var ) | write ( <ArithExpr> )
bool Parser::Statement() {
	if (current() == nullptr) {
		setError("Syntax error: Unexpected end of file inside statement list");
		return false;
	}

	// 1. Присваивание: var := <ArithExpr>
	if (check(ELexType::Var)) {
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

		if (!ArithExpr()) return false;

		poliz.writeCmd(ECmd::SET);
		return true;
	}

	// 2. Цикл: while <Condition> do <Statement>
	if (check(ELexType::While)) {
		next();
		int indFirst = poliz.size();

		if (!Condition()) return false;

		if (check(ELexType::Do)) {
			next();
		} else {
			setError("Syntax error: Expected 'do' after condition");
			return false;
		}

		int indJmp = poliz.writeCmdPtr(-1);
		poliz.writeCmd(ECmd::JZ);

		if (!Statement()) return false;

		poliz.writeCmdPtr(indFirst);
		int indLast = poliz.writeCmd(ECmd::JMP);

		poliz.setCmdPtr(indJmp, indLast + 1);
		return true;
	}

	// 3. Блок: begin <StmtList> end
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

	// 4. Ввод: read ( var )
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
		poliz.writeCmd(ECmd::INP);
		return true;
	}

	// 5. Вывод: write ( <ArithExpr> )
	if (check(ELexType::Write)) {
		next();
		if (check(ELexType::OpenParen)) next(); else { setError("Expected '('"); return false; }

		if (!ArithExpr()) return false;

		if (check(ELexType::CloseParen)) next(); else { setError("Expected ')'"); return false; }
		poliz.writeCmd(ECmd::OUT);
		return true;
	}

	setError("Syntax error: Unknown statement start");
	return false;
}

// <Condition> -> <Operand> [ rel <Operand> ]
bool Parser::Condition() {
	if (!Operand()) return false;

    if (check(ELexType::Rel)) {
        std::string op = current()->raw;
        next();
        if (!Operand()) return false;
        if (op == "=") poliz.writeCmd(ECmd::CMPE);
        else if (op == "<") poliz.writeCmd(ECmd::CMPL);
        else if (op == ">") poliz.writeCmd(ECmd::CMPG);
    }
	return true;
}

// <ArithExpr> -> <Operand> { ao <Operand> }
bool Parser::ArithExpr() {
	if (!Operand()) return false;

    while (check(ELexType::Ao)) {
        std::string op = current()->raw;
        next();
        if (!Operand()) return false;
        if (op == "+") poliz.writeCmd(ECmd::ADD);
        else if (op == "-") poliz.writeCmd(ECmd::SUB);
    }
	return true;
}

// <Operand> -> var | const
bool Parser::Operand() {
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

	setError("Syntax error: Expected variable or constant operand");
	return false;
}
