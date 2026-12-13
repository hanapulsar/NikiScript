#include "Lexer.h"
#include "Poliz.h"
#include "Parser.h"
#include "Interpreter.h"

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>

#ifdef _WIN32
#include <windows.h>
#endif

void printErrorWithLine(const std::string& code, int pos, const std::string& msg) {
    int line = 1, col = 1;
    for (int i = 0; i < pos && i < static_cast<int>(code.size()); ++i) {
        if (code[i] == '\n') { line++; col = 1; }
        else col++;
    }
    std::cout << "Ошибка [строка " << line << ", столбец " << col << "]: " << msg << "\n";
}

bool loadFile(const std::string& path, std::string& outText) {
    std::ifstream file(path);
    if (!file.is_open()) return false;
    std::ostringstream ss;
    ss << file.rdbuf();
    outText = ss.str();
    return true;
}

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    const std::string code =
        "if a <= 3.14 and not (b <> 0) then a := a * 2.5 / 2 else a := 0;";

    std::cout << "\n--- ИСХОДНЫЙ КОД ---\n" << code << "\n";

    // 1. Лексический анализ
    Lexer lexer;
    if (!lexer.analyze(code)) {
        printErrorWithLine(code, lexer.getErrorPos(), "Лексическая ошибка: " + lexer.getErrorMsg());
        return 1;
    }

    std::cout << "\n--- ТОКЕНЫ ---\n";
    for (const Token& token : lexer.getTokens()) {
        std::cout << tokenTypeToString(token.type)
                  << " | raw=\"" << token.raw
                  << "\" | pos=" << token.pos
                  << " | index=" << token.index << "\n";
    }
    std::cout << "\n--- КОНСТАНТЫ ---\n";
    for (int i = 0; i < static_cast<int>(lexer.getConstTable().size()); ++i) {
        std::cout << i << ": " << lexer.getConstTable()[i].toString()
                  << " (" << (lexer.getConstTable()[i].isDouble() ? "double" : "int") << ")\n";
    }
    return 0;

    // 2. Синтаксический анализ + генерация ПОЛИЗа
    Poliz poliz;
    Parser parser(lexer.getTokens(), lexer.getVarTable(), poliz);
    if (!parser.parse()) {
        printErrorWithLine(code, parser.getErrorPos(), "Ошибка: " + parser.getErrorMsg());
        return 1;
    }

    std::cout << "Лексический и синтаксический анализ пройдены успешно!\n";
    poliz.print(lexer.getVarTable(), lexer.getConstTable());
    lexer.getVarTable().printTable();

    // 3. Интерпретация
    std::cout << "\nВыберите режим выполнения:\n"
              << "1 - обычный запуск\n"
              << "2 - пошаговая отладка\n"
              << "> ";
    int mode = 1;
    if (!(std::cin >> mode)) {
        mode = 1;
    }
    std::cin.ignore(10000, '\n');

    try {
        Interpreter interpreter(poliz, lexer.getVarTable(), lexer.getConstTable());
        interpreter.run(mode == 2);
    } catch (const std::exception& e) {
        std::cout << "\nОшибка времени выполнения: " << e.what() << "\n";
        return 1;
    }

    std::cout << "\n--- ИТОГОВЫЕ ЗНАЧЕНИЯ ПЕРЕМЕННЫХ ---\n";
    for (int i = 0; i < lexer.getVarTable().count(); ++i) {
        const VarEntry& v = lexer.getVarTable().getByIndex(i);
        std::cout << v.name << " = "
                  << (v.initialized ? v.value.toString() : "?") << "\n";
    }

    return 0;
}

// g++ -std=c++17 -Wall -Wextra -Iinclude src/HashTable.cpp src/Lexer.cpp src/Poliz.cpp src/Parser.cpp src/Interpreter.cpp src/main.cpp -o interp.exe
