#include "stone/terminal.hpp"

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstdio>
#include <optional>
#include <cstdlib>
#include <cstring>

#include "stone/value.hpp"

namespace stone {

namespace {

std::atomic<bool> g_resized{false};
termios g_original{};
bool g_have_original = false;

void on_winch(int) { g_resized = true; }

// Last-resort restore if the program exits without closing the terminal.
void restore_at_exit() {
    if (!g_have_original) return;
    const char* seq = "\x1b[?1003l\x1b[?1006l\x1b[<u\x1b[0m\x1b[?25h\x1b[?1049l";
    ssize_t ignored = ::write(STDOUT_FILENO, seq, std::strlen(seq));
    (void)ignored;
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &g_original);
    g_have_original = false;
}

// Parses "a:b:c" into numbers; missing parts become `def`.
std::vector<int> sub_params(const std::string& s, int def) {
    std::vector<int> out;
    std::size_t start = 0;
    while (true) {
        std::size_t colon = s.find(':', start);
        std::string part = s.substr(start, colon == std::string::npos ? std::string::npos : colon - start);
        out.push_back(part.empty() ? def : std::atoi(part.c_str()));
        if (colon == std::string::npos) break;
        start = colon + 1;
    }
    return out;
}

} // namespace

struct Terminal::Saved {
    termios tio;
};

Terminal::~Terminal() { close(); }

bool Terminal::open() {
    if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) return false;
    saved_ = new Saved;
    if (tcgetattr(STDIN_FILENO, &saved_->tio) != 0) return false;
    g_original = saved_->tio;
    g_have_original = true;
    static bool registered = false;
    if (!registered) {
        std::atexit(restore_at_exit);
        registered = true;
    }

    termios raw = saved_->tio;
    raw.c_iflag &= ~static_cast<tcflag_t>(BRKINT | ICRNL | INPCK | ISTRIP | IXON);
    raw.c_oflag &= ~static_cast<tcflag_t>(OPOST);
    raw.c_cflag |= CS8;
    raw.c_lflag &= ~static_cast<tcflag_t>(ECHO | ICANON | IEXTEN | ISIG);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);
    saved_flags_ = fcntl(STDIN_FILENO, F_GETFL);
    fcntl(STDIN_FILENO, F_SETFL, saved_flags_ | O_NONBLOCK);

    struct sigaction sa {};
    sa.sa_handler = on_winch;
    sigaction(SIGWINCH, &sa, nullptr);

    const char* ct = std::getenv("COLORTERM");
    truecolor_ = ct && (std::strstr(ct, "truecolor") || std::strstr(ct, "24bit"));
    // Alternate screen, hide cursor, clear, kitty keyboard flags 1|2
    // (disambiguate + report press/repeat/release), and mouse reports for
    // every motion in the SGR format (1003 + 1006).
    write("\x1b[?1049h\x1b[?25l\x1b[2J\x1b[>3u\x1b[?1003h\x1b[?1006h");
    open_ = true;
    return true;
}

void Terminal::close() {
    if (open_) {
        write("\x1b[?1003l\x1b[?1006l\x1b[<u\x1b[0m\x1b[?25h\x1b[?1049l");
        fcntl(STDIN_FILENO, F_SETFL, saved_flags_);
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &saved_->tio);
        g_have_original = false;
        open_ = false;
    }
    delete saved_;
    saved_ = nullptr;
}

void Terminal::size(int& cols, int& rows) const {
    winsize ws{};
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) {
        cols = ws.ws_col;
        rows = ws.ws_row;
    } else {
        cols = 80;
        rows = 24;
    }
}

bool Terminal::take_resized() { return g_resized.exchange(false); }

void Terminal::write(const std::string& data) {
    std::size_t done = 0;
    while (done < data.size()) {
        ssize_t n = ::write(STDOUT_FILENO, data.data() + done, data.size() - done);
        if (n < 0) {
            if (errno == EINTR || errno == EAGAIN) continue;
            return;
        }
        done += static_cast<std::size_t>(n);
    }
}

void Terminal::set_title(const std::string& title) { write("\x1b]0;" + title + "\x07"); }

std::vector<KeyEvent> Terminal::poll() {
    char buf[256];
    for (;;) {
        ssize_t n = ::read(STDIN_FILENO, buf, sizeof buf);
        if (n <= 0) break;
        pending_.append(buf, static_cast<std::size_t>(n));
    }
    // A lone ESC may be the start of a sequence still in flight: wait briefly.
    if (pending_ == "\x1b") {
        pollfd p{STDIN_FILENO, POLLIN, 0};
        if (::poll(&p, 1, 25) > 0) {
            ssize_t n = ::read(STDIN_FILENO, buf, sizeof buf);
            if (n > 0) pending_.append(buf, static_cast<std::size_t>(n));
        }
    }
    std::vector<KeyEvent> out;
    parse(out);
    return out;
}

