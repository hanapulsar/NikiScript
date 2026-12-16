#include "Interpreter.h"
#include <iostream>
#include <stdexcept>

Interpreter::Interpreter(const Poliz& p,
                         IdentifierHashTable& vars,
                         const std::vector<Value>& consts)
    : poliz(p), varTable(vars), constTable(consts), pos(0), pendingInputVar(-1) {}

void Interpreter::reset() {
    stack.clear();
    outputs.clear();
    pos = 0;
    pendingInputVar = -1;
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
        case EEntryType::CmdPtr:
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

    if (item.kind != StackItem::Kind::VarRef) {
        throw std::runtime_error("Команда SET ожидает ссылку на переменную в стеке");
    }

    VarEntry& var = varTable.getByIndex(item.varRef);
    var.value = val;
    var.initialized = true;
}

std::string Interpreter::getPendingInputVarName() const {
    if (pendingInputVar < 0) return "";
    return varTable.getByIndex(pendingInputVar).name;
}

void Interpreter::provideInput(const std::string& inputStr) {
    if (pendingInputVar < 0) return;

    VarEntry& var = varTable.getByIndex(pendingInputVar);

    // Пробуем распознать целое число целиком
    try {
        size_t idx = 0;
        int iv = std::stoi(inputStr, &idx);
        if (idx == inputStr.size()) {
            var.value = Value(iv);
            var.initialized = true;
            pendingInputVar = -1;
            return;
        }
    } catch (...) {}

    // Пробуем распознать вещественное число целиком
    try {
        size_t idx = 0;
        double dv = std::stod(inputStr, &idx);
        if (idx == inputStr.size()) {
            var.value = Value(dv);
            var.initialized = true;
            pendingInputVar = -1;
            return;
        }
    } catch (...) {}

    // Иначе считаем ввод строкой (без строгой типизации)
    var.value = Value(inputStr);
    var.initialized = true;
    pendingInputVar = -1;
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
                if (item.kind != StackItem::Kind::VarRef) {
                    throw std::runtime_error("Команда INP ожидает переменную в стеке");
                }
                pendingInputVar = item.varRef;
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
