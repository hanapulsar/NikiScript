#include "Interpreter.h"
#include <iostream>
#include <stdexcept>
#include <sstream>

Interpreter::Interpreter(const Poliz& p,
                         IdentifierHashTable& vars,
                         const std::vector<Value>& consts)
    : poliz(p), varTable(vars), constTable(consts), pos(0) {}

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
            // Адрес перехода в ПОЛИЗе храним как целочисленный Value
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
    stack.clear();
    pos = 0;

    while (pos < poliz.size()) {
        if (stepByStep) {
            printDebugState();
            std::cout << "Нажмите Enter для выполнения шага...";
            std::cin.get();
        }

        const PostfixEntry& entry = poliz.at(pos);

        if (entry.type == EEntryType::Cmd) {
            ECmd cmd = static_cast<ECmd>(entry.index);

            switch (cmd) {
                case ECmd::JMP: {
                    Value target = popVal();
                    int targetAddr = target.asInt();
                    if (targetAddr < 0 || targetAddr > poliz.size()) {
                        throw std::runtime_error("Некорректный адрес перехода JMP");
                    }
                    pos = targetAddr;
                    continue;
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
                        continue;
                    }
                    break;
                }

                case ECmd::ADD: {
                    Value b = popVal();
                    Value a = popVal();
                    pushVal(a + b);
                    break;
                }

                case ECmd::SUB: {
                    Value b = popVal();
                    Value a = popVal();
                    pushVal(a - b);
                    break;
                }

                case ECmd::CMPE: {
                    Value b = popVal();
                    Value a = popVal();
                    pushVal(valEqual(a, b));
                    break;
                }

                case ECmd::CMPL: {
                    Value b = popVal();
                    Value a = popVal();
                    pushVal(valLess(a, b));
                    break;
                }

                case ECmd::CMPG: {
                    Value b = popVal();
                    Value a = popVal();
                    pushVal(valGreater(a, b));
                    break;
                }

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

                    VarEntry& var = varTable.getByIndex(item.varRef);
                    std::cout << "Введите значение " << var.name << ": ";
                    
                    std::string inputStr;
                    std::cin >> inputStr;
                    std::cin.ignore(10000, '\n');

                    // Пытаемся распарсить как int или как double
                    try {
                        if (inputStr.find('.') != std::string::npos) {
                            var.value = Value(std::stod(inputStr));
                        } else {
                            var.value = Value(std::stoi(inputStr));
                        }
                        var.initialized = true;
                    } catch (...) {
                        throw std::runtime_error("Некорректный формат числа при вводе: " + inputStr);
                    }
                    break;
                }

                case ECmd::OUT: {
                    std::cout << "[Вывод] " << popVal().toString() << "\n";
                    break;
                }

                default:
                    throw std::runtime_error("Неизвестная команда ПОЛИЗа");
            }
        } else {
            pushElm(entry);
        }

        pos++;
    }

    std::cout << "\nВыполнение программы завершено.\n";
}
