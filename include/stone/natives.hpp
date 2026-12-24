#pragma once
#include <cstddef>
#include <string>
#include <vector>

#include "stone/value.hpp"

namespace stone {

class Interpreter;

// Registers the standard library globals: Type, int, math, string, color,
// storage and file.
void register_stdlib(Interpreter& in);

// "pasta/nome.txt": relative, without "..", as file.Read and build --add take.
bool is_script_relative_path(const std::string& path);

// Argument helpers shared with the hosts.
void check_arity(Interpreter& in, const std::vector<Value>& args, std::size_t min, std::size_t max,
                 const char* name, SourceLoc loc);
double arg_number(Interpreter& in, const Value& v, const char* name, SourceLoc loc);
std::int32_t arg_int(Interpreter& in, const Value& v, const char* name, SourceLoc loc);
std::string arg_text(Interpreter& in, const Value& v);

} // namespace stone
