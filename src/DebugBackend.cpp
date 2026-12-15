#include "DebugBackend.h"
#include <iostream>
#include <sstream>

std::string DebugBackend::escapeJson(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s) {
        switch (c) {
            case '\"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:   out += c;      break;
        }
    }
    return out;
}

void DebugBackend::posToLineCol(const std::string& code, int pos, int& line, int& col) {
    line = 1;
    col = 1;
    for (int i = 0; i < pos && i < static_cast<int>(code.size()); ++i) {
        if (code[i] == '\n') { line++; col = 1; }
        else col++;
    }
}

const char* DebugBackend::statusToString(Interpreter::EStatus st) {
    switch (st) {
        case Interpreter::EStatus::Running:      return "Running";
        case Interpreter::EStatus::WaitingInput: return "WaitingInput";
        case Interpreter::EStatus::Finished:     return "Finished";
    }
    return "Error";
}

std::string DebugBackend::formatPolizEntry(const PostfixEntry& e) const {
    switch (e.type) {
        case EEntryType::Cmd:
            return Poliz::cmdToString(static_cast<ECmd>(e.index));
        case EEntryType::Var:
            return lexer.getVarTable().getByIndex(e.index).name + " (var)";
        case EEntryType::Const: {
            const Value& val = lexer.getConstTable().at(e.index);
            std::string str = val.isString() ? ("'" + val.toString() + "'") : val.toString();
            return str;
        }
        case EEntryType::CmdPtr:
            return "@" + std::to_string(e.index);
    }
    return "?";
}

void DebugBackend::sendCompileError(const std::string& stage, int pos, const std::string& msg) const {
    int line = 1, col = 1;
    posToLineCol(currentCode, pos, line, col);
    std::cout << "{\"ok\":false"
              << ",\"status\":\"CompileError\""
              << ",\"stage\":\"" << escapeJson(stage) << "\""
              << ",\"line\":" << line
              << ",\"col\":" << col
              << ",\"error\":\"" << escapeJson(msg) << "\"}"
              << std::endl; // endl сразу сбрасывает буфер (flush) в pipe
}

void DebugBackend::sendState(const std::string& status, const std::string& error, bool includePoliz) const {
    std::ostringstream ss;
    ss << "{\"ok\":" << (error.empty() ? "true" : "false")
       << ",\"status\":\"" << escapeJson(status) << "\""
       << ",\"pos\":" << (interpreter ? interpreter->getPos() : 0)
       << ",\"pendingVar\":\"" << escapeJson(interpreter ? interpreter->getPendingInputVarName() : "") << "\""
       << ",\"error\":\"" << escapeJson(error) << "\"";

    if (includePoliz) {
        ss << ",\"poliz\":[";
        for (int i = 0; i < poliz.size(); ++i) {
            if (i > 0) ss << ",";
            ss << "\"" << escapeJson(formatPolizEntry(poliz.at(i))) << "\"";
        }
        ss << "]";
    }

    ss << ",\"stack\":[";
    if (interpreter) {
        const auto& st = interpreter->getStack();
        for (size_t i = 0; i < st.size(); ++i) {
            if (i > 0) ss << ",";
            if (st[i].kind == Interpreter::StackItem::Kind::Val) {
                ss << "\"" << escapeJson(st[i].val.toString()) << "\"";
            } else {
                ss << "\"&" << escapeJson(lexer.getVarTable().getByIndex(st[i].varRef).name) << "\"";
            }
        }
    }
    ss << "]";

    ss << ",\"vars\":[";
    const auto& vt = lexer.getVarTable();
    for (int i = 0; i < vt.count(); ++i) {
        if (i > 0) ss << ",";
        const VarEntry& v = vt.getByIndex(i);
        ss << "{\"id\":" << v.id
           << ",\"name\":\"" << escapeJson(v.name) << "\""
           << ",\"initialized\":" << (v.initialized ? "true" : "false")
           << ",\"value\":\"" << escapeJson(v.initialized ? v.value.toString() : "?") << "\"}";
    }
    ss << "]";

    ss << ",\"outputs\":[";
    if (interpreter) {
        const auto& outs = interpreter->getOutputs();
        for (size_t i = 0; i < outs.size(); ++i) {
            if (i > 0) ss << ",";
            ss << "\"" << escapeJson(outs[i]) << "\"";
        }
    }
    ss << "]";

    ss << "}";
    std::cout << ss.str() << std::endl;
}

