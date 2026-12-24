#pragma once
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "stone/runtime.hpp"

namespace stone {

// The StoneScript console, one line at a time, for any host: the terminal
// (`mindstone` without a file) and the Android IDE. Blocks (?, func, for)
// end with an empty line; other statements continue while a bracket or an
// ascii block is open, or the line ends with an operator. A lone expression
// shows its value.
class Repl {
public:
    struct Result {
        std::string output;   // what to show, with ANSI colors
        std::string command;  // for the host: ".run", ".clear" or ".quit"; "" otherwise
        std::string arg;      // the command's argument
    };

    explicit Repl(Runtime::Options options);

    // One line typed by the user.
    Result feed(const std::string& line);
    // Runs what is pending (an unfinished block at the end of the input).
    Result finish();

    bool continuing() const { return !pending_.empty(); }
    const char* prompt() const { return continuing() ? "… " : "» "; }
    // The configuration scripts set with config.*, for .run.
    const RuntimeConfig& config() { return rt_->config(); }
    const Runtime::Options& options() const { return options_; }

    static const char* help();

private:
    Runtime::Options options_;
    std::ostringstream out_;
    std::unique_ptr<Runtime> rt_;
    std::vector<std::string> pending_;
    bool block_mode_ = false, in_ascii_ = false;
    std::vector<ExprPtr> keep_;  // parsed expressions stay alive: values may point into them

    void reset();
    void execute(const std::string& text, const std::string& label);
    bool dot_command(const std::string& cmd, Result& r);
    bool needs_more();
    Result take(Result r = {});
};

} // namespace stone
