#pragma once
#include <ostream>
#include <string>
#include <vector>

namespace stone {

struct SourceLoc {
    int line = 0;
    int col = 0;
};

struct Diagnostic {
    SourceLoc loc;
    std::string message;
};

// Collects errors so that one run can report several problems at once.
class Diagnostics {
public:
    explicit Diagnostics(std::string file = "<input>") : file_(std::move(file)) {}

    void error(SourceLoc loc, std::string message) {
        items_.push_back(Diagnostic{loc, std::move(message)});
    }
    bool has_errors() const { return !items_.empty(); }
    const std::vector<Diagnostic>& items() const { return items_; }
    const std::string& file() const { return file_; }

    // Prints "file:line:col: error: message", one per line.
    void print(std::ostream& os) const;

private:
    std::string file_;
    std::vector<Diagnostic> items_;
};

} // namespace stone
