// Terminal I/O on Linux, macOS and other POSIX systems.
#ifndef _WIN32
#include "stone/terminal.hpp"

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#include <atomic>
#include <cerrno>
#include <cstdlib>
#include <cstring>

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

} // namespace

struct Terminal::Saved {
    termios tio;
};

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

} // namespace stone

#endif // _WIN32
