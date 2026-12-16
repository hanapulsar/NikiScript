#pragma once
#include "Lexer.h"
#include "Poliz.h"
#include "Parser.h"
#include "Interpreter.h"
#include <memory>
#include <string>
#include <unordered_set>

class DebugBackend {
private:
    std::string currentCode;
    Lexer lexer;
    Poliz poliz;
    std::unique_ptr<Interpreter> interpreter;
    bool compiled = false;
    std::string curStatus = "Idle";
    std::unordered_set<int> breakAddrs;

    static std::string escapeJson(const std::string& s);
    static void posToLineCol(const std::string& code, int pos, int& line, int& col);
    static const char* statusToString(Interpreter::EStatus st);

    std::string formatPolizEntry(const PostfixEntry& e) const;
    void sendCompileError(const std::string& stage, int pos, const std::string& msg) const;
    void sendState(const std::string& status, const std::string& error = "", bool includePoliz = false);

    void handleCompile(int lineCount);
    void handleReset();
    void handleSetBps(std::istringstream& iss);
    void handleSetVar(std::istringstream& iss);

public:
    void loop();
};
