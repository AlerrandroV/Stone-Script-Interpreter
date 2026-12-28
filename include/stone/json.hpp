#pragma once
#include <string>

#include "stone/value.hpp"

namespace stone {

class Interpreter;

// The `json` global (SPEC 14.5).
void register_json(Interpreter& in);

// The value of a JSON text. With an error, `error` says the place and the reason.
Value json_parse(const std::string& text, std::string& error);

// A value as JSON, on one line. False, with `error`, for what JSON cannot hold.
bool json_text(Interpreter& in, const Value& value, std::string& out, std::string& error);

} // namespace stone
