// Entry point: runs a file, or starts the REPL.
#include <fstream>
#include <iostream>
#include <sstream>
#include "interpreter.hpp"
#include "lexer.hpp"
#include "parser.hpp"

// Parsed programs are kept, because stored functions point into them.
static std::vector<std::vector<StmtPtr>> programs;

// Returns 0 on success, 65 for a syntax error, 70 for a runtime error.
int run(Interpreter& interpreter, const std::string& source) {
    std::vector<Token> tokens = Lexer(source).scanTokens();

    bool badToken = false;
    for (const Token& t : tokens) {
        if (t.type == TokenType::Error) {
            std::cerr << "Line " << t.line << ", column " << t.column << ": " << t.text << '\n';
            badToken = true;
        }
    }
    if (badToken) return 65;

    Parser parser(std::move(tokens));
    programs.push_back(parser.parse());
    if (parser.hadError()) return 65;

    try {
        interpreter.run(programs.back());
    } catch (const RuntimeError& e) {
        std::cerr << "Line " << e.token.line << ", column " << e.token.column
                  << ": " << e.what() << '\n';
        return 70;
    }
    return 0;
}

// True while the REPL input has an unclosed { ( or [.
bool isIncomplete(const std::string& source) {
    int open = 0;
    for (const Token& t : Lexer(source).scanTokens()) {
        if (t.type == TokenType::LeftBrace || t.type == TokenType::LeftParen ||
            t.type == TokenType::LeftBracket) ++open;
        if (t.type == TokenType::RightBrace || t.type == TokenType::RightParen ||
            t.type == TokenType::RightBracket) --open;
    }
    return open > 0;
}

int main(int argc, char* argv[]) {
    Interpreter interpreter;

    if (argc > 2) {
        std::cerr << "Usage: interpreter [file]\n";
        return 64;
    }
    if (argc == 2) {
        std::ifstream file(argv[1]);
        if (!file) { std::cerr << "Cannot open " << argv[1] << '\n'; return 66; }
        std::ostringstream buffer;
        buffer << file.rdbuf();
        return run(interpreter, buffer.str());
    }

    std::string source, line;
    std::cout << "> ";
    while (std::getline(std::cin, line)) {
        source += line + '\n';
        if (isIncomplete(source)) {
            std::cout << "... ";
            continue;
        }
        run(interpreter, source);
        source.clear();
        std::cout << "> ";
    }
    std::cout << '\n';
}
