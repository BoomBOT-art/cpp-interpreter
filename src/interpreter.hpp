// Interpreter and Environment: run the AST.
#pragma once
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <variant>
#include "ast.hpp"

struct Array;
struct Function;
struct Builtin;
using Value = std::variant<std::monostate, double, bool, std::string,
                           std::shared_ptr<Array>, std::shared_ptr<Function>,
                           std::shared_ptr<Builtin>>;

struct RuntimeError : std::runtime_error {
    Token token;
    RuntimeError(const Token& t, const std::string& m) : std::runtime_error(m), token(t) {}
};

// --- variables and scopes ---
class Environment {
public:
    explicit Environment(std::shared_ptr<Environment> p = nullptr) : parent(std::move(p)) {}
    void define(const std::string& name, Value v) { values[name] = std::move(v); }
    Value& lookup(const Token& name) {
        auto it = values.find(name.text);
        if (it != values.end()) return it->second;
        if (parent) return parent->lookup(name);
        throw RuntimeError(name, "Undefined variable '" + name.text + "'.");
    }
private:
    std::unordered_map<std::string, Value> values;
    std::shared_ptr<Environment> parent;
};

struct Array { std::vector<Value> items; };
struct Function {
    const FunctionStmt* declaration;
    std::shared_ptr<Environment> closure;  // scope where it was defined
};
struct Builtin {
    std::size_t arity;
    std::function<Value(std::vector<Value>&, const Token&)> call;
};

inline std::string toText(const Value& v, int depth = 0) {
    if (std::holds_alternative<std::monostate>(v)) return "null";
    if (auto* b = std::get_if<bool>(&v)) return *b ? "true" : "false";
    if (auto* s = std::get_if<std::string>(&v)) return *s;
    if (auto* n = std::get_if<double>(&v)) {
        std::ostringstream out;
        out << std::setprecision(15) << *n;
        return out.str();
    }
    if (auto* a = std::get_if<std::shared_ptr<Array>>(&v)) {
        if (depth > 5) return "[...]";  // an array can contain itself
        std::string out = "[";
        for (std::size_t i = 0; i < (*a)->items.size(); ++i)
            out += (i ? ", " : "") + toText((*a)->items[i], depth + 1);
        return out + "]";
    }
    return "<function>";
}

class Interpreter {
public:
    Interpreter() : globals(std::make_shared<Environment>()), env(globals) { addBuiltins(); }

    void run(const std::vector<StmtPtr>& program) {
        env = globals;
        callDepth = 0;
        for (const auto& s : program) execute(*s);
    }

private:
    struct BreakSignal {};
    struct ContinueSignal {};
    struct ReturnSignal { Value value; };

    std::shared_ptr<Environment> globals, env;
    int callDepth = 0;

    // Runs statements in a new scope, then restores the old one.
    void executeBlock(const std::vector<StmtPtr>& statements, std::shared_ptr<Environment> scope) {
        struct Restore {
            std::shared_ptr<Environment>& slot;
            std::shared_ptr<Environment> old;
            ~Restore() { slot = old; }
        } restore{env, env};
        env = std::move(scope);
        for (const auto& s : statements) execute(*s);
    }

    static bool truthy(const Value& v) {
        if (std::holds_alternative<std::monostate>(v)) return false;
        if (auto* b = std::get_if<bool>(&v)) return *b;
        return true;
    }

