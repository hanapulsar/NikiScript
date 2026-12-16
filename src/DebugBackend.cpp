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
        case EEntryType::LocalVar:
            return "local[" + std::to_string(e.index) + "]";
        case EEntryType::Const: {
            const Value& v = lexer.getConstTable().at(e.index);
            return v.isString() ? ("'" + v.toString() + "'") : v.toString();
        }
        case EEntryType::Func:
            return "fn:" + poliz.getFunction(e.index).name;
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

void DebugBackend::sendState(const std::string& status, const std::string& error, bool includePoliz) {
    curStatus = status;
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
            const auto& entry = poliz.at(i);
            ss << "{\"text\":\"" << escapeJson(formatPolizEntry(entry))
               << "\",\"line\":" << entry.line << "}";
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
            } else if (st[i].kind == Interpreter::StackItem::Kind::LocalVarRef) {
                ss << "\"&local[" << st[i].varRef << "]\"";
            } else {
                ss << "\"&" << escapeJson(lexer.getVarTable().getByIndex(st[i].varRef).name) << "\"";
            }
        }
    }
    ss << "]";

    ss << ",\"vars\":[";
    const auto& vt = lexer.getVarTable();
    bool firstVar = true;
    for (int i = 0; i < vt.count(); ++i) {
        const VarEntry& v = vt.getByIndex(i);
        if (!v.declared) continue;
        if (!firstVar) ss << ",";
        firstVar = false;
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
    breakAddrs.clear();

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

void DebugBackend::handleSetBps(std::istringstream& iss) {
    breakAddrs.clear();
    int addr;
    while (iss >> addr) {
        breakAddrs.insert(addr);
    }
    sendState(curStatus);
}

void DebugBackend::handleSetVar(std::istringstream& iss) {
    if (!compiled) {
        sendState("Error", "Программа не скомпилирована");
        return;
    }
    std::string name;
    iss >> name;
    std::string rawVal;
    std::getline(iss >> std::ws, rawVal);

    int idx = lexer.getVarTable().find(name);
    if (idx == -1 || !lexer.getVarTable().getByIndex(idx).declared) {
        sendState(curStatus, "Переменная '" + name + "' не найдена");
        return;
    }

    VarEntry& var = lexer.getVarTable().getByIndex(idx);
    var.value = Value::parseFromString(rawVal);
    var.initialized = true;
    sendState(curStatus);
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
                bool hitBreakpoint = false;
                bool firstStep = true;
                int guard = 0;
                const int MAX_STEPS = 1000000;

                while (guard < MAX_STEPS) {
                    guard++;
                    int curPos = interpreter->getPos();
                    if (!firstStep && breakAddrs.count(curPos)) {
                        hitBreakpoint = true;
                        break;
                    }
                    firstStep = false;
                    st = interpreter->step();
                    if (st != Interpreter::EStatus::Running) {
                        break;
                    }
                }

                if (hitBreakpoint) {
                    sendState("Breakpoint");
                } else if (guard >= MAX_STEPS) {
                    sendState("Error", "Превышен лимит шагов (возможно, бесконечный цикл)");
                } else {
                    sendState(statusToString(st));
                }
            } catch (const std::exception& e) {
                sendState("Error", e.what());
            }
        } else if (cmd == "SET_BPS") {
            handleSetBps(iss);
        } else if (cmd == "SET_VAR") {
            handleSetVar(iss);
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
