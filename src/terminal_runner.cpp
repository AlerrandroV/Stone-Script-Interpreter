#include "stone/terminal_runner.hpp"

#include <algorithm>
#include <chrono>
#include <iostream>
#include <thread>

#include "stone/terminal.hpp"

namespace stone {

namespace {

// SPEC 15.3: terminal keys for the ten actions.
int action_for_key(int key) {
    switch (key) {
        case kKeyLeft: case 'a': return 0;
        case kKeyRight: case 'd': return 1;
        case kKeyUp: case 'w': return 2;
        case kKeyDown: case 's': return 3;
        case kKeyEnter: case ' ': return 4;
        case 'x': return 5;
        case 'q': return 6;
        case 'e': return 7;
        case 'z': return 8;
        case 'c': return 9;
        default: return -1;
    }
}

} // namespace

int run_in_terminal(Runtime& rt) {
    Terminal term;
    if (!term.open()) {
        std::cerr << "mindstone: this needs an interactive terminal (use --frames N to run without one)\n";
        return 1;
    }
    Renderer renderer;
    std::string title;
    using clock = std::chrono::steady_clock;
    const auto start = clock::now();
    auto next = start;
    while (!rt.quit_requested()) {
        const double now = std::chrono::duration<double>(clock::now() - start).count();
        for (const auto& ev : term.poll()) {
            if (ev.key == kKeyEscape || ev.key == kKeyCtrlC) {
                rt.request_quit();
                break;
            }
            int a = action_for_key(ev.key);
            if (a < 0) continue;
            if (ev.type == KeyEvent::Release) rt.keys().release(a);
            else rt.keys().press(a, now, ev.type == KeyEvent::Repeat);
        }
        if (rt.quit_requested()) break;
        rt.keys().update(now);
        if (term.take_resized()) renderer.invalidate();

        rt.step();

        const RuntimeConfig& cfg = rt.config();
        if (cfg.title != title) {
            title = cfg.title;
            term.set_title(title);
        }
        Renderer::Layout layout;
        term.size(layout.cols, layout.rows);
        layout.border = cfg.border;
        layout.background = cfg.background;
        std::string status = rt.last_error().empty() ? "Esc: sair  ·  setas/WASD  ·  Enter/Espaço  ·  x z c q e"
                                                     : "erro: " + rt.last_error();
        term.write(renderer.render(rt.screen(), layout, status, term.truecolor()));

        next += std::chrono::microseconds(1000000 / std::max(1, cfg.fps));
        const auto now_tp = clock::now();
        if (next < now_tp) next = now_tp;  // running late: do not try to catch up
        std::this_thread::sleep_until(next);
    }
    term.close();
    const auto& errors = rt.errors();
    if (!errors.empty()) {
        std::cerr << "mindstone: " << errors.size() << " runtime error(s):\n";
        for (const auto& e : errors) std::cerr << "  " << e << '\n';
    }
    return 0;
}

} // namespace stone
