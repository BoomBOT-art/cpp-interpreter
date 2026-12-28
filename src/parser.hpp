// Parser: turns tokens into an AST (recursive descent).
#pragma once
#include <initializer_list>
#include <iostream>
#include <stdexcept>
#include <string>
#include "ast.hpp"

class Parser {
public:
    explicit Parser(std::vector<Token> t) : tokens(std::move(t)) {}

    std::vector<StmtPtr> parse() {
        std::vector<StmtPtr> program;
        while (!isAtEnd())
            if (StmtPtr s = declaration()) program.push_back(std::move(s));
        return program;
    }
    bool hadError() const { return failed; }

private:
    std::vector<Token> tokens;
    std::size_t current = 0;
    int blockDepth = 0, loopDepth = 0, functionDepth = 0;
    bool failed = false;

    // --- helpers ---
    const Token& peek() const { return tokens[current]; }
    const Token& previous() const { return tokens[current - 1]; }
    bool isAtEnd() const { return peek().type == TokenType::EndOfFile; }
    bool check(TokenType type) const { return peek().type == type; }
    Token advance() {
        if (!isAtEnd()) ++current;
        return previous();
    }
    bool match(std::initializer_list<TokenType> types) {
        for (TokenType type : types)
            if (check(type)) { advance(); return true; }
        return false;
    }
    std::runtime_error error(const std::string& message) {
        failed = true;
        std::cerr << "Line " << peek().line << ", column " << peek().column
                  << " at " << (isAtEnd() ? "end of file" : "'" + peek().text + "'")
                  << ": " << message << '\n';
        return std::runtime_error(message);
    }
    Token consume(TokenType type, const std::string& message) {
        if (check(type)) return advance();
        throw error(message);
    }
    void synchronize() {  // after an error, skip to the next statement
        while (!isAtEnd()) {
            if (blockDepth > 0 && check(TokenType::RightBrace)) return;
            if (advance().type == TokenType::Semicolon) return;
            switch (peek().type) {
                case TokenType::Let: case TokenType::Print: case TokenType::If:
                case TokenType::While: case TokenType::For: case TokenType::Fun:
                case TokenType::Return: return;
                default: break;
            }
        }
    }

    // --- statements ---
    StmtPtr declaration() {
        int blocks = blockDepth, loops = loopDepth, functions = functionDepth;
        try {
            if (match({TokenType::Let})) return letStatement();
            if (match({TokenType::Fun})) return function();
            return statement();
        } catch (const std::runtime_error&) {
            blockDepth = blocks;
            loopDepth = loops;
            functionDepth = functions;
            synchronize();
            return nullptr;
        }
    }
    StmtPtr letStatement() {
        auto s = std::make_unique<LetStmt>();
        s->name = consume(TokenType::Identifier, "Expected a variable name.");
        if (match({TokenType::Equal})) s->init = expression();
        consume(TokenType::Semicolon, "Expected ';' after declaration.");
        return s;
    }
    StmtPtr function() {
        auto f = std::make_unique<FunctionStmt>();
        f->name = consume(TokenType::Identifier, "Expected a function name.");
        consume(TokenType::LeftParen, "Expected '(' after function name.");
        if (!check(TokenType::RightParen)) {
            do {
                f->params.push_back(consume(TokenType::Identifier, "Expected a parameter name."));
            } while (match({TokenType::Comma}));
        }
        consume(TokenType::RightParen, "Expected ')' after parameters.");
        consume(TokenType::LeftBrace, "Expected '{' before function body.");
        int outerLoops = loopDepth;
        loopDepth = 0;  // break cannot jump out of a function
        ++functionDepth;
        f->body = block();
        --functionDepth;
        loopDepth = outerLoops;
        return f;
    }
    StmtPtr statement() {
        if (match({TokenType::Print})) return printStatement();
        if (match({TokenType::If})) return ifStatement();
        if (match({TokenType::While})) return whileStatement();
        if (match({TokenType::For})) return forStatement();
        if (match({TokenType::Return})) return returnStatement();
        if (match({TokenType::Break, TokenType::Continue})) return jumpStatement();
        if (match({TokenType::LeftBrace})) {
            auto b = std::make_unique<BlockStmt>();
            b->statements = block();
            return b;
        }
        return expressionStatement();
    }
    StmtPtr expressionStatement() {
        auto s = std::make_unique<ExpressionStmt>();
        s->expr = expression();
        consume(TokenType::Semicolon, "Expected ';' after expression.");
        return s;
    }
    StmtPtr printStatement() {
        auto s = std::make_unique<PrintStmt>();
        consume(TokenType::LeftParen, "Expected '(' after print.");
        s->expr = expression();
        consume(TokenType::RightParen, "Expected ')' after value.");
        consume(TokenType::Semicolon, "Expected ';' after print.");
        return s;
    }
    ExprPtr condition() {
        consume(TokenType::LeftParen, "Expected '(' before condition.");
        ExprPtr e = expression();
        consume(TokenType::RightParen, "Expected ')' after condition.");
        return e;
    }
    StmtPtr ifStatement() {
        auto s = std::make_unique<IfStmt>();
        s->condition = condition();
        s->thenBranch = statement();
        if (match({TokenType::Else})) s->elseBranch = statement();
        return s;
    }
    StmtPtr loopBody() {
        ++loopDepth;
        StmtPtr body = statement();
        --loopDepth;
        return body;
    }
    StmtPtr whileStatement() {
        auto s = std::make_unique<WhileStmt>();
        s->condition = condition();
        s->body = loopBody();
        return s;
    }
    // for (init; condition; increment) body  ->  { init; while loop }
    StmtPtr forStatement() {
        consume(TokenType::LeftParen, "Expected '(' after for.");
        auto outer = std::make_unique<BlockStmt>();
        if (match({TokenType::Let})) outer->statements.push_back(letStatement());
        else if (!match({TokenType::Semicolon})) outer->statements.push_back(expressionStatement());

        auto loop = std::make_unique<WhileStmt>();
        if (!check(TokenType::Semicolon)) loop->condition = expression();
        consume(TokenType::Semicolon, "Expected ';' after loop condition.");
        if (!check(TokenType::RightParen)) loop->increment = expression();
        consume(TokenType::RightParen, "Expected ')' after for clauses.");
        loop->body = loopBody();
        outer->statements.push_back(std::move(loop));
        return outer;
    }
    StmtPtr returnStatement() {
        if (functionDepth == 0) { failed = true; std::cerr << "Line " << previous().line << ": 'return' outside a function.\n"; }
        auto s = std::make_unique<ReturnStmt>();
        if (!check(TokenType::Semicolon)) s->value = expression();
        consume(TokenType::Semicolon, "Expected ';' after return.");
        return s;
    }
    StmtPtr jumpStatement() {
        Token keyword = previous();
        if (loopDepth == 0) { failed = true; std::cerr << "Line " << keyword.line << ": '" << keyword.text << "' outside a loop.\n"; }
        consume(TokenType::Semicolon, "Expected ';'.");
        if (keyword.type == TokenType::Break) return std::make_unique<BreakStmt>();
        return std::make_unique<ContinueStmt>();
    }
    std::vector<StmtPtr> block() {
        std::vector<StmtPtr> statements;
        ++blockDepth;
        while (!check(TokenType::RightBrace) && !isAtEnd())
            if (StmtPtr s = declaration()) statements.push_back(std::move(s));
        --blockDepth;
        consume(TokenType::RightBrace, "Expected '}' after block.");
        return statements;
    }

