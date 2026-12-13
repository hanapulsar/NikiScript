#include "Lexer.h"
#include "Poliz.h"
#include "Parser.h"
#include <iostream>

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

void testProgram(const std::string& title, const std::string& code) {
    std::cout << "\n==============================\n";
    std::cout << "ТЕСТ: " << title << "\n";
    std::cout << "==============================\n";

    Lexer lexer;
    if (!lexer.analyze(code)) {
        printErrorWithLine(code, lexer.getErrorPos(), "Лексическая: " + lexer.getErrorMsg());
        return;
    }

    Poliz poliz;
    Parser parser(lexer.getTokens(), lexer.getVarTable(), poliz);
    if (!parser.parse()) {
        printErrorWithLine(code, parser.getErrorPos(), "Парсер: " + parser.getErrorMsg());
        return;
    }

    std::cout << "УСПЕХ! Анализ пройден.\n";
    poliz.print(lexer.getVarTable(), lexer.getConstTable());
    lexer.getVarTable().printTable();
}

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    // 1. Корректная программа (сумма от 1 до n)
    testProgram("Корректная программа",
        "var n, sum;\n"
        "begin\n"
        "  read(n);\n"
        "  sum := 0;\n"
        "  while n > 0 do\n"
        "  begin\n"
        "    sum := sum + n;\n"
        "    n := n - 1;\n"
        "  end;\n"
        "  write(sum);\n"
        "end."
    );

    // 2. Семантическая ошибка: переменная не объявлена в var
    testProgram("Необъявленная переменная",
        "var n;\n"
        "begin\n"
        "  sum := 5;\n"
        "end."
    );

    // 3. Семантическая ошибка: повторное объявление
    testProgram("Дубликат в var",
        "var n, n;\n"
        "begin\n"
        "  n := 1;\n"
        "end."
    );

    // 4. Синтаксическая ошибка: забыли ';' или 'do'
    testProgram("Синтаксическая ошибка",
        "var n;\n"
        "begin\n"
        "  while n > 0\n"
        "    n := n - 1;\n"
        "end."
    );

    return 0;
}

// g++ -std=c++17 -Wall -Wextra -Iinclude src/HashTable.cpp src/Lexer.cpp src/Poliz.cpp src/Parser.cpp src/main.cpp -o interp.exe