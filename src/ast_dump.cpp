#include <iomanip>
#include <sstream>

#include "stone/ast.hpp"

namespace stone {

namespace {

void quote(std::ostream& os, const std::string& s) {
    os << '"';
    for (char c : s) {
        switch (c) {
            case '"':  os << "\\\""; break;
            case '\\': os << "\\\\"; break;
            case '\n': os << "\\n"; break;
            default:   os << c;
        }
    }
    os << '"';
}

const char* op_name(BinaryOp op) {
    switch (op) {
        case BinaryOp::Add: return "+";
        case BinaryOp::Sub: return "-";
        case BinaryOp::Mul: return "*";
        case BinaryOp::Div: return "/";
        case BinaryOp::Mod: return "%";
        case BinaryOp::Eq:  return "=";
        case BinaryOp::Ne:  return "!";
        case BinaryOp::Lt:  return "<";
        case BinaryOp::Gt:  return ">";
        case BinaryOp::Le:  return "<=";
        case BinaryOp::Ge:  return ">=";
        case BinaryOp::And: return "&";
        case BinaryOp::Or:  return "|";
    }
    return "?";
}

void expr(std::ostream& os, const Expr& e);

void template_parts(std::ostream& os, const Template& t) {
    for (const auto& p : t.parts) {
        os << ' ';
        if (p.expr) {
            os << '@';
            expr(os, *p.expr);
        } else {
            quote(os, p.literal);
        }
    }
}

void expr(std::ostream& os, const Expr& e) {
    switch (e.kind) {
        case ExprKind::Int:
            os << static_cast<const IntLit&>(e).value;
            break;
        case ExprKind::Float: {
            std::ostringstream tmp;
            tmp << std::setprecision(15) << static_cast<const FloatLit&>(e).value;
            std::string s = tmp.str();
            if (s.find_first_of(".en") == std::string::npos) s += ".0";
            os << s;
            break;
        }
        case ExprKind::String:
            quote(os, static_cast<const StringLit&>(e).value);
            break;
        case ExprKind::Bool:
            os << (static_cast<const BoolLit&>(e).value ? "true" : "false");
            break;
        case ExprKind::Null:
            os << "null";
            break;
        case ExprKind::Ident:
            os << static_cast<const Ident&>(e).name;
            break;
        case ExprKind::This:
            os << "this";
            break;
        case ExprKind::Array: {
            os << '[';
            bool first = true;
            for (const auto& el : static_cast<const ArrayLit&>(e).elements) {
                if (!first) os << ' ';
                first = false;
                expr(os, *el);
            }
            os << ']';
            break;
        }
        case ExprKind::Unary: {
            const auto& u = static_cast<const Unary&>(e);
            os << '(' << (u.op == UnaryOp::Neg ? "neg " : "not ");
            expr(os, *u.operand);
            os << ')';
            break;
        }
        case ExprKind::Binary: {
            const auto& b = static_cast<const Binary&>(e);
            os << '(' << op_name(b.op) << ' ';
            expr(os, *b.lhs);
            os << ' ';
            expr(os, *b.rhs);
            os << ')';
            break;
        }
        case ExprKind::Member: {
            const auto& m = static_cast<const Member&>(e);
            os << "(. ";
            expr(os, *m.object);
            os << ' ' << m.name << ')';
            break;
        }
        case ExprKind::Index: {
            const auto& ix = static_cast<const Index&>(e);
            os << "(idx ";
            expr(os, *ix.object);
            os << ' ';
            expr(os, *ix.index);
            os << ')';
            break;
        }
        case ExprKind::Call: {
            const auto& c = static_cast<const Call&>(e);
            os << "(call ";
            expr(os, *c.callee);
            for (const auto& a : c.args) {
                os << ' ';
                expr(os, *a);
            }
            os << ')';
            break;
        }
        case ExprKind::New:
            os << "(new " << static_cast<const NewExpr&>(e).path << ')';
            break;
        case ExprKind::Import:
            os << "(import " << static_cast<const ImportExpr&>(e).path << ')';
            break;
    }
}

void stmt(std::ostream& os, const Stmt& s);

void block(std::ostream& os, const Block& b) {
    for (const auto& s : b) {
        os << ' ';
        stmt(os, *s);
    }
}

void stmt(std::ostream& os, const Stmt& s) {
    switch (s.kind) {
        case StmtKind::If: {
            const auto& n = static_cast<const IfStmt&>(s);
            os << "(if";
            for (const auto& br : n.branches) {
                os << " (? ";
                if (br.cond) expr(os, *br.cond);
                block(os, br.body);
                os << ')';
            }
            if (n.has_else) {
                os << " (else";
                block(os, n.else_body);
                os << ')';
            }
            os << ')';
            break;
        }
        case StmtKind::Var: {
            const auto& n = static_cast<const VarDecl&>(s);
            os << "(var " << n.name;
            if (n.init) {
                os << ' ';
                expr(os, *n.init);
            }
            os << ')';
            break;
        }
        case StmtKind::Func: {
            const auto& n = static_cast<const FuncDecl&>(s);
            os << "(func " << n.name << " (";
            for (std::size_t i = 0; i < n.params.size(); ++i) os << (i ? " " : "") << n.params[i];
            os << ')';
            block(os, n.body);
            os << ')';
            break;
        }
        case StmtKind::ForRange: {
            const auto& n = static_cast<const ForRange&>(s);
            os << "(for " << n.var << ' ';
            expr(os, *n.from);
            os << ' ';
            expr(os, *n.to);
            block(os, n.body);
            os << ')';
            break;
        }
        case StmtKind::ForEach: {
            const auto& n = static_cast<const ForEach&>(s);
            os << "(foreach " << n.var << ' ';
            expr(os, *n.iterable);
            block(os, n.body);
            os << ')';
            break;
        }
        case StmtKind::Return: {
            const auto& n = static_cast<const ReturnStmt&>(s);
            os << "(return";
            if (n.value) {
                os << ' ';
                expr(os, *n.value);
            }
            os << ')';
            break;
        }
        case StmtKind::Break:
            os << "(break)";
            break;
        case StmtKind::Continue:
            os << "(continue)";
            break;
        case StmtKind::Import:
            os << "(import " << static_cast<const ImportStmt&>(s).path << ')';
            break;
        case StmtKind::Assign: {
            const auto& n = static_cast<const AssignStmt&>(s);
            os << "(set ";
            expr(os, *n.target);
            os << ' ';
            expr(os, *n.value);
            os << ')';
            break;
        }
        case StmtKind::IncDec: {
            const auto& n = static_cast<const IncDecStmt&>(s);
            os << (n.delta > 0 ? "(inc " : "(dec ");
            expr(os, *n.target);
            os << ')';
            break;
        }
        case StmtKind::Command: {
            const auto& n = static_cast<const CommandStmt&>(s);
            os << "(cmd " << n.name;
            template_parts(os, n.args);
            os << ')';
            break;
        }
        case StmtKind::Print: {
            os << "(print";
            template_parts(os, static_cast<const PrintStmt&>(s).text);
            os << ')';
            break;
        }
        case StmtKind::ExprStmt:
            expr(os, *static_cast<const ExprStmt&>(s).expr);
            break;
    }
}

} // namespace

std::string dump(const Script& script) {
    std::ostringstream os;
    bool first = true;
    for (const auto& s : script.body) {
        if (!first) os << '\n';
        first = false;
        stmt(os, *s);
    }
    return os.str();
}

std::string dump(const Expr& e) {
    std::ostringstream os;
    expr(os, e);
    return os.str();
}

} // namespace stone
