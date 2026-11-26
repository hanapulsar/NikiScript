#include "Lexer.h"
#include <iostream>

#ifdef _WIN32
#include <windows.h>
#endif

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    Lexer lexer;
    std::string code = 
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
        "end.";

    if (!lexer.analyze(code)) {
        std::cout << "Ошибка на позиции " << lexer.getErrorPos()
                  << ": " << lexer.getErrorMsg() << "\n";
        return 1;
    }

    std::cout << "--- СПИСОК ТОКЕНОВ ---\n";
    for (const auto& t : lexer.getTokens()) {
        std::cout << "[" << t.pos << "] " << t.raw
                  << " -> " << tokenTypeToString(t.type)
                  << " (index=" << t.index << ")\n";
    }

    lexer.getVarTable().printTable();

    return 0;
}