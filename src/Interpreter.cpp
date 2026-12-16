#include "Interpreter.h"
#include <iostream>
#include <stdexcept>

Interpreter::Interpreter(const Poliz& p,
                         IdentifierHashTable& vars,
                         const std::vector<Value>& consts)
    : poliz(p), varTable(vars), constTable(consts),
      pos(0), pendingInputVar(-1), pendingInputIsLocal(false) {}

void Interpreter::reset() {
    stack.clear();
    outputs.clear();
    callStack.clear();
    pos = 0;
    pendingInputVar = -1;
    pendingInputIsLocal = false;
}

void Interpreter::pushVal(const Value& val) {
    StackItem item;
    item.kind = StackItem::Kind::Val;
    item.val = val;
    stack.push_back(item);
}

Value Interpreter::popVal() {
    if (stack.empty()) {
        throw std::runtime_error("Ошибка стека: попытка извлечь элемент из пустого стека");
    }

    StackItem item = stack.back();
    stack.pop_back();

    if (item.kind == StackItem::Kind::VarRef) {
        const VarEntry& var = varTable.getByIndex(item.varRef);
        if (!var.initialized) {
            throw std::runtime_error("Использование неинициализированной переменной '" + var.name + "'");
        }
        return var.value;
    }

    if (item.kind == StackItem::Kind::LocalVarRef) {
        if (callStack.empty()) {
            throw std::runtime_error("Обращение к локальной переменной вне функции");
        }
        const CallFrame& frame = callStack.back();
        if (!frame.initialized.at(item.varRef)) {
            throw std::runtime_error("Использование неинициализированной локальной переменной");
        }
        return frame.locals.at(item.varRef);
    }

    return item.val;
}

void Interpreter::pushElm(const PostfixEntry& entry) {
    switch (entry.type) {
        case EEntryType::Const:
            pushVal(constTable.at(entry.index));
            break;
        case EEntryType::Var: {
            StackItem item;
            item.kind = StackItem::Kind::VarRef;
            item.varRef = entry.index;
            stack.push_back(item);
            break;
        }
        case EEntryType::LocalVar: {
            StackItem item;
            item.kind = StackItem::Kind::LocalVarRef;
            item.varRef = entry.index;
            stack.push_back(item);
            break;
        }
        case EEntryType::CmdPtr:
        case EEntryType::Func:
            pushVal(Value(entry.index));
            break;
        case EEntryType::Cmd:
            break;
    }
}

void Interpreter::setVarAndPop(const Value& val) {
    if (stack.empty()) {
        throw std::runtime_error("Ошибка стека в команде SET");
    }

    StackItem item = stack.back();
    stack.pop_back();

    if (item.kind == StackItem::Kind::VarRef) {
        VarEntry& var = varTable.getByIndex(item.varRef);
        var.value = val;
        var.initialized = true;
        return;
    }

    if (item.kind == StackItem::Kind::LocalVarRef) {
        if (callStack.empty()) {
            throw std::runtime_error("Команда SET для локальной переменной вне функции");
        }
        CallFrame& frame = callStack.back();
        frame.locals.at(item.varRef) = val;
        frame.initialized.at(item.varRef) = true;
        return;
    }

    throw std::runtime_error("Команда SET ожидает ссылку на переменную в стеке");
}

std::string Interpreter::getPendingInputVarName() const {
    if (pendingInputVar < 0) return "";
    if (pendingInputIsLocal) return "local[" + std::to_string(pendingInputVar) + "]";
    return varTable.getByIndex(pendingInputVar).name;
}

void Interpreter::provideInput(const std::string& inputStr) {
    if (pendingInputVar < 0) return;

    Value parsed = Value::parseFromString(inputStr);
    if (pendingInputIsLocal) {
        if (callStack.empty()) {
            throw std::runtime_error("Попытка ввода в локальную переменную вне функции");
        }
        CallFrame& frame = callStack.back();
        frame.locals.at(pendingInputVar) = parsed;
        frame.initialized.at(pendingInputVar) = true;
    } else {
        VarEntry& var = varTable.getByIndex(pendingInputVar);
        var.value = parsed;
        var.initialized = true;
    }

    pendingInputVar = -1;
    pendingInputIsLocal = false;
}

