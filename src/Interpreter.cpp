#include "Interpreter.h"
#include <iostream>
#include <stdexcept>

Interpreter::Interpreter(const Poliz& p,
                         IdentifierHashTable& vars,
                         const std::vector<int>& consts)
    : poliz(p), varTable(vars), constTable(consts), pos(0) {}

void Interpreter::pushVal(int val) {
    stack.push_back({StackItem::Kind::IntVal, val});
}

int Interpreter::popVal() {
    if (stack.empty()) {
        throw std::runtime_error("Ошибка стека: попытка извлечь элемент из пустого стека");
    }

    StackItem item = stack.back();
    stack.pop_back();

    if (item.kind == StackItem::Kind::VarRef) {
        const VarEntry& var = varTable.getByIndex(item.data);
        if (!var.initialized) {
            throw std::runtime_error("Использование неинициализированной переменной '" + var.name + "'");
        }
        return var.value;
    }

    return item.data;
}

void Interpreter::pushElm(const PostfixEntry& entry) {
    switch (entry.type) {
        case EEntryType::Const:
            pushVal(constTable.at(entry.index));
            break;
        case EEntryType::Var:
            stack.push_back({StackItem::Kind::VarRef, entry.index});
            break;
        case EEntryType::CmdPtr:
            pushVal(entry.index);
            break;
        case EEntryType::Cmd:
            break;
    }
}

void Interpreter::setVarAndPop(int val) {
    if (stack.empty()) {
        throw std::runtime_error("Ошибка стека в команде SET");
    }

    StackItem item = stack.back();
    stack.pop_back();

    if (item.kind != StackItem::Kind::VarRef) {
        throw std::runtime_error("Команда SET ожидает ссылку на переменную в стеке");
    }

    VarEntry& var = varTable.getByIndex(item.data);
    var.value = val;
    var.initialized = true;
}

void Interpreter::printDebugState() const {
    std::cout << "\n==================== ОТЛАДКА ====================\n";
    poliz.print(varTable, constTable, pos);

    std::cout << "Стек (" << stack.size() << "): [ ";
    for (size_t i = 0; i < stack.size(); ++i) {
        if (stack[i].kind == StackItem::Kind::IntVal) {
            std::cout << stack[i].data;
        } else {
            std::cout << "&" << varTable.getByIndex(stack[i].data).name;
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
                      << (v.initialized ? std::to_string(v.value) : "?");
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
                    int target = popVal();
                    if (target < 0 || target > poliz.size()) {
                        throw std::runtime_error("Некорректный адрес перехода JMP");
                    }
                    pos = target;
                    continue;
                }

                case ECmd::JZ: {
                    int target = popVal();
                    int cond = popVal();
                    if (cond == 0) {
                        if (target < 0 || target > poliz.size()) {
                            throw std::runtime_error("Некорректный адрес перехода JZ");
                        }
                        pos = target;
                        continue;
                    }
                    break;
                }

                case ECmd::ADD: {
                    int b = popVal();
                    int a = popVal();
                    pushVal(a + b);
                    break;
                }

                case ECmd::SUB: {
                    int b = popVal();
                    int a = popVal();
                    pushVal(a - b);
                    break;
                }

                case ECmd::CMPE: {
                    int b = popVal();
                    int a = popVal();
                    pushVal(a == b ? 1 : 0);
                    break;
                }

                case ECmd::CMPL: {
                    int b = popVal();
                    int a = popVal();
                    pushVal(a < b ? 1 : 0);
                    break;
                }

                case ECmd::CMPG: {
                    int b = popVal();
                    int a = popVal();
                    pushVal(a > b ? 1 : 0);
                    break;
                }

                case ECmd::SET: {
                    int val = popVal();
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

                    VarEntry& var = varTable.getByIndex(item.data);
                    std::cout << "Введите значение " << var.name << ": ";
                    while (!(std::cin >> var.value)) {
                        std::cin.clear();
                        std::cin.ignore(10000, '\n');
                        std::cout << "Некорректный ввод! Введите целое число для " << var.name << ": ";
                    }
                    std::cin.ignore(10000, '\n');
                    var.initialized = true;
                    break;
                }

                case ECmd::OUT: {
                    std::cout << "[Вывод] " << popVal() << "\n";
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