std::vector<MouseEvent> Terminal::take_mouse() {
    std::vector<MouseEvent> out;
    out.swap(mouse_);
    return out;
}

void Terminal::parse(std::vector<KeyEvent>& out) {
    std::size_t i = 0;
    auto emit = [&](int key, KeyEvent::Type type = KeyEvent::Press) { out.push_back(KeyEvent{type, key}); };
    while (i < pending_.size()) {
        auto b = static_cast<unsigned char>(pending_[i]);
        if (b == 0x1b) {
            if (i + 1 >= pending_.size()) {
                emit(kKeyEscape);
                ++i;
                continue;
            }
            char next = pending_[i + 1];
            if (next == '[') {
                // CSI: parameters, intermediates, final byte.
                std::size_t j = i + 2;
                while (j < pending_.size() && static_cast<unsigned char>(pending_[j]) >= 0x20 &&
                       static_cast<unsigned char>(pending_[j]) <= 0x3F) {
                    ++j;
                }
                if (j >= pending_.size()) break;  // incomplete: wait for the rest
                char fin = pending_[j];
                std::string params = pending_.substr(i + 2, j - i - 2);
                i = j + 1;
                // SGR mouse: ESC [ < button ; x ; y (M press/motion, m release).
                if (!params.empty() && params[0] == '<' && (fin == 'M' || fin == 'm')) {
                    int code = 0, mx = 0, my = 0;
                    if (std::sscanf(params.c_str() + 1, "%d;%d;%d", &code, &mx, &my) == 3) {
                        MouseEvent ev;
                        ev.x = mx - 1;
                        ev.y = my - 1;
                        ev.button = code & 3;
                        if (code & 64) {
                            ev.type = MouseEvent::Wheel;
                            ev.wheel = (code & 1) ? -1 : 1;
                        } else if (fin == 'm') {
                            ev.type = MouseEvent::Release;
                        } else if (code & 32) {
                            ev.type = MouseEvent::Move;
                        } else {
                            ev.type = MouseEvent::Press;
                        }
                        mouse_.push_back(ev);
                    }
                    continue;
                }
                if (!params.empty() && (params[0] == '?' || params[0] == '>' || params[0] == '<')) continue;
                // Split "a;b;c" and read the kitty event type from "mods:event".
                std::vector<std::string> fields;
                std::size_t s = 0;
                while (true) {
                    std::size_t semi = params.find(';', s);
                    fields.push_back(params.substr(s, semi == std::string::npos ? std::string::npos : semi - s));
                    if (semi == std::string::npos) break;
                    s = semi + 1;
                }
                int mods = 1, event = 1;
                if (fields.size() > 1) {
                    auto m = sub_params(fields[1], 1);
                    mods = m[0];
                    if (m.size() > 1) event = m[1];
                }
                KeyEvent::Type type = event == 3 ? KeyEvent::Release : event == 2 ? KeyEvent::Repeat : KeyEvent::Press;
                int key = 0;
                switch (fin) {
                    case 'A': key = kKeyUp; break;
                    case 'B': key = kKeyDown; break;
                    case 'C': key = kKeyRight; break;
                    case 'D': key = kKeyLeft; break;
                    case 'u': {
                        int code = sub_params(fields[0], 0)[0];
                        const bool ctrl = ((mods - 1) & 4) != 0;
                        if (ctrl && (code == 'c' || code == 'C')) key = kKeyCtrlC;
                        else if (code >= 'A' && code <= 'Z') key = code - 'A' + 'a';
                        else key = code;
                        break;
                    }
                    default: break;  // Home, End, F-keys...: ignored
                }
                if (key) emit(key, type);
                continue;
            }
            if (next == 'O' && i + 2 < pending_.size()) {
                char fin = pending_[i + 2];
                i += 3;
                if (fin == 'A') emit(kKeyUp);
                else if (fin == 'B') emit(kKeyDown);
                else if (fin == 'C') emit(kKeyRight);
                else if (fin == 'D') emit(kKeyLeft);
                continue;
            }
            emit(kKeyEscape);
            ++i;
            continue;
        }
        if (b == 3) {
            emit(kKeyCtrlC);
            ++i;
            continue;
        }
        if (b == '\r' || b == '\n') {
            emit(kKeyEnter);
            ++i;
            continue;
        }
        if (b == '\t') {
            emit(9);
            ++i;
            continue;
        }
        if (b == 0x7f || b == 8) {
            emit(127);
            ++i;
            continue;
        }
        if (b < 0x20) {
            ++i;
            continue;
        }
        // One UTF-8 character.
        std::size_t len = b < 0x80 ? 1 : (b >> 5) == 0x6 ? 2 : (b >> 4) == 0xE ? 3 : 4;
        if (i + len > pending_.size()) break;
        std::u32string cp = utf8_decode(pending_.substr(i, len));
        i += len;
        if (cp.empty()) continue;
        int key = static_cast<int>(cp[0]);
        if (key >= 'A' && key <= 'Z') key = key - 'A' + 'a';
        emit(key);
    }
    pending_.erase(0, i);
}

