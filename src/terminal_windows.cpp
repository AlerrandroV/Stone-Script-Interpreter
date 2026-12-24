// Terminal I/O on Windows (Windows Terminal and the classic console).
//
// Output uses the same escape sequences as on other systems, through the
// console's virtual terminal mode. Input is read as console events instead:
// they report every key press and release exactly, and mouse clicks, motion
// and the wheel, so nothing has to be guessed from key repeat timing.
#ifdef _WIN32
#include "stone/terminal.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <unordered_map>

#include "stone/value.hpp"

#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#ifndef DISABLE_NEWLINE_AUTO_RETURN
#define DISABLE_NEWLINE_AUTO_RETURN 0x0008
#endif

namespace stone {

namespace {

constexpr const char* kResetSequence = "\x1b[0m\x1b[?25h\x1b[?1049l";

struct Original {
    HANDLE in = INVALID_HANDLE_VALUE, out = INVALID_HANDLE_VALUE;
    DWORD in_mode = 0, out_mode = 0;
    UINT out_cp = 0, in_cp = 0;
    bool active = false;
};
Original g_original;
std::atomic<bool> g_resized{false};

void restore_console() {
    if (!g_original.active) return;
    DWORD written = 0;
    WriteFile(g_original.out, kResetSequence, static_cast<DWORD>(std::strlen(kResetSequence)), &written, nullptr);
    SetConsoleMode(g_original.in, g_original.in_mode);
    SetConsoleMode(g_original.out, g_original.out_mode);
    SetConsoleOutputCP(g_original.out_cp);
    SetConsoleCP(g_original.in_cp);
    g_original.active = false;
}

// Closing the window or logging off: put the console back first.
BOOL WINAPI on_console_event(DWORD) {
    restore_console();
    return FALSE;
}

// A key's code as Terminal reports it (see terminal.hpp), or 0.
int key_code(const KEY_EVENT_RECORD& k) {
    const bool ctrl = (k.dwControlKeyState & (LEFT_CTRL_PRESSED | RIGHT_CTRL_PRESSED)) != 0;
    const bool alt = (k.dwControlKeyState & (LEFT_ALT_PRESSED | RIGHT_ALT_PRESSED)) != 0;
    switch (k.wVirtualKeyCode) {
        case VK_UP: return kKeyUp;
        case VK_DOWN: return kKeyDown;
        case VK_LEFT: return kKeyLeft;
        case VK_RIGHT: return kKeyRight;
        case VK_RETURN: return kKeyEnter;
        case VK_ESCAPE: return kKeyEscape;
        case VK_TAB: return 9;
        case VK_BACK: return 127;
        case VK_SPACE: return ' ';
        default: break;
    }
    const WORD vk = k.wVirtualKeyCode;
    if (ctrl && !alt && vk == 'C') return kKeyCtrlC;
    // Letters and digits by key, so Shift and Caps Lock do not change the
    // name and the release matches the press.
    if (vk >= 'A' && vk <= 'Z') return vk - 'A' + 'a';
    if (vk >= '0' && vk <= '9' && !(k.dwControlKeyState & SHIFT_PRESSED)) return vk;
    const wchar_t ch = k.uChar.UnicodeChar;
    if (ch >= 0x20 && (ch < 0xD800 || ch > 0xDFFF)) {
        int c = static_cast<int>(ch);
        if (c >= 'A' && c <= 'Z') c = c - 'A' + 'a';
        return c;
    }
    return 0;
}

} // namespace

struct Terminal::Saved {
    std::unordered_map<WORD, int> down;  // virtual key -> code sent on press
    DWORD buttons = 0;                   // mouse buttons held
};

bool Terminal::open() {
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD in_mode = 0, out_mode = 0;
    if (!GetConsoleMode(in, &in_mode) || !GetConsoleMode(out, &out_mode)) return false;  // not a console
    if (!SetConsoleMode(out, out_mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING | DISABLE_NEWLINE_AUTO_RETURN) &&
        !SetConsoleMode(out, out_mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING)) {
        return false;  // older than Windows 10: no escape sequences
    }
    g_original = {in, out, in_mode, out_mode, GetConsoleOutputCP(), GetConsoleCP(), true};
    static bool registered = false;
    if (!registered) {
        std::atexit(restore_console);
        SetConsoleCtrlHandler(on_console_event, TRUE);
        registered = true;
    }
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    // Raw events: no line editing, no echo, Ctrl+C as a key, the mouse for
    // the game instead of text selection (quick edit off).
    SetConsoleMode(in, ENABLE_WINDOW_INPUT | ENABLE_MOUSE_INPUT | ENABLE_EXTENDED_FLAGS);
    FlushConsoleInputBuffer(in);

    saved_ = new Saved;
    truecolor_ = true;  // Windows 10's console and Windows Terminal both have 24-bit color
    write("\x1b[?1049h\x1b[?25l\x1b[2J");
    open_ = true;
    return true;
}

void Terminal::close() {
    if (open_) {
        restore_console();
        open_ = false;
    }
    delete saved_;
    saved_ = nullptr;
}

void Terminal::size(int& cols, int& rows) const {
    CONSOLE_SCREEN_BUFFER_INFO info;
    if (GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &info)) {
        cols = info.srWindow.Right - info.srWindow.Left + 1;
        rows = info.srWindow.Bottom - info.srWindow.Top + 1;
    }
    if (cols <= 0 || rows <= 0) {
        cols = 80;
        rows = 24;
    }
}

