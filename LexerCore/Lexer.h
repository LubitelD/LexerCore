#pragma once
// Lexer.h — ядро лексера, винесене в заголовок, щоб його можна було
// підключити і в основній програмі (main.cpp), і в проєкті тестів.

#include <algorithm>
#include <unordered_set>
#include <fstream>
#include <sstream>
#include <iostream>
#include <vector>
#include <string>
#include <stdexcept>
#include <cctype>

using namespace std;

enum class TokenType {
    NUMBER,
    STRING,
    CHAR,
    IDENTIFIER,
    KEYWORD,
    OPERATOR,
    PUNCTUATOR,
    COMMENT,
    DIRECTIVE,
    ERROR,
    END_OF_FILE
};

struct Token {
    TokenType type;
    string lexeme;
    int line;
    int col;
    size_t start;
    size_t length;
    string message;
};

static const unordered_set<string> KEYWORDS = {
    "break","case","catch","class","const","continue","debugger","default","delete",
    "do","else","export","extends","finally","for","function","if","import","in",
    "instanceof","let","new","return","super","switch","this","throw","try","typeof",
    "var","void","while","with","yield","await","enum","implements","interface","package","private","protected","public","static","async","await","of"
};

struct Lexer {
    string src;
    size_t i = 0;
    int line = 1;
    int col = 1;
    vector<Token> tokens;

    Lexer(const string& s) : src(s) {}

    bool eof() const { return i >= src.size(); }
    char peek(int k = 0) const { size_t p = i + k; return (p < src.size()) ? src[p] : '\0'; }
    char advance() {
        char c = peek();
        i++;
        if (c == '\n') { line++; col = 1; }
        else col++;
        return c;
    }

    void addToken(TokenType type, size_t startPos, size_t len, int tokLine, int tokCol, const string& lex, const string& msg = "") {
        tokens.push_back({ type, lex, tokLine, tokCol, startPos, len, msg });
    }

    static bool isIdentStart(char c) {
        return ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_' || c == '$');
    }
    static bool isIdentPart(char c) {
        return isIdentStart(c) || (c >= '0' && c <= '9');
    }

