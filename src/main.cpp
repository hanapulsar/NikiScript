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
    std::string code = "var n, sum; begin read(n); sum := 0; while n > 0 do begin sum := sum + n; n := n - 1; end; write(sum); end.";

    if (!lexer.analyze(code)) {
        std::cout << "Ошибка на позиции " << lexer.getErrorPos()
                  << ": " << lexer.getErrorMsg() << "\n";
        return 1;
    }

    for (const auto& t : lexer.getTokens()) {
        std::cout << "[" << t.pos << "] " << t.raw
                  << " -> " << tokenTypeToString(t.type)
                  << " (index=" << t.index << ")\n";
    }
    return 0;
}
