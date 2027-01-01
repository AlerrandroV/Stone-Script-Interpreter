#pragma once
#include <cstddef>
#include <ctime>
#include <string>
#include <vector>

#include "stone/value.hpp"

namespace stone {

class Interpreter;

// Registers the standard library globals: Type, int, math, string, color,
// storage and file.
void register_stdlib(Interpreter& in);

void register_file(Interpreter& in);  // src/file_library.cpp

std::tm local_time(std::time_t t);

// "pasta/nome.txt": relative, without "..", as file.Read and build --add take.
bool is_script_relative_path(const std::string& path);

// Where the game keeps the files it makes, by kind ("audio", "downloads");
// "" if it has no folder for its data.
std::string data_folder(const Interpreter& in, const char* kind);
bool is_data_name(const std::string& name);  // a plain file name, for that folder
// Writes aside and then replaces: a failure keeps the old file.
bool write_data_file(const std::string& folder, const std::string& name, const std::string& bytes);

// Argument helpers shared with the hosts.
void check_arity(Interpreter& in, const std::vector<Value>& args, std::size_t min, std::size_t max,
                 const char* name, SourceLoc loc);
double arg_number(Interpreter& in, const Value& v, const char* name, SourceLoc loc);
std::int32_t arg_int(Interpreter& in, const Value& v, const char* name, SourceLoc loc);
// An array, or an empty Lua table.
const ArrayObject& arg_array(Interpreter& in, const Value& value, const char* name, SourceLoc loc);
std::string arg_text(Interpreter& in, const Value& v);

// Keeps integers as integers when every input was an integer.
Value number_like(double d, bool keep_int);
bool all_int(Interpreter& in, const std::vector<Value>& args);

// The functions of `math` that the game does not have (SPEC 14.2).
void add_advanced_math(HostObject& math);
// The biggest or smallest number of an array.
Value extreme_of(Interpreter& in, const Value& list, bool biggest, const char* name, SourceLoc loc);

} // namespace stone