    void execute(const Stmt& stmt) {
        if (auto* s = dynamic_cast<const ExpressionStmt*>(&stmt)) {
            evaluate(*s->expr);
        } else if (auto* s = dynamic_cast<const PrintStmt*>(&stmt)) {
            std::cout << toText(evaluate(*s->expr)) << std::endl;
        } else if (auto* s = dynamic_cast<const LetStmt*>(&stmt)) {
            env->define(s->name.text, s->init ? evaluate(*s->init) : Value{});
        } else if (auto* s = dynamic_cast<const BlockStmt*>(&stmt)) {
            executeBlock(s->statements, std::make_shared<Environment>(env));
        } else if (auto* s = dynamic_cast<const IfStmt*>(&stmt)) {
            if (truthy(evaluate(*s->condition))) execute(*s->thenBranch);
            else if (s->elseBranch) execute(*s->elseBranch);
        } else if (auto* s = dynamic_cast<const WhileStmt*>(&stmt)) {
            while (!s->condition || truthy(evaluate(*s->condition))) {
                try { execute(*s->body); }
                catch (const BreakSignal&) { break; }
                catch (const ContinueSignal&) {}
                if (s->increment) evaluate(*s->increment);
            }
        } else if (dynamic_cast<const BreakStmt*>(&stmt)) {
            throw BreakSignal{};
        } else if (dynamic_cast<const ContinueStmt*>(&stmt)) {
            throw ContinueSignal{};
        } else if (auto* s = dynamic_cast<const ReturnStmt*>(&stmt)) {
            throw ReturnSignal{s->value ? evaluate(*s->value) : Value{}};
        } else if (auto* s = dynamic_cast<const FunctionStmt*>(&stmt)) {
            env->define(s->name.text, std::make_shared<Function>(Function{s, env}));
        }
    }

    Value evaluate(const Expr& expr) {
        if (auto* e = dynamic_cast<const LiteralExpr*>(&expr)) {
            const Token& t = e->value;
            switch (t.type) {
                case TokenType::Number: return std::strtod(t.text.c_str(), nullptr);
                case TokenType::String: return t.text;
                case TokenType::True: return true;
                case TokenType::False: return false;
                default: return Value{};
            }
        }
        if (auto* e = dynamic_cast<const VariableExpr*>(&expr)) return env->lookup(e->name);
        if (auto* e = dynamic_cast<const AssignExpr*>(&expr)) {
            Value v = evaluate(*e->value);
            env->lookup(e->name) = v;
            return v;
        }
        if (auto* e = dynamic_cast<const ArrayExpr*>(&expr)) {
            auto array = std::make_shared<Array>();
            for (const auto& item : e->items) array->items.push_back(evaluate(*item));
            return array;
        }
        if (auto* e = dynamic_cast<const UnaryExpr*>(&expr)) {
            Value right = evaluate(*e->right);
            if (e->op.type == TokenType::Bang) return !truthy(right);
            return -number(right, e->op);
        }
        if (auto* e = dynamic_cast<const BinaryExpr*>(&expr)) return binary(*e);
        if (auto* e = dynamic_cast<const CallExpr*>(&expr)) return call(*e);
        if (auto* e = dynamic_cast<const IndexExpr*>(&expr)) {
            Value object = evaluate(*e->object);
            Value index = evaluate(*e->index);
            if (auto* s = std::get_if<std::string>(&object))
                return std::string(1, (*s)[position(index, s->size(), e->bracket)]);
            auto array = toArray(object, e->bracket);
            return array->items[position(index, array->items.size(), e->bracket)];
        }
        auto& e = dynamic_cast<const IndexAssignExpr&>(expr);
        auto array = toArray(evaluate(*e.object), e.bracket);
        Value index = evaluate(*e.index);
        Value v = evaluate(*e.value);
        array->items[position(index, array->items.size(), e.bracket)] = v;
        return v;
    }

    static double number(const Value& v, const Token& at) {
        if (auto* n = std::get_if<double>(&v)) return *n;
        throw RuntimeError(at, "Expected a number.");
    }
    static std::shared_ptr<Array> toArray(const Value& v, const Token& at) {
        if (auto* a = std::get_if<std::shared_ptr<Array>>(&v)) return *a;
        throw RuntimeError(at, "Expected an array.");
    }
    static std::size_t position(const Value& v, std::size_t size, const Token& at) {
        double i = number(v, at);
        if (i != std::floor(i) || i < 0 || i >= static_cast<double>(size))
            throw RuntimeError(at, "Index " + toText(v) + " is out of range.");
        return static_cast<std::size_t>(i);
    }

