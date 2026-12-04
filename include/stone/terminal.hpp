#pragma once
#include <string>
#include <vector>

#include "stone/screen.hpp"

namespace stone {

// Key codes: Unicode code points for printable keys (letters lower-cased),
// plus these special values.
enum : int {
    kKeyEnter = 13,
    kKeyEscape = 27,
    kKeyUp = 0x110001,
    kKeyDown,
    kKeyLeft,
    kKeyRight,
    kKeyCtrlC,
};

struct KeyEvent {
    enum Type { Press, Repeat, Release } type = Press;
    int key = 0;
};

// A mouse report (xterm SGR protocol). x and y are terminal cells from 0.
struct MouseEvent {
    enum Type { Move, Press, Release, Wheel } type = Move;
    int button = 0;  // 0 left, 1 middle, 2 right
    int x = 0, y = 0;
    int wheel = 0;   // +1 rolled up, -1 rolled down
};

// Raw-mode terminal: alternate screen, hidden cursor, non-blocking input.
// Asks for the kitty keyboard protocol, which reports key releases; on other
// terminals releases are guessed from key repeat timing (see Keys).
class Terminal {
public:
    Terminal() = default;
    ~Terminal();
    Terminal(const Terminal&) = delete;
    Terminal& operator=(const Terminal&) = delete;

    // Returns false if stdin/stdout is not a terminal.
    bool open();
    void close();

    void size(int& cols, int& rows) const;
    bool take_resized();  // true once after each SIGWINCH
    std::vector<KeyEvent> poll();
    std::vector<MouseEvent> take_mouse();  // reports parsed by the last poll()
    void write(const std::string& data);
    void set_title(const std::string& title);
    bool truecolor() const { return truecolor_; }

private:
    bool open_ = false;
    bool truecolor_ = true;
    std::string pending_;
    std::vector<MouseEvent> mouse_;
    int saved_flags_ = 0;
    struct Saved;
    Saved* saved_ = nullptr;

    void parse(std::vector<KeyEvent>& out);
};

// Turns the composed screen into terminal output, sending only the cells
// that changed since the last frame.
class Renderer {
public:
    struct Layout {
        int cols = 0, rows = 0;
        bool border = true;
        std::string background;  // "" = terminal default
    };

    std::string render(const Screen& screen, const Layout& layout, const std::string& status, bool truecolor);
    void invalidate() { valid_ = false; }
    // Terminal cell (from 0) of the screen's top-left corner, as last drawn.
    int origin_x() const { return origin_x_; }
    int origin_y() const { return origin_y_; }

private:
    bool valid_ = false;
    Screen last_;
    Layout last_layout_;
    std::string last_status_;
    int origin_x_ = 0, origin_y_ = 0;
};

} // namespace stone