Interpreter::EStatus Interpreter::step() {
    if (pendingInputVar != -1) {
        return EStatus::WaitingInput;
    }
    if (pos >= poliz.size()) {
        return EStatus::Finished;
    }

    const PostfixEntry& entry = poliz.at(pos);

    if (entry.type == EEntryType::Cmd) {
        ECmd cmd = static_cast<ECmd>(entry.index);

        switch (cmd) {
            case ECmd::JMP: {
                int targetAddr = popVal().asInt();
                if (targetAddr < 0 || targetAddr > poliz.size()) {
                    throw std::runtime_error("Некорректный адрес перехода JMP");
                }
                pos = targetAddr;
                return (pos >= poliz.size()) ? EStatus::Finished : EStatus::Running;
            }

            case ECmd::JZ: {
                Value target = popVal();
                Value cond = popVal();
                if (!cond.asBool()) {
                    int targetAddr = target.asInt();
                    if (targetAddr < 0 || targetAddr > poliz.size()) {
                        throw std::runtime_error("Некорректный адрес перехода JZ");
                    }
                    pos = targetAddr;
                    return (pos >= poliz.size()) ? EStatus::Finished : EStatus::Running;
                }
                break;
            }

            case ECmd::ADD: { Value b = popVal(); Value a = popVal(); pushVal(a + b); break; }
            case ECmd::SUB: { Value b = popVal(); Value a = popVal(); pushVal(a - b); break; }
            case ECmd::MUL: { Value b = popVal(); Value a = popVal(); pushVal(a * b); break; }
            case ECmd::DIV: { Value b = popVal(); Value a = popVal(); pushVal(a / b); break; }
            case ECmd::NEG: { pushVal(valNeg(popVal())); break; }

            case ECmd::AND: { Value b = popVal(); Value a = popVal(); pushVal(valAnd(a, b)); break; }
            case ECmd::OR:  { Value b = popVal(); Value a = popVal(); pushVal(valOr(a, b));  break; }
            case ECmd::NOT: { pushVal(valNot(popVal())); break; }

            case ECmd::CMPE:  { Value b = popVal(); Value a = popVal(); pushVal(valEqual(a, b));        break; }
            case ECmd::CMPNE: { Value b = popVal(); Value a = popVal(); pushVal(valNotEqual(a, b));     break; }
            case ECmd::CMPL:  { Value b = popVal(); Value a = popVal(); pushVal(valLess(a, b));         break; }
            case ECmd::CMPLE: { Value b = popVal(); Value a = popVal(); pushVal(valLessEqual(a, b));    break; }
            case ECmd::CMPG:  { Value b = popVal(); Value a = popVal(); pushVal(valGreater(a, b));      break; }
            case ECmd::CMPGE: { Value b = popVal(); Value a = popVal(); pushVal(valGreaterEqual(a, b)); break; }

            case ECmd::SET: {
                Value val = popVal();
                setVarAndPop(val);
                break;
            }

            case ECmd::INP: {
                if (stack.empty()) {
                    throw std::runtime_error("Ошибка стека в команде INP");
                }
                StackItem item = stack.back();
                stack.pop_back();

                if (item.kind == StackItem::Kind::VarRef) {
                    pendingInputIsLocal = false;
                    pendingInputVar = item.varRef;
                } else if (item.kind == StackItem::Kind::LocalVarRef) {
                    if (callStack.empty()) {
                        throw std::runtime_error("Команда INP для локальной переменной вне функции");
                    }
                    pendingInputIsLocal = true;
                    pendingInputVar = item.varRef;
                } else {
                    throw std::runtime_error("Команда INP ожидает переменную в стеке");
                }

                pos++;
                return EStatus::WaitingInput;
            }

            case ECmd::OUT: {
                outputs.push_back(popVal().toString());
                break;
            }

            case ECmd::DUP: {
                if (stack.empty()) throw std::runtime_error("Ошибка стека в команде DUP");
                stack.push_back(stack.back());
                break;
            }

            case ECmd::POP: {
                if (stack.empty()) throw std::runtime_error("Ошибка стека в команде POP");
                stack.pop_back();
                break;
            }

            case ECmd::CALL: {
                int funcIdx = popVal().asInt();
                const FuncInfo& fn = poliz.getFunction(funcIdx);
                if (callStack.size() >= 1000) {
                    throw std::runtime_error("Переполнение стека вызовов (слишком глубокая рекурсия)");
                }

                CallFrame frame;
                frame.returnAddr = pos + 1;
                frame.locals.resize(fn.localCount);
                frame.initialized.assign(fn.localCount, false);

                for (int i = fn.paramCount - 1; i >= 0; --i) {
                    frame.locals[i] = popVal();
                    frame.initialized[i] = true;
                }

                callStack.push_back(std::move(frame));
                pos = fn.startAddr;
                return (pos >= poliz.size()) ? EStatus::Finished : EStatus::Running;
            }

            case ECmd::RET: {
                if (callStack.empty()) {
                    throw std::runtime_error("Команда RET вне функции");
                }
                Value retVal = popVal();
                int retAddr = callStack.back().returnAddr;
                callStack.pop_back();
                pushVal(retVal);
                pos = retAddr;
                return (pos >= poliz.size()) ? EStatus::Finished : EStatus::Running;
            }

            case ECmd::RET_VOID: {
                if (callStack.empty()) {
                    throw std::runtime_error("Команда RET_VOID вне функции");
                }
                int retAddr = callStack.back().returnAddr;
                callStack.pop_back();
                pushVal(Value(0));
                pos = retAddr;
                return (pos >= poliz.size()) ? EStatus::Finished : EStatus::Running;
            }
        }
    } else {
        pushElm(entry);
    }

    pos++;
    return (pos >= poliz.size()) ? EStatus::Finished : EStatus::Running;
}

