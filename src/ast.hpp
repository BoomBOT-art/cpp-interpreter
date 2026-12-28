// AST: the node types that make up a parsed program.
#pragma once
#include <memory>
#include <vector>
#include "lexer.hpp"

struct Expr { virtual ~Expr() = default; };
struct Stmt { virtual ~Stmt() = default; };
using ExprPtr = std::unique_ptr<Expr>;
using StmtPtr = std::unique_ptr<Stmt>;

// --- expressions ---
struct LiteralExpr : Expr { Token value; };
struct VariableExpr : Expr { Token name; };
struct ArrayExpr : Expr { std::vector<ExprPtr> items; };
struct UnaryExpr : Expr { Token op; ExprPtr right; };
struct BinaryExpr : Expr { ExprPtr left; Token op; ExprPtr right; };  // includes && and ||
struct AssignExpr : Expr { Token name; ExprPtr value; };
struct CallExpr : Expr { ExprPtr callee; Token paren; std::vector<ExprPtr> args; };
struct IndexExpr : Expr { ExprPtr object; Token bracket; ExprPtr index; };
struct IndexAssignExpr : Expr { ExprPtr object; Token bracket; ExprPtr index; ExprPtr value; };

// --- statements ---
struct ExpressionStmt : Stmt { ExprPtr expr; };
struct PrintStmt : Stmt { ExprPtr expr; };
struct LetStmt : Stmt { Token name; ExprPtr init; };
struct BlockStmt : Stmt { std::vector<StmtPtr> statements; };
struct IfStmt : Stmt { ExprPtr condition; StmtPtr thenBranch; StmtPtr elseBranch; };
struct WhileStmt : Stmt { ExprPtr condition; StmtPtr body; ExprPtr increment; };  // also used by for
struct BreakStmt : Stmt {};
struct ContinueStmt : Stmt {};
struct ReturnStmt : Stmt { ExprPtr value; };
struct FunctionStmt : Stmt { Token name; std::vector<Token> params; std::vector<StmtPtr> body; };