    // --- expressions, lowest precedence first ---
    ExprPtr expression() { return assignment(); }

    ExprPtr assignment() {
        ExprPtr left = binary(0);
        if (!check(TokenType::Equal)) return left;
        if (auto* v = dynamic_cast<VariableExpr*>(left.get())) {
            auto a = std::make_unique<AssignExpr>();
            a->name = v->name;
            advance();
            a->value = assignment();
            return a;
        }
        if (auto* i = dynamic_cast<IndexExpr*>(left.get())) {
            auto a = std::make_unique<IndexAssignExpr>();
            a->object = std::move(i->object);
            a->bracket = i->bracket;
            a->index = std::move(i->index);
            advance();
            a->value = assignment();
            return a;
        }
        throw error("Cannot assign to this.");
    }

    // One function for every binary operator: a higher level binds tighter.
    static int precedence(TokenType t) {
        switch (t) {
            case TokenType::OrOr: return 1;
            case TokenType::AndAnd: return 2;
            case TokenType::EqualEqual: case TokenType::BangEqual: return 3;
            case TokenType::Less: case TokenType::LessEqual:
            case TokenType::Greater: case TokenType::GreaterEqual: return 4;
            case TokenType::Plus: case TokenType::Minus: return 5;
            case TokenType::Star: case TokenType::Slash: case TokenType::Percent: return 6;
            default: return 0;  // not a binary operator
        }
    }
    ExprPtr binary(int minimum) {
        ExprPtr left = unary();
        while (precedence(peek().type) > minimum) {
            auto b = std::make_unique<BinaryExpr>();
            b->op = advance();
            b->left = std::move(left);
            b->right = binary(precedence(b->op.type));
            left = std::move(b);
        }
        return left;
    }
    ExprPtr unary() {
        if (match({TokenType::Bang, TokenType::Minus})) {
            auto u = std::make_unique<UnaryExpr>();
            u->op = previous();
            u->right = unary();
            return u;
        }
        return postfix();
    }
    std::vector<ExprPtr> list(TokenType closing, const std::string& message) {
        std::vector<ExprPtr> items;
        if (!check(closing)) {
            do { items.push_back(expression()); } while (match({TokenType::Comma}));
        }
        consume(closing, message);
        return items;
    }
    ExprPtr postfix() {  // calls f(x) and indexing a[i]
        ExprPtr e = primary();
        while (true) {
            if (match({TokenType::LeftParen})) {
                auto c = std::make_unique<CallExpr>();
                c->paren = previous();
                c->callee = std::move(e);
                c->args = list(TokenType::RightParen, "Expected ')' after arguments.");
                e = std::move(c);
            } else if (match({TokenType::LeftBracket})) {
                auto i = std::make_unique<IndexExpr>();
                i->bracket = previous();
                i->object = std::move(e);
                i->index = expression();
                consume(TokenType::RightBracket, "Expected ']' after index.");
                e = std::move(i);
            } else {
                return e;
            }
        }
    }
    ExprPtr primary() {
        if (match({TokenType::Number, TokenType::String, TokenType::True,
                   TokenType::False, TokenType::Null})) {
            auto l = std::make_unique<LiteralExpr>();
            l->value = previous();
            return l;
        }
        if (match({TokenType::Identifier})) {
            auto v = std::make_unique<VariableExpr>();
            v->name = previous();
            return v;
        }
        if (match({TokenType::LeftBracket})) {
            auto a = std::make_unique<ArrayExpr>();
            a->items = list(TokenType::RightBracket, "Expected ']' after array items.");
            return a;
        }
        if (match({TokenType::LeftParen})) {
            ExprPtr e = expression();
            consume(TokenType::RightParen, "Expected ')' after expression.");
            return e;
        }
        throw error("Expected an expression.");
    }
};