void Interpreter::printDebugState() const {
    std::cout << "\n==================== ОТЛАДКА ====================\n";
    poliz.print(varTable, constTable, pos);

    std::cout << "Стек (" << stack.size() << "): [ ";
    for (size_t i = 0; i < stack.size(); ++i) {
        if (stack[i].kind == StackItem::Kind::Val) {
            std::cout << stack[i].val.toString();
        } else if (stack[i].kind == StackItem::Kind::LocalVarRef) {
            std::cout << "&local[" << stack[i].varRef << "]";
        } else {
            std::cout << "&" << varTable.getByIndex(stack[i].varRef).name;
        }
        if (i + 1 < stack.size()) std::cout << ", ";
    }
    std::cout << " ]\n";

    std::cout << "Переменные: ";
    if (varTable.count() == 0) {
        std::cout << "(нет)";
    } else {
        for (int i = 0; i < varTable.count(); ++i) {
            const VarEntry& v = varTable.getByIndex(i);
            std::cout << v.name << "="
                      << (v.initialized ? v.value.toString() : "?");
            if (i + 1 < varTable.count()) std::cout << ", ";
        }
    }
    std::cout << "\n=================================================\n";
}

void Interpreter::run(bool stepByStep) {
    reset();
    size_t printedOutputs = 0;

    while (true) {
        if (stepByStep) {
            printDebugState();
            std::cout << "Нажмите Enter для выполнения шага...";
            std::cin.get();
        }

        EStatus status = step();

        while (printedOutputs < outputs.size()) {
            std::cout << "[Вывод] " << outputs[printedOutputs++] << "\n";
        }

        if (status == EStatus::WaitingInput) {
            std::cout << "Введите значение " << getPendingInputVarName() << ": ";
            std::string inputStr;
            std::cin >> inputStr;
            std::cin.ignore(10000, '\n');
            provideInput(inputStr);
        } else if (status == EStatus::Finished) {
            break;
        }
    }

    std::cout << "\nВыполнение программы завершено.\n";
}
