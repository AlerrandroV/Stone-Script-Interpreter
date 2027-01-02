#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "stone/diagnostic.hpp"

namespace stone {

// ---------------------------------------------------------------- expressions

enum class ExprKind : std::uint8_t {
    Int, Float, String, Bool, Null, Ident, This, Array,
    Unary, Binary, Member, Index, Call, New, Import,
};

enum class UnaryOp : std::uint8_t { Neg, Not };

enum class BinaryOp : std::uint8_t {
    Add, Sub, Mul, Div, Mod,
    Eq, Ne, Lt, Gt, Le, Ge,
    And, Or,
};

struct Expr {
    Expr(ExprKind k, SourceLoc l) : kind(k), loc(l) {}
    virtual ~Expr() = default;
    ExprKind kind;
    SourceLoc loc;
};
using ExprPtr = std::unique_ptr<Expr>;

struct IntLit : Expr {
    IntLit(SourceLoc l, std::int32_t v) : Expr(ExprKind::Int, l), value(v) {}
    std::int32_t value;
};

struct FloatLit : Expr {
    FloatLit(SourceLoc l, double v) : Expr(ExprKind::Float, l), value(v) {}
    double value;
};

struct StringLit : Expr {
    StringLit(SourceLoc l, std::string v) : Expr(ExprKind::String, l), value(std::move(v)) {}
    std::string value;
};

struct BoolLit : Expr {
    BoolLit(SourceLoc l, bool v) : Expr(ExprKind::Bool, l), value(v) {}
    bool value;
};

struct NullLit : Expr {
    explicit NullLit(SourceLoc l) : Expr(ExprKind::Null, l) {}
};

// A name. At run time it may resolve to a variable, a function, game state,
// or, failing all of those, its own text as a string (SPEC 2.7, 6.3).
struct Ident : Expr {
    Ident(SourceLoc l, std::string n) : Expr(ExprKind::Ident, l), name(std::move(n)) {}
    std::string name;
};

struct ThisExpr : Expr {
    explicit ThisExpr(SourceLoc l) : Expr(ExprKind::This, l) {}
};

struct ArrayLit : Expr {
    explicit ArrayLit(SourceLoc l) : Expr(ExprKind::Array, l) {}
    std::vector<ExprPtr> elements;
};

struct Unary : Expr {
    Unary(SourceLoc l, UnaryOp o, ExprPtr e) : Expr(ExprKind::Unary, l), op(o), operand(std::move(e)) {}
    UnaryOp op;
    ExprPtr operand;
};

struct Binary : Expr {
    Binary(SourceLoc l, BinaryOp o, ExprPtr a, ExprPtr b)
        : Expr(ExprKind::Binary, l), op(o), lhs(std::move(a)), rhs(std::move(b)) {}
    BinaryOp op;
    ExprPtr lhs, rhs;
};

struct Member : Expr {
    Member(SourceLoc l, ExprPtr o, std::string n)
        : Expr(ExprKind::Member, l), object(std::move(o)), name(std::move(n)) {}
    ExprPtr object;
    std::string name;
};

struct Index : Expr {
    Index(SourceLoc l, ExprPtr o, ExprPtr i)
        : Expr(ExprKind::Index, l), object(std::move(o)), index(std::move(i)) {}
    ExprPtr object, index;
};

struct Call : Expr {
    Call(SourceLoc l, ExprPtr c) : Expr(ExprKind::Call, l), callee(std::move(c)) {}
    ExprPtr callee;
    std::vector<ExprPtr> args;
};

// `new Path/Name` and `import Path/Name` used as expressions (SPEC 10).
struct NewExpr : Expr {
    NewExpr(SourceLoc l, std::string p) : Expr(ExprKind::New, l), path(std::move(p)) {}
    std::string path;
};

struct ImportExpr : Expr {
    ImportExpr(SourceLoc l, std::string p) : Expr(ExprKind::Import, l), path(std::move(p)) {}
    std::string path;
};

// Text with @expr@ interpolations, used by commands and prints (SPEC 9.1).
struct Template {
    struct Part {
        std::string literal;  // used when expr is null
        ExprPtr expr;
    };
    std::vector<Part> parts;
};

// ----------------------------------------------------------------- statements

enum class StmtKind : std::uint8_t {
    If, Var, Func, ForRange, ForEach, Return, Break, Continue,
    Import, Assign, IncDec, Command, Print, ExprStmt,
};

struct Stmt {
    Stmt(StmtKind k, SourceLoc l) : kind(k), loc(l) {}
    virtual ~Stmt() = default;
    StmtKind kind;
    SourceLoc loc;
};
using StmtPtr = std::unique_ptr<Stmt>;
using Block = std::vector<StmtPtr>;

struct IfStmt : Stmt {
    struct Branch {
        SourceLoc loc;
        ExprPtr cond;
        Block body;
    };
    explicit IfStmt(SourceLoc l) : Stmt(StmtKind::If, l) {}
    std::vector<Branch> branches;  // the '?' branch, then each ':?'
    bool has_else = false;
    Block else_body;
};

struct Code;  // what the compiler makes of a body (bytecode.hpp)

struct VarDecl : Stmt {
    VarDecl(SourceLoc l, std::string n) : Stmt(StmtKind::Var, l), name(std::move(n)) {}
    std::string name;
    ExprPtr init;  // may be null
};

struct FuncDecl : Stmt {
    FuncDecl(SourceLoc l, std::string n) : Stmt(StmtKind::Func, l), name(std::move(n)) {}
    std::string name;
    std::vector<std::string> params;
    Block body;
    mutable std::shared_ptr<const Code> code;  // made the first time it runs
};

struct ForRange : Stmt {
    ForRange(SourceLoc l, std::string v) : Stmt(StmtKind::ForRange, l), var(std::move(v)) {}
    std::string var;
    ExprPtr from, to;
    Block body;
};

struct ForEach : Stmt {
    ForEach(SourceLoc l, std::string v) : Stmt(StmtKind::ForEach, l), var(std::move(v)) {}
    std::string var;
    ExprPtr iterable;
    Block body;
};

struct ReturnStmt : Stmt {
    explicit ReturnStmt(SourceLoc l) : Stmt(StmtKind::Return, l) {}
    ExprPtr value;  // may be null
};

struct BreakStmt : Stmt {
    explicit BreakStmt(SourceLoc l) : Stmt(StmtKind::Break, l) {}
};

struct ContinueStmt : Stmt {
    explicit ContinueStmt(SourceLoc l) : Stmt(StmtKind::Continue, l) {}
};

struct ImportStmt : Stmt {
    ImportStmt(SourceLoc l, std::string p) : Stmt(StmtKind::Import, l), path(std::move(p)) {}
    std::string path;
};

struct AssignStmt : Stmt {
    AssignStmt(SourceLoc l, ExprPtr t, ExprPtr v)
        : Stmt(StmtKind::Assign, l), target(std::move(t)), value(std::move(v)) {}
    ExprPtr target;  // Ident, Member or Index
    ExprPtr value;
};

struct IncDecStmt : Stmt {
    IncDecStmt(SourceLoc l, ExprPtr t, int d) : Stmt(StmtKind::IncDec, l), target(std::move(t)), delta(d) {}
    ExprPtr target;
    int delta;  // +1 or -1
};

struct CommandStmt : Stmt {
    CommandStmt(SourceLoc l, std::string n) : Stmt(StmtKind::Command, l), name(std::move(n)) {}
    std::string name;
    Template args;
};

struct PrintStmt : Stmt {
    explicit PrintStmt(SourceLoc l) : Stmt(StmtKind::Print, l) {}
    Template text;  // everything after '>'
};

struct ExprStmt : Stmt {
    ExprStmt(SourceLoc l, ExprPtr e) : Stmt(StmtKind::ExprStmt, l), expr(std::move(e)) {}
    ExprPtr expr;  // always a Call
};

struct Script {
    Block body;
    mutable std::shared_ptr<const Code> code;  // made the first time it runs
};

// Compact S-expression form, one top-level statement per line. Used by the
// tests and by `stonec --ast`.
std::string dump(const Script& script);
std::string dump(const Expr& expr);

} // namespace stone