    Value binary(const BinaryExpr& e) {
        Value a = evaluate(*e.left);
        if (e.op.type == TokenType::OrOr) return truthy(a) ? a : evaluate(*e.right);
        if (e.op.type == TokenType::AndAnd) return truthy(a) ? evaluate(*e.right) : a;
        Value b = evaluate(*e.right);

        if (e.op.type == TokenType::EqualEqual) return a == b;
        if (e.op.type == TokenType::BangEqual) return a != b;

        auto* s = std::get_if<std::string>(&a);
        auto* t = std::get_if<std::string>(&b);
        if (e.op.type == TokenType::Plus && s && t) return *s + *t;

        double x = number(a, e.op), y = number(b, e.op);
        switch (e.op.type) {
            case TokenType::Plus: return x + y;
            case TokenType::Minus: return x - y;
            case TokenType::Star: return x * y;
            case TokenType::Slash:
            case TokenType::Percent:
                if (y == 0) throw RuntimeError(e.op, "Division by zero.");
                return e.op.type == TokenType::Slash ? x / y : std::fmod(x, y);
            case TokenType::Less: return x < y;
            case TokenType::LessEqual: return x <= y;
            case TokenType::Greater: return x > y;
            case TokenType::GreaterEqual: return x >= y;
            default: throw RuntimeError(e.op, "Unknown operator.");
        }
    }

    Value call(const CallExpr& e) {
        Value callee = evaluate(*e.callee);
        std::vector<Value> args;
        for (const auto& a : e.args) args.push_back(evaluate(*a));

        auto checkCount = [&](std::size_t wanted) {
            if (args.size() != wanted)
                throw RuntimeError(e.paren, "Expected " + std::to_string(wanted) +
                                   " arguments but got " + std::to_string(args.size()) + ".");
        };
        if (auto* b = std::get_if<std::shared_ptr<Builtin>>(&callee)) {
            checkCount((*b)->arity);
            return (*b)->call(args, e.paren);
        }
        auto* f = std::get_if<std::shared_ptr<Function>>(&callee);
        if (!f) throw RuntimeError(e.paren, "Only functions can be called.");

        std::shared_ptr<Function> function = *f;
        const FunctionStmt& d = *function->declaration;
        checkCount(d.params.size());
        if (callDepth >= 1000) throw RuntimeError(e.paren, "Stack overflow.");

        auto scope = std::make_shared<Environment>(function->closure);
        for (std::size_t i = 0; i < args.size(); ++i) scope->define(d.params[i].text, args[i]);

        ++callDepth;
        Value result;
        try { executeBlock(d.body, scope); }
        catch (const ReturnSignal& r) { result = r.value; }
        --callDepth;
        return result;
    }

    // --- standard library ---
    void builtin(const std::string& name, std::size_t arity,
                 std::function<Value(std::vector<Value>&, const Token&)> body) {
        globals->define(name, std::make_shared<Builtin>(Builtin{arity, std::move(body)}));
    }
    void addBuiltins() {
        builtin("input", 0, [](std::vector<Value>&, const Token&) -> Value {
            std::string line;
            if (!std::getline(std::cin, line)) return Value{};
            return line;
        });
        builtin("num", 1, [](std::vector<Value>& a, const Token& at) -> Value {
            std::string s = toText(a[0]);
            char* end = nullptr;
            double n = std::strtod(s.c_str(), &end);
            if (s.empty() || *end != '\0') throw RuntimeError(at, "'" + s + "' is not a number.");
            return n;
        });
        builtin("str", 1, [](std::vector<Value>& a, const Token&) -> Value { return toText(a[0]); });
        builtin("len", 1, [](std::vector<Value>& a, const Token& at) -> Value {
            if (auto* s = std::get_if<std::string>(&a[0])) return static_cast<double>(s->size());
            return static_cast<double>(toArray(a[0], at)->items.size());
        });
        builtin("push", 2, [](std::vector<Value>& a, const Token& at) -> Value {
            toArray(a[0], at)->items.push_back(a[1]);
            return Value{};
        });
        builtin("pop", 1, [](std::vector<Value>& a, const Token& at) -> Value {
            auto array = toArray(a[0], at);
            if (array->items.empty()) throw RuntimeError(at, "Cannot pop an empty array.");
            Value last = array->items.back();
            array->items.pop_back();
            return last;
        });
        builtin("clock", 0, [](std::vector<Value>&, const Token&) -> Value {
            auto now = std::chrono::steady_clock::now().time_since_epoch();
            return std::chrono::duration<double>(now).count();
        });
    }
};