    void tokenize() {
        while (!eof()) {
            char c = peek();
            // whitespace
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                advance();
                continue;
            }

            size_t startPos = i;
            int tokLine = line;
            int tokCol = col;

            // comments or operator starting with '/'
            if (c == '/' && peek(1) == '/') {
                // single-line comment
                advance(); advance();
                string lex = "//";
                while (!eof() && peek() != '\n') lex.push_back(advance());
                addToken(TokenType::COMMENT, startPos, i - startPos, tokLine, tokCol, lex);
                continue;
            }
            if (c == '/' && peek(1) == '*') {
                // multi-line comment
                advance(); advance();
                string lex = "/*";
                bool closed = false;
                while (!eof()) {
                    char ch = advance();
                    lex.push_back(ch);
                    if (ch == '*' && peek() == '/') {
                        lex.push_back(advance());
                        closed = true;
                        break;
                    }
                }
                if (!closed) {
                    addToken(TokenType::ERROR, startPos, i - startPos, tokLine, tokCol, lex, "Unterminated comment");
                }
                else {
                    addToken(TokenType::COMMENT, startPos, i - startPos, tokLine, tokCol, lex);
                }
                continue;
            }

            // directive: line starts with #
            if (c == '#') {
                if (col == 1) {
                    string lex;
                    while (!eof() && peek() != '\n') lex.push_back(advance());
                    addToken(TokenType::DIRECTIVE, startPos, i - startPos, tokLine, tokCol, lex);
                    continue;
                }
                // else fall through as operator
            }

            // strings: ', ", `
            if (c == '\'' || c == '"' || c == '`') {
                char quote = c;
                advance();
                string lex;
                lex.push_back(quote);
                bool closed = false;
                while (!eof()) {
                    char ch = advance();
                    lex.push_back(ch);
                    if (ch == '\\') {
                        if (!eof()) {
                            lex.push_back(advance());
                        }
                        continue;
                    }
                    if (ch == quote) {
                        closed = true;
                        break;
                    }
                    // note: for single/double-quoted JS strings, newline is not allowed (it breaks string),
                    // for template literals (`) newline allowed
                    if ((quote == '\'' || quote == '"') && ch == '\n') {
                        break;
                    }
                }
                if (!closed) {
                    addToken(TokenType::ERROR, startPos, i - startPos, tokLine, tokCol, lex, "Unterminated string");
                }
                else {
                    // Distinguish CHAR vs STRING: 'a' -> CHAR, 'ab' -> STRING
                    if (quote == '\'' && lex.size() >= 3) {
                        string inner = lex.substr(1, lex.size() - 2);
                        bool isChar = (inner.size() == 1 && inner[0] != '\\');
                        if (isChar) addToken(TokenType::CHAR, startPos, i - startPos, tokLine, tokCol, lex);
                        else addToken(TokenType::STRING, startPos, i - startPos, tokLine, tokCol, lex);
                    }
                    else {
                        addToken(TokenType::STRING, startPos, i - startPos, tokLine, tokCol, lex);
                    }
                }
                continue;
            }

            // number: decimal / float / hex (0x)
            if ((c >= '0' && c <= '9') || (c == '.' && (peek(1) >= '0' && peek(1) <= '9'))) {
                string lex;
                bool isHex = false;
                // hex: 0x...
                if (c == '0' && (peek(1) == 'x' || peek(1) == 'X')) {
                    lex.push_back(advance()); // 0
                    lex.push_back(advance()); // x
                    bool any = false;
                    while (!eof() && isxdigit(peek())) { any = true; lex.push_back(advance()); }
                    if (!any) {
                        addToken(TokenType::ERROR, startPos, i - startPos, tokLine, tokCol, lex, "Invalid hex literal");
                    }
                    else {
                        addToken(TokenType::NUMBER, startPos, i - startPos, tokLine, tokCol, lex);
                    }
                    continue;
                }
                // decimal / float
                bool seenDot = false;
                bool seenExp = false;
                // leading digits
                if (c == '.') {
                    // .5 style
                    seenDot = true;
                    lex.push_back(advance());
                    while (!eof() && isdigit(peek())) lex.push_back(advance());
                }
                else {
                    while (!eof() && isdigit(peek())) lex.push_back(advance());
                    if (peek() == '.') {
                        seenDot = true;
                        lex.push_back(advance());
                        while (!eof() && isdigit(peek())) lex.push_back(advance());
                    }
                }
                // exponent
                if (peek() == 'e' || peek() == 'E') {
                    seenExp = true;
                    lex.push_back(advance());
                    if (peek() == '+' || peek() == '-') lex.push_back(advance());
                    bool any = false;
                    while (!eof() && isdigit(peek())) { any = true; lex.push_back(advance()); }
                    if (!any) {
                        addToken(TokenType::ERROR, startPos, i - startPos, tokLine, tokCol, lex, "Invalid exponent in number");
                        continue;
                    }
                }
                addToken(TokenType::NUMBER, startPos, i - startPos, tokLine, tokCol, lex);
                continue;
            }

            // identifier or keyword
            if (isIdentStart(c)) {
                string lex;
                while (!eof() && isIdentPart(peek())) lex.push_back(advance());
                // classify
                if (KEYWORDS.count(lex)) addToken(TokenType::KEYWORD, startPos, i - startPos, tokLine, tokCol, lex);
                else addToken(TokenType::IDENTIFIER, startPos, i - startPos, tokLine, tokCol, lex);
                continue;
            }

            // operators and punctuators: greedy match
            static const vector<string> OPS = {
                ">>>=", "===", "!==", ">>>", "<<=", ">>=", "==", "!=", "<=", ">=", "++", "--", "&&", "||", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "=>", "...",
                "<<", ">>", "<", ">", "+", "-", "*", "/", "%", "=", "!", "~", "&", "|", "^", "?", ":", ".", ",", ";", "(", ")", "{", "}", "[", "]"
            };
            bool matched = false;
            for (const auto& op : OPS) {
                size_t L = op.size();
                if (i + L <= src.size() && src.compare(i, L, op) == 0) {
                    string lex = op;
                    for (size_t k = 0; k < L; ++k) advance();
                    // classify punctuation vs operator
                    bool isPunct = (lex == "," || lex == ";" || lex == "(" || lex == ")" || lex == "{" || lex == "}" || lex == "[" || lex == "]" || lex == ":" || lex == ".");
                    addToken(isPunct ? TokenType::PUNCTUATOR : TokenType::OPERATOR, startPos, L, tokLine, tokCol, lex);
                    matched = true;
                    break;
                }
            }
            if (matched) continue;

            // unknown single char -> error token
            {
                string lex;
                lex.push_back(advance());
                addToken(TokenType::ERROR, startPos, 1, tokLine, tokCol, lex, "Unknown symbol");
            }
        } // while