// ------------------------------------------------------------------ Renderer

namespace {

int to_256(Rgb c) {
    auto level = [](int v) { return v < 48 ? 0 : v < 115 ? 1 : (v - 35) / 40; };
    return 16 + 36 * level(c.r) + 6 * level(c.g) + level(c.b);
}

std::string sgr_fg(Rgb c, bool truecolor) {
    if (truecolor) return "\x1b[38;2;" + std::to_string(c.r) + ";" + std::to_string(c.g) + ";" + std::to_string(c.b) + "m";
    return "\x1b[38;5;" + std::to_string(to_256(c)) + "m";
}

std::string sgr_bg(Rgb c, bool truecolor) {
    if (truecolor) return "\x1b[48;2;" + std::to_string(c.r) + ";" + std::to_string(c.g) + ";" + std::to_string(c.b) + "m";
    return "\x1b[48;5;" + std::to_string(to_256(c)) + "m";
}

std::string move(int col, int row) { return "\x1b[" + std::to_string(row + 1) + ";" + std::to_string(col + 1) + "H"; }

} // namespace

std::string Renderer::render(const Screen& screen, const Layout& layout, const std::string& status, bool truecolor) {
    const int w = screen.width(), h = screen.height();
    const bool border = layout.border && layout.cols >= w + 2 && layout.rows >= h + 3;
    const int b = border ? 1 : 0;
    const int ox = std::max(0, (layout.cols - (w + 2 * b)) / 2);
    const int oy = std::max(0, (layout.rows - (h + 2 * b + 1)) / 2);
    origin_x_ = ox + b;
    origin_y_ = oy + b;

    const bool same_layout = valid_ && last_.width() == w && last_.height() == h && last_layout_.cols == layout.cols &&
                             last_layout_.rows == layout.rows && last_layout_.border == layout.border &&
                             last_layout_.background == layout.background;
    std::string out;
    std::optional<Rgb> bg_default = parse_rgb(layout.background);
    if (!same_layout) {
        out += "\x1b[0m\x1b[2J";
        if (border) {
            out += "\x1b[38;2;90;90;90m";
            if (!truecolor) out += "\x1b[38;5;240m";
            std::string horiz;
            for (int x = 0; x < w; ++x) horiz += "─";
            out += move(ox, oy) + "┌" + horiz + "┐";
            for (int y = 0; y < h; ++y) out += move(ox, oy + 1 + y) + "│" + move(ox + w + 1, oy + 1 + y) + "│";
            out += move(ox, oy + h + 1) + "└" + horiz + "┘";
        }
    }

    bool have_fg = false, have_bg = false;
    Rgb cur_fg{}, cur_bg{};
    bool cur_bg_default = true;
    int cursor_x = -1, cursor_y = -1;
    for (int y = 0; y < h; ++y) {
        const int row = oy + b + y;
        if (row >= layout.rows) break;
        for (int x = 0; x < w; ++x) {
            const int col = ox + b + x;
            if (col >= layout.cols) break;
            const Cell& c = screen.at(x, y);
            if (same_layout && last_.at(x, y) == c) continue;
            if (cursor_x != col || cursor_y != row) out += move(col, row);
            if (!have_fg || c.fg != cur_fg) {
                out += sgr_fg(c.fg, truecolor);
                cur_fg = c.fg;
                have_fg = true;
            }
            const bool use_default = !c.has_bg && !bg_default;
            const Rgb bg = c.has_bg ? c.bg : bg_default.value_or(Rgb{0, 0, 0});
            if (!have_bg || use_default != cur_bg_default || (!use_default && bg != cur_bg)) {
                out += use_default ? std::string("\x1b[49m") : sgr_bg(bg, truecolor);
                cur_bg = bg;
                cur_bg_default = use_default;
                have_bg = true;
            }
            std::string glyph;
            utf8_append(glyph, c.ch < 0x20 ? U' ' : c.ch);
            out += glyph;
            cursor_x = col + 1;
            cursor_y = row;
        }
    }

    const int status_row = oy + h + 2 * b;
    if ((!same_layout || status != last_status_) && status_row < layout.rows) {
        out += "\x1b[0m" + move(0, status_row) + "\x1b[2K";
        std::u32string s = utf8_decode(status);
        if (static_cast<int>(s.size()) > layout.cols) s.resize(static_cast<std::size_t>(layout.cols));
        std::string text;
        for (char32_t ch : s) utf8_append(text, ch);
        const int col = std::max(0, (layout.cols - static_cast<int>(s.size())) / 2);
        out += move(col, status_row) + "\x1b[38;5;245m" + text;
    }
    out += "\x1b[0m";

    last_ = screen;
    last_layout_ = layout;
    last_status_ = status;
    valid_ = true;
    return out;
}

} // namespace stone