// Resizes arrive as input events: poll() sets the flag.
bool Terminal::take_resized() { return g_resized.exchange(false); }

void Terminal::write(const std::string& data) {
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    std::size_t done = 0;
    while (done < data.size()) {
        DWORD n = 0;
        const DWORD chunk = static_cast<DWORD>(std::min<std::size_t>(data.size() - done, 1 << 20));
        if (!WriteFile(out, data.data() + done, chunk, &n, nullptr) || n == 0) return;
        done += n;
    }
}

std::vector<KeyEvent> Terminal::poll() {
    std::vector<KeyEvent> out;
    if (!open_) return out;
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
    INPUT_RECORD records[64];
    for (;;) {
        DWORD available = 0;
        if (!GetNumberOfConsoleInputEvents(in, &available) || available == 0) break;
        DWORD n = 0;
        if (!ReadConsoleInputW(in, records, 64, &n) || n == 0) break;
        for (DWORD r = 0; r < n; ++r) {
            const INPUT_RECORD& rec = records[r];
            if (rec.EventType == WINDOW_BUFFER_SIZE_EVENT) {
                g_resized = true;
            } else if (rec.EventType == KEY_EVENT) {
                const KEY_EVENT_RECORD& k = rec.Event.KeyEvent;
                if (k.bKeyDown) {
                    int code = key_code(k);
                    if (!code) continue;
                    auto it = saved_->down.find(k.wVirtualKeyCode);
                    const bool repeat = it != saved_->down.end();
                    saved_->down[k.wVirtualKeyCode] = code;
                    out.push_back(KeyEvent{repeat ? KeyEvent::Repeat : KeyEvent::Press, code});
                } else {
                    auto it = saved_->down.find(k.wVirtualKeyCode);
                    if (it == saved_->down.end()) continue;
                    out.push_back(KeyEvent{KeyEvent::Release, it->second});
                    saved_->down.erase(it);
                }
            } else if (rec.EventType == MOUSE_EVENT) {
                const MOUSE_EVENT_RECORD& m = rec.Event.MouseEvent;
                CONSOLE_SCREEN_BUFFER_INFO info;
                int top = 0, left = 0;
                if (GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &info)) {
                    top = info.srWindow.Top;
                    left = info.srWindow.Left;
                }
                MouseEvent ev;
                ev.x = m.dwMousePosition.X - left;
                ev.y = m.dwMousePosition.Y - top;
                if (m.dwEventFlags & MOUSE_WHEELED) {
                    ev.type = MouseEvent::Wheel;
                    ev.wheel = static_cast<SHORT>(HIWORD(m.dwButtonState)) > 0 ? 1 : -1;
                    mouse_.push_back(ev);
                    continue;
                }
                if (m.dwEventFlags & MOUSE_HWHEELED) continue;
                // Button changes, in the order left, middle, right.
                static const DWORD bits[] = {FROM_LEFT_1ST_BUTTON_PRESSED, FROM_LEFT_2ND_BUTTON_PRESSED,
                                             RIGHTMOST_BUTTON_PRESSED};
                const DWORD now = m.dwButtonState;
                bool changed = false;
                for (int b = 0; b < 3; ++b) {
                    const bool was = (saved_->buttons & bits[b]) != 0, is = (now & bits[b]) != 0;
                    if (was == is) continue;
                    MouseEvent bev = ev;
                    bev.type = is ? MouseEvent::Press : MouseEvent::Release;
                    bev.button = b;
                    mouse_.push_back(bev);
                    changed = true;
                }
                saved_->buttons = now;
                if (!changed && (m.dwEventFlags & MOUSE_MOVED)) {
                    ev.type = MouseEvent::Move;
                    mouse_.push_back(ev);
                }
            }
        }
    }
    return out;
}

} // namespace stone

#endif // _WIN32