void DebugBackend::handleCompile(int lineCount) {
    interpreter.reset();
    compiled = false;
    poliz.clear();

    std::string code;
    for (int i = 0; i < lineCount; ++i) {
        std::string line;
        std::getline(std::cin, line);
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        code += line;
        if (i + 1 < lineCount) code += '\n';
    }
    currentCode = code;

    if (!lexer.analyze(currentCode)) {
        sendCompileError("lexer", lexer.getErrorPos(), lexer.getErrorMsg());
        return;
    }

    Parser parser(lexer.getTokens(), lexer.getVarTable(), poliz);
    if (!parser.parse()) {
        sendCompileError("parser", parser.getErrorPos(), parser.getErrorMsg());
        return;
    }

    compiled = true;
    interpreter = std::make_unique<Interpreter>(poliz, lexer.getVarTable(), lexer.getConstTable());
    interpreter->reset();

    sendState("Running", "", true);
}

void DebugBackend::handleReset() {
    if (!compiled || !interpreter) {
        sendState("Error", "Программа не скомпилирована");
        return;
    }
    auto& vt = lexer.getVarTable();
    for (int i = 0; i < vt.count(); ++i) {
        vt.getByIndex(i).initialized = false;
        vt.getByIndex(i).value = Value(0);
    }
    interpreter->reset();
    sendState("Running");
}

void DebugBackend::loop() {
    std::string line;
    while (std::getline(std::cin, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;

        std::istringstream iss(line);
        std::string cmd;
        iss >> cmd;

        if (cmd == "QUIT") {
            break;
        } else if (cmd == "COMPILE") {
            int lineCount = 0;
            iss >> lineCount;
            handleCompile(lineCount);
        } else if (cmd == "RESET") {
            handleReset();
        } else if (cmd == "STEP") {
            if (!compiled || !interpreter) {
                sendState("Error", "Программа не скомпилирована");
                continue;
            }
            try {
                auto st = interpreter->step();
                sendState(statusToString(st));
            } catch (const std::exception& e) {
                sendState("Error", e.what());
            }
        } else if (cmd == "RUN") {
            if (!compiled || !interpreter) {
                sendState("Error", "Программа не скомпилирована");
                continue;
            }
            try {
                auto st = Interpreter::EStatus::Running;
                int guard = 0;
                const int MAX_STEPS = 1000000;
                while (guard++ < MAX_STEPS) {
                    st = interpreter->step();
                    if (st != Interpreter::EStatus::Running) break;
                }
                if (guard >= MAX_STEPS) {
                    sendState("Error", "Превышен лимит шагов (возможно, бесконечный цикл)");
                } else {
                    sendState(statusToString(st));
                }
            } catch (const std::exception& e) {
                sendState("Error", e.what());
            }
        } else if (cmd == "INPUT") {
            if (!compiled || !interpreter) {
                sendState("Error", "Программа не скомпилирована");
                continue;
            }
            std::string val;
            std::getline(iss >> std::ws, val);
            try {
                interpreter->provideInput(val);
                auto nextStatus = (interpreter->getPos() >= poliz.size())
                    ? Interpreter::EStatus::Finished
                    : Interpreter::EStatus::Running;
                sendState(statusToString(nextStatus));
            } catch (const std::exception& e) {
                sendState("Error", e.what());
            }
        } else {
            sendState("Error", "Неизвестная команда бэкенда: " + cmd);
        }
    }
}
