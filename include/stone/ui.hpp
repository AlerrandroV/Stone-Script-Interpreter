#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "stone/screen.hpp"
#include "stone/value.hpp"

namespace stone {

class Interpreter;
class Runtime;
struct UiNode;

// The `ui` namespace (SPEC 15.13): a tree of components kept between frames.
// The base follows the UI of Stone Story (panels, text, buttons, animations,
// canvas); scroll areas, lists, tabs, inputs, tables and stages are ours.
class Ui {
public:
    explicit Ui(Runtime& rt);
    ~Ui();
    Ui(const Ui&) = delete;
    Ui& operator=(const Ui&) = delete;

    void register_globals();
    // Before the script's frame: pointer and keys against what was drawn in
    // the last frame. Calls the script's callbacks.
    void update();
    // Draws the whole tree over `out` and remembers where everything is.
    void draw(Screen& out);

    // For hosts, with what is on the screen now.
    bool clickable_at(int x, int y) const;  // a hand cursor
    bool input_at(int x, int y) const;      // a tap here needs the keyboard
    // A text field or a stage has the keyboard.
    bool typing() const;
    bool field_focused() const;  // a text field: phones show their keyboard

    // Every name of the API ("ui.AddText", "text.align"...), for the test
    // that keeps the manual complete.
    static std::vector<std::string> api_names();

private:
    struct Hit {
        std::shared_ptr<UiNode> node;
        int x, y, w, h;      // the component on the screen
        int cx, cy, cw, ch;  // the part of it that shows
    };

    Runtime& rt_;
    std::shared_ptr<UiNode> root_;
    std::vector<std::weak_ptr<UiNode>> all_;
    std::vector<std::u32string> styles_;  // 9 glyphs each: the built-in ones, then ui.AddStyle
    std::vector<Hit> hits_;            // drawing order
    std::weak_ptr<UiNode> focus_, press_, drag_;
    int press_x_ = 0, press_y_ = 0, last_y_ = 0;
    bool moved_ = false, bar_ = false;
    double speed_ = 0;  // rows per frame of the finger, for the flick

    std::shared_ptr<UiNode> make(int kind);
    int add_style(Interpreter& in, const std::string& text, SourceLoc loc);
    const std::u32string& style_glyphs(int style) const;
    using Accept = std::function<bool(const UiNode&, int lx, int ly)>;
    const Hit* top_at(int x, int y, const Accept& accept) const;
    std::shared_ptr<UiNode> scrollable_at(int x, int y) const;
    const Hit* hit_of(const UiNode* node) const;
    void click(const std::shared_ptr<UiNode>& node, int lx, int ly);
    void call(const Value& fn, std::vector<Value> args);
    void set_focus(const std::shared_ptr<UiNode>& node);
    struct Clip {
        int x, y, w, h;
    };
    void draw_node(const std::shared_ptr<UiNode>& n, Screen& out, int px, int py, int pw, int ph, Clip clip,
                   bool visible);
    void type_into(UiNode& n);
    void step_stages();

    friend struct UiNode;
    friend struct UiApi;
};

} // namespace stone
