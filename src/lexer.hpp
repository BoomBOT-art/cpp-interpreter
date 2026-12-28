// Lexer: turns source code into tokens.
#pragma once
#include <cctype>
#include <cstddef>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

enum class TokenType {
    LeftParen, RightParen, LeftBrace, RightBrace, LeftBracket, RightBracket,
    Semicolon, Comma, Plus, Minus, Star, Slash, Percent,
    Bang, BangEqual, Equal, EqualEqual, Less, LessEqual, Greater, GreaterEqual,
    AndAnd, OrOr,
    Identifier, String, Number,
    Let, Print, If, Else, While, For, Break, Continue, Fun, Return, True, False, Null,
    Error, EndOfFile
};

struct Token {
    TokenType type;
    std::string text;  // source text; decoded value for strings; message for errors
    int line;
    int column;
};

class Lexer {
public:
    explicit Lexer(std::string s) : source(std::move(s)) {}

    std::vector<Token> scanTokens() {
        while (!isAtEnd()) {
            start = current;
            startLine = line;
            startColumn = column;
            scanToken();
        }
        tokens.push_back({TokenType::EndOfFile, "", line, column});
        return tokens;
    }

private:
    std::string source;
    std::vector<Token> tokens;
    std::size_t start = 0, current = 0;
    int line = 1, column = 1, startLine = 1, startColumn = 1;

    static bool isDigit(char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }
    static bool isAlpha(char c) { return std::isalpha(static_cast<unsigned char>(c)) != 0 || c == '_'; }

    bool isAtEnd() const { return current >= source.size(); }
    char peek() const { return isAtEnd() ? '\0' : source[current]; }
    char peekNext() const { return current + 1 >= source.size() ? '\0' : source[current + 1]; }

    char advance() {
        char c = source[current++];
        if (c == '\n') { ++line; column = 1; }
        else { ++column; }
        return c;
    }
    bool match(char expected) {
        if (isAtEnd() || source[current] != expected) return false;
        advance();
        return true;
    }
    void add(TokenType type) { add(type, source.substr(start, current - start)); }
    void add(TokenType type, const std::string& text) {
        tokens.push_back({type, text, startLine, startColumn});
    }

    void scanToken() {
        char c = advance();
        switch (c) {
            case '(': add(TokenType::LeftParen); break;
            case ')': add(TokenType::RightParen); break;
            case '{': add(TokenType::LeftBrace); break;
            case '}': add(TokenType::RightBrace); break;
            case '[': add(TokenType::LeftBracket); break;
            case ']': add(TokenType::RightBracket); break;
            case ';': add(TokenType::Semicolon); break;
            case ',': add(TokenType::Comma); break;
            case '+': add(TokenType::Plus); break;
            case '-': add(TokenType::Minus); break;
            case '*': add(TokenType::Star); break;
            case '%': add(TokenType::Percent); break;
            case '!': add(match('=') ? TokenType::BangEqual : TokenType::Bang); break;
            case '=': add(match('=') ? TokenType::EqualEqual : TokenType::Equal); break;
            case '<': add(match('=') ? TokenType::LessEqual : TokenType::Less); break;
            case '>': add(match('=') ? TokenType::GreaterEqual : TokenType::Greater); break;
            case '&':
                if (match('&')) add(TokenType::AndAnd);
                else add(TokenType::Error, "Expected '&&'.");
                break;
            case '|':
                if (match('|')) add(TokenType::OrOr);
                else add(TokenType::Error, "Expected '||'.");
                break;
            case '/':
                if (match('/')) {
                    while (!isAtEnd() && peek() != '\n') advance();
                } else {
                    add(TokenType::Slash);
                }
                break;
            case ' ': case '\t': case '\r': case '\n': break;
            case '"': string(); break;
            default:
                if (isDigit(c)) number();
                else if (isAlpha(c)) identifier();
                else add(TokenType::Error, std::string("Unexpected character '") + c + "'.");
        }
    }

    void string() {
        std::string value;
        while (!isAtEnd() && peek() != '"') {
            char c = advance();
            if (c == '\\' && !isAtEnd()) {
                char e = advance();
                if (e == 'n') value += '\n';
                else if (e == 't') value += '\t';
                else if (e == '"' || e == '\\') value += e;
                else { value += '\\'; value += e; }
            } else {
                value += c;
            }
        }
        if (isAtEnd()) { add(TokenType::Error, "Unterminated string."); return; }
        advance();  // closing quote
        add(TokenType::String, value);
    }

    void number() {
        while (isDigit(peek())) advance();
        if (peek() == '.' && isDigit(peekNext())) {
            advance();
            while (isDigit(peek())) advance();
        }
        add(TokenType::Number);
    }

    void identifier() {
        while (isAlpha(peek()) || isDigit(peek())) advance();
        static const std::unordered_map<std::string, TokenType> keywords = {
            {"let", TokenType::Let},     {"print", TokenType::Print},
            {"if", TokenType::If},       {"else", TokenType::Else},
            {"while", TokenType::While}, {"for", TokenType::For},
            {"break", TokenType::Break}, {"continue", TokenType::Continue},
            {"fun", TokenType::Fun},     {"return", TokenType::Return},
            {"true", TokenType::True},   {"false", TokenType::False},
            {"null", TokenType::Null},
        };
        auto it = keywords.find(source.substr(start, current - start));
        add(it != keywords.end() ? it->second : TokenType::Identifier);
    }
};
