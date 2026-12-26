// The markdown package (registry/markdown): Markdown in, ui components out.
#include <fstream>
#include <iterator>
#include <map>
#include <memory>

#include "check.hpp"
#include "stone/runtime.hpp"

using namespace stone;

namespace {

std::string package() {
    std::ifstream in(MINDSTONE_SOURCE_DIR "/registry/markdown/1.1.0/main.ss", std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

// Draws `md` 40 columns wide and returns the screen.
std::string show(const std::string& md, const std::string& extra = "") {
    static const std::string pkg = package();
    std::map<std::string, std::string> files{
        {"packages/markdown/main.ss", pkg},
        {"t.md", md},
        {"main.ss",
         "config.width = 40\nconfig.height = 30\nvar md = import markdown\nvar p\n?loc.begin\n" + extra +
             "  p = ui.AddPanel()\n  p.style = 0\n  p.w = 40\n  p.h = 30\n"
             "  md.Montar(p, md.Ler(file.Read(\"t.md\")), 40)\n"}};
    Runtime::Options o;
    o.files = std::make_shared<const std::map<std::string, std::string>>(files);
    Runtime rt(o);
    Diagnostics d("main.ss");
    if (!rt.load_text("bundle:/main.ss", files["main.ss"], d)) return "syntax: " + d.items().front().message;
    rt.step();
    rt.step();
    return rt.last_error().empty() ? rt.screen().text() : "error: " + rt.last_error();
}

const std::string kRule = [] {
    std::string s;
    for (int i = 0; i < 40; ++i) s += "─";
    return s;
}();

} // namespace

int main() {
    CHECK_EQ(show("um\ndois\n\ntres"), "um dois\n\ntres\n");
    CHECK_EQ(show("## Laços"), "Laços\n" + kRule + "\n");
    CHECK_EQ(show("**forte** *leve* `cod` [ir](a.md#b) nome_com_sub"), "forte leve cod ir nome_com_sub\n");
    // What looks like markup of the ui, or of prints, stays as written.
    CHECK_EQ(show("a[0] [color=#red] `[raw=3]x` #1 @x@ `\\n`"), "a[0] [color=#red] [raw=3]x #1 @x@ \\n\n");
    CHECK_EQ(show("2 * 3 * 4, a_b_c"), "2 * 3 * 4, a_b_c\n");
    CHECK_EQ(show("sem fechar `aqui e **ali e [la"), "sem fechar `aqui e **ali e [la\n");
    CHECK_EQ(show("- um\n- dois\n  mais\n  1. sub"), " • um\n • dois mais\n   1. sub\n");
    CHECK_EQ(show("> [!NOTE]\n> oi"), "▌ NOTA\n▌ oi\n");
    CHECK_EQ(show("```\n<x>  [1]\n```"), "\n  <x>  [1]\n");
    CHECK_EQ(show("| a | b |\n|---|---|\n| `x\\|y` | 2 |"),
             "┌─────┬───┐\n│ a   │ b │\n├─────┼───┤\n│ x|y │ 2 │\n└─────┴───┘\n");
    CHECK_EQ(show("a\n\n<!-- arte: x -->\n\nb"), "a\n\nb\n");
    CHECK_EQ(show(""), "");
    CHECK_EQ(show("```lua extra\nx = 1\n```"), "\n  x = 1\n");
    CHECK_EQ(show("```\nnunca fecha"), "\n  nunca fecha\n");
    // Other languages: the anchors GitHub gives, searches without accents and
    // the titles of the notes.
    const auto says = [](const std::string& call) { 
        return show("", "  var t = ui.AddText(md." + call + ")\n  t.h = 1\n  t.anchor = top_left\n  t.dock = top_left\n");
    };
    CHECK_EQ(says("Ancora(\"Ещё Циклы: ЁЖ\")"), "ещё-циклы-ёж\n");
    CHECK_EQ(says("Ancora(\"¿Qué es un Ñandú?\")"), "qué-es-un-ñandú\n");
    CHECK_EQ(says("Simples(\"Ещё ЦИКЛЫ\")"), "еще циклы\n");
    CHECK_EQ(says("Simples(\"Señal PINGÜINO\")"), "senal pinguino\n");
    CHECK_EQ(show("> [!WARNING]\n> hi", "  md.avisos = [\"TIP\", \"WARNING\", \"IMPORTANT\", \"NOTE\"]\n"), "▌ WARNING\n▌ hi\n");
    CHECK_EQ(show("> [!TIP]\n> oi"), "▌ DICA\n▌ oi\n");
    return finish("markdown");
}