        addToken(TokenType::END_OF_FILE, src.size(), 0, line, col, "");
    } // tokenize
};

namespace ANSI {
    const string RESET = "\033[0m";
    const string RED = "\033[31m";
    const string GREEN = "\033[32m";
    const string YELLOW = "\033[33m";
    const string BLUE = "\033[34m";
    const string MAGENTA = "\033[35m";
    const string CYAN = "\033[36m";
    const string GRAY = "\033[90m";
}

inline string typeName(TokenType t) {
    switch (t) {
    case TokenType::NUMBER: return "NUMBER";
    case TokenType::STRING: return "STRING";
    case TokenType::CHAR: return "CHAR";
    case TokenType::IDENTIFIER: return "IDENTIFIER";
    case TokenType::KEYWORD: return "KEYWORD";
    case TokenType::OPERATOR: return "OPERATOR";
    case TokenType::PUNCTUATOR: return "PUNCTUATOR";
    case TokenType::COMMENT: return "COMMENT";
    case TokenType::DIRECTIVE: return "DIRECTIVE";
    case TokenType::ERROR: return "ERROR";
    case TokenType::END_OF_FILE: return "EOF";
    }
    return "UNKNOWN";
}

inline void printTokens(const vector<Token>& toks) {
    for (auto& t : toks) {
        if (t.type == TokenType::END_OF_FILE) continue;
        cout << "<\"" << t.lexeme << "\" , " << typeName(t.type) << " , " << t.line << ":" << t.col;
        if (!t.message.empty()) cout << " , msg=\"" << t.message << "\"";
        cout << ">\n";
    }
}

inline void printColorized(const string& src, const vector<Token>& toks) {
    // walk over tokens in order; print source pieces between tokens unchanged
    size_t cursor = 0;
    for (auto& t : toks) {
        if (t.type == TokenType::END_OF_FILE) break;
        if (t.start > cursor) {
            cout << src.substr(cursor, t.start - cursor);
        }
        string color = ANSI::RESET;
        switch (t.type) {
        case TokenType::KEYWORD: color = ANSI::BLUE; break;
        case TokenType::STRING:
        case TokenType::CHAR: color = ANSI::GREEN; break;
        case TokenType::NUMBER: color = ANSI::MAGENTA; break;
        case TokenType::COMMENT: color = ANSI::GRAY; break;
        case TokenType::IDENTIFIER: color = ANSI::RESET; break;
        case TokenType::OPERATOR:
        case TokenType::PUNCTUATOR: color = ANSI::YELLOW; break;
        case TokenType::DIRECTIVE: color = ANSI::CYAN; break;
        case TokenType::ERROR: color = ANSI::RED; break;
        default: color = ANSI::RESET; break;
        }
        cout << color << t.lexeme << ANSI::RESET;
        cursor = t.start + t.length;
    }
    if (cursor < src.size()) cout << src.substr(cursor);
}

inline string readFileAll(const string& path) {
    ifstream in(path);
    if (!in) {
        throw runtime_error("Cannot open file: " + path);
    }
    ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}
