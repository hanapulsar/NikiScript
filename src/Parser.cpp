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
		setError("Syntax error: Unexpected tokens after program end.");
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



	return true;
}

// <VarList> -> var { , var }
bool Parser::VarList() {
	if (!check(ELexType::Var)) {
		setError("Syntax error: Expected identifier in var list");
		return false;
	}

	int idx = varTable.find(current()->raw);
	if (idx != -1 && varTable.getByIndex(idx).declared) {
		setError("Semantic error: Duplicate variable declaration '" + current()->raw + "'");
		return false;
	}
	varTable.getByIndex(idx).declared = true;
	next();


	return true;
}
