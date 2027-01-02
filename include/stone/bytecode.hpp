#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "stone/ast.hpp"
#include "stone/value.hpp"

namespace stone {

struct Module;

// What the interpreter runs. An operand (x, y, z) is a register when it is 0 or
// more, and the constant ~x when it is negative. Registers hold, in order, the
// parameters, the variables and the temporaries of the running code.
//
// "sym" is the number of a name in its module: a variable of the script, or
// else a function, a global, or its own text (SPEC 2.7).
enum class Op : std::uint8_t {
    Move,        // a = x; z: settle it (see Interpreter::settle)
    Get,         // a = name of sym x; z: settle it
    GetLocal,    // a = y, or the name of sym x while y has no value yet; z: settle it, or kFunction
    Set,         // name of sym x = y; a: settle it
    SetLocal,    // z = y, or the name of sym x = y while z has no value yet; a: settle it
    Declare,     // variable of sym x = y, the `var` number z; a: settle it
    SkipVar,     // jump to y if the `var` number x already ran
    Inc,         // a = x + y, y being 1 or -1
    IncName,     // name of sym x += y
    Add, Sub, Mul, Div, Mod,      // a = x op y; z: x is a temporary nobody else reads
    Eq, Ne, Lt, Gt, Le, Ge,       // a = x op y
    JumpEq, JumpNe, JumpLt, JumpGt, JumpLe, JumpGe,  // jump to z if (x op y) is a
    JumpIf,      // jump to z if x is true (a = 1) or false (a = 0)
    Jump,        // to z
    Not, Neg, Bool,  // a = op x
    Array,       // a = []
    Append,      // array x gets y; a: settle it
    This,        // a = this
    Member,      // a = x.name y
    SetMember,   // x.name y = z; a: settle it
    SetThis,     // this.(sym x) = y; a: settle it
    NeedArray,   // x, or the name of sym x if a = 1, has to be an array
    Index,       // a = x[y]
    IndexName,   // a = (name of sym x)[y]
    SetIndex,    // x[y] = z; a: settle it
    SetIndexName,  // (name of sym x)[y] = z; a: settle it
    Function,    // a = the function of sym x
    CallName,    // a = (name of sym x)(z arguments from y)
    Call,        // a = x(...), with the arguments before it: see Site
    CallMethod,  // a = object.name(...): site x
    New, Import,  // a = new or import name x
    Range,       // registers a, a + 1, a + 2 = the variable, first and last of a loop x..y
    RangeNext,   // next value of the loop in a: jump to z unless it is over
    Each,        // registers a + 1, a + 2 = the array x and where it is
    EachNext,    // a = its next item, or jump to z
    Text,        // a = its text, if it is an object
    Print,       // `>` with the template x
    Command,     // command name y with the template x
    Return,      // x; a: settle it
    End,
};

// It is to be called: a name that is nothing is an error, not its own text.
constexpr std::int32_t kFunction = 2;

struct Ins {
    Op op;
    std::uint16_t a;
    std::int32_t x, y, z;
};

// A call, with its arguments in `count` registers from `first`.
struct Site {
    int object;  // operand, or -1 and the name below
    bool by_name;
    int sym;
    std::string method;
    int first, count;
    // The method found last time, and the HostObject::id it is of.
    std::uint32_t host = 0;
    const NativeFn* fn = nullptr;
};

struct TextPart {
    const std::string* literal;  // null: the operand
    int operand;
};

struct Code {
    std::vector<Ins> ins;
    std::vector<SourceLoc> locs;  // of each instruction
    std::vector<Value> consts;
    std::vector<std::string> names;
    mutable std::vector<Site> sites;
    std::vector<std::vector<TextPart>> texts;
    // For the message of a failed operation: the expression it came from.
    std::unordered_map<std::size_t, const Binary*> operations;
    int params = 0;
    int locals = 0;     // registers that start with no value: parameters and variables
    int registers = 0;  // all of them
};

// The code of a whole script, of a function, or of one expression (whose value
// it returns). The tree must outlive it.
std::shared_ptr<const Code> compile(Module& module, const Script& script);
std::shared_ptr<const Code> compile(Module& module, const FuncDecl& function);
std::shared_ptr<const Code> compile(Module& module, const Expr& expr);

} // namespace stone
