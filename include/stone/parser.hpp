#pragma once
#include <string_view>

#include "stone/ast.hpp"
#include "stone/diagnostic.hpp"
#include "stone/source.hpp"

namespace stone {

// Builds the AST for a whole file. Errors go to `diags`; the parser recovers
// line by line so that several errors can be reported in one pass. When
// `diags` has errors the returned script is incomplete and must not be run.
Script parse(const SourceFile& source, Diagnostics& diags);

// split_lines + parse.
Script parse_source(std::string_view text, Diagnostics& diags);

// Parses one expression on its own (the console uses it to echo values).
// Returns null and reports to `diags` if the text is not one expression.
ExprPtr parse_expression(std::string_view text, Diagnostics& diags);

} // namespace stone
