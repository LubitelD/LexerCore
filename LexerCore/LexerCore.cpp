// main.cpp — точка входу основної програми. Уся логіка лексера тепер у Lexer.h,
// тому її можна тестувати окремо в проєкті юніт-тестів.

#include "Lexer.h"

int main(int argc, char** argv) {
    if (argc < 2) {
        cerr << "Usage: " << argv[0] << " input.js [--mode=color|tokens]\n";
        return 1;
    }
    string path = argv[1];
    string mode = "tokens";
    if (argc >= 3) mode = argv[2]; // "--mode=color" or "color"
    try {
        string src = readFileAll(path);
        Lexer L(src);
        L.tokenize();
        if (mode == "--mode=color" || mode == "color") {
            printColorized(src, L.tokens);
        }
        else {
            printTokens(L.tokens);
        }
    }
    catch (exception& e) {
        cerr << "Error: " << e.what() << "\n";
        return 2;
    }
    return 0;
}