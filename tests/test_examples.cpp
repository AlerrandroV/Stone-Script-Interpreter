// Games of examples/ played with fingers, as on a phone.
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <vector>

#include "check.hpp"
#include "stone/runtime.hpp"

using namespace stone;
namespace fs = std::filesystem;

namespace {

struct TempDir {
    const fs::path path = make_temp_dir("mindstone-examples");
    ~TempDir() { fs::remove_all(path); }
};

struct Game {
    std::unique_ptr<Runtime> rt;

    explicit Game(const std::string& name, const std::string& storage = "", bool mobile = false) {
        const std::string path = std::string(MINDSTONE_SOURCE_DIR) + "/examples/" + name + ".ss";
        std::ifstream in(path, std::ios::binary);
        const std::string text((std::istreambuf_iterator<char>(in)), {});
        Runtime::Options o;
        o.seed = 3;
        o.storage_dir = storage;
        o.storage_base = std::string(MINDSTONE_SOURCE_DIR) + "/examples";
        o.mobile = mobile;
        rt = std::make_unique<Runtime>(o);
        rt->set_clipboard(true);
        Diagnostics d(name);
        CHECK(!text.empty() && rt->load_text(path, text, d));
        step();
    }
    void step(int n = 1) {
        for (int i = 0; i < n; ++i) rt->step();
        CHECK_EQ(rt->last_error(), "");
    }
    void down(int slot, int x, int y) { rt->touch_event(Runtime::kTouchDown, slot, x, y); step(); }
    void move(int slot, int x, int y) { rt->touch_event(Runtime::kTouchMove, slot, x, y); step(); }
    void up(int slot, int x, int y) { rt->touch_event(Runtime::kTouchUp, slot, x, y); step(); }
    std::string text(const std::string& name) {  // of a variable, or of "variable.member"
        const std::size_t dot = name.find('.');
        Value v;
        rt->main().get_member(rt->interpreter(), name.substr(0, dot), v, SourceLoc{});
        if (dot != std::string::npos) {
            if (!v.is_object()) return "null";
            const Value of = v;
            of.as_object()->get_member(rt->interpreter(), name.substr(dot + 1), v, SourceLoc{});
        }
        return rt->interpreter().to_text(v);
    }
    double num(const std::string& name) { return std::stod(text(name)); }
    void tap(int x, int y) { down(0, x, y); up(0, x, y); step(); }
    // Touches the first place of the screen that says so.
    void press(const std::string& label) {
        step();
        const std::u32string want = utf8_decode(label);
        const Screen& s = rt->screen();
        for (int y = 0; y < s.height(); ++y) {
            for (int x = 0; x + static_cast<int>(want.size()) <= s.width(); ++x) {
                std::size_t n = 0;
                while (n < want.size() && s.at(x + static_cast<int>(n), y).ch == want[n]) ++n;
                if (n == want.size()) return tap(x, y);
            }
        }
        CHECK_EQ("nothing says " + label, s.text());
    }
    bool shows(const std::string& what) {
        step();
        const bool found = rt->screen().text().find(what) != std::string::npos;
        if (!found) std::cerr << "no " << what << " in\n" << rt->screen().text() << "\n";
        return found;
    }
    void type(const std::string& s) {
        rt->text_event(s);
        step();
    }
    void key(const std::string& name, int frames) {  // held for that long
        rt->key_event(name, true);
        step(frames);
        rt->key_event(name, false);
        step();
    }
};

// The fire button (98,21 19x9) also aims: hold it and drag, even out of it.
void test_cripta_aims_with_the_fire_button() {
    Game g("cripta");
    g.down(0, 60, 15);  // starts the game
    g.up(0, 60, 15);
    g.step(3);
    const double before = g.num("ang"), ammo = g.num("carga");
    g.down(0, 107, 25);
    CHECK_EQ(g.num("ang"), before);  // a tap alone does not turn
    CHECK_EQ(g.num("carga"), ammo - 1);
    g.move(0, 103, 25);
    const double left = g.num("ang");
    CHECK(left < before);
    g.move(0, 80, 25);  // out of the button: still aiming and firing
    CHECK(g.num("ang") < left);
    const double there = g.num("ang"), fired = g.num("carga");
    g.step(40);
    CHECK_EQ(g.num("ang"), there);  // the finger rests
    CHECK(g.num("carga") < fired);
    g.up(0, 80, 25);
    const double kept = g.num("carga");
    g.step(40);
    CHECK_EQ(g.num("carga"), kept);

    // Finer than the free side, to hit what is already in sight.
    const double a = g.num("ang");
    g.down(1, 60, 15);
    g.move(1, 64, 15);
    g.up(1, 64, 15);
    const double free_turn = g.num("ang") - a, b = g.num("ang");
    g.down(1, 107, 25);
    g.move(1, 111, 25);
    g.up(1, 111, 25);
    const double fire_turn = g.num("ang") - b;
    CHECK(fire_turn > 0 && fire_turn < free_turn);

    // The other finger walks meanwhile; the buttons above do not aim.
    const double x = g.num("px") + g.num("py");
    g.down(0, 20, 20);
    g.move(0, 20, 14);
    g.down(1, 107, 25);
    g.move(1, 109, 25);
    g.step(5);
    CHECK(std::abs(g.num("px") + g.num("py") - x) > 0.01);
    g.up(0, 20, 14);
    g.up(1, 109, 25);
    const double c = g.num("ang");
    g.down(2, 78, 2);
    g.move(2, 84, 2);
    CHECK_EQ(g.num("ang"), c);
}

// Runs a script on its own and gives a variable of it.
std::string ran(const std::string& source, const std::string& name) {
    Runtime rt(Runtime::Options{});
    Diagnostics d("copiado.ss");
    CHECK(rt.load_text("copiado.ss", source, d));
    rt.step();
    CHECK_EQ(rt.last_error(), "");
    Value v;
    rt.main().get_member(rt.interpreter(), name, v, SourceLoc{});
    return rt.interpreter().to_text(v);
}

// Records the notes of one key each, of `frames`, up to the question of the name.
void record(Game& g, const std::vector<std::string>& keys, int frames = 23) {
    g.key("space", 1);
    CHECK_EQ(g.text("gravando"), "true");
    for (const std::string& k : keys) g.key(k, frames);
    g.key("space", 1);
    CHECK_EQ(g.text("gravando"), "false");
}

// The name in the field, all of it.
void rename_to(Game& g, const std::string& name) {
    if (g.text("campo.focused") != "true") g.tap(g.rt->screen().width() / 2, 4);
    g.key("end", 1);
    for (int i = 0; i < 45; ++i) g.key("backspace", 1);
    if (!name.empty()) g.type(name);
}

// A tap shorter than a frame is a note all the same.
void test_piano_hears_quick_taps() {
    const TempDir dir;
    Game g("piano", dir.path.string());
    std::string code;
    g.key("space", 1);
    g.rt->key_event("z", true);
    g.rt->key_event("z", false);
    g.step(19);
    g.rt->touch_event(Runtime::kTouchDown, 0, 11, 20);
    g.rt->touch_event(Runtime::kTouchUp, 0, 11, 20);
    g.step(19);
    g.key("space", 1);
    g.press("SALVAR");
    g.key("p", 1);
    CHECK(g.rt->take_copied(code));
    CHECK(code.find("[\"C4\", 0, 0, \"E4\"]") != std::string::npos);
}

void test_piano_records_and_copies_code() {
    const TempDir dir;
    Game g("piano", dir.path.string());
    std::string code;
    g.key("p", 1);  // nothing yet
    CHECK(!g.rt->take_copied(code));

    // The rhythm is 0.1 s, 6 frames: C4 for 4 steps, a rest of 2, then a chord.
    g.key("space", 1);
    g.step(30);  // waiting for the first note does not count
    g.key("z", 23);
    g.step(12);
    g.rt->touch_event(Runtime::kTouchDown, 0, 11, 20);  // E4 and G4, with two fingers
    g.rt->touch_event(Runtime::kTouchDown, 1, 19, 20);
    g.step(12);
    g.rt->touch_event(Runtime::kTouchUp, 0, 11, 20);
    g.rt->touch_event(Runtime::kTouchUp, 1, 19, 20);
    g.step();
    g.key("space", 1);
    CHECK(g.shows("Salvar gravação") && g.shows("musica-1"));
    g.key("enter", 1);
    CHECK_EQ(g.text("arquivo"), "musica-1.wav");
    CHECK_EQ(g.text("ouvindo"), "-1");  // the Enter that saved does not play it too
    g.key("p", 1);
    CHECK(g.rt->take_copied(code));
    CHECK_EQ(code, "// Feita no Piano do mindstone\nvar musica = audio.Notes([\"C4\", \"-\", 0, [\"E4\", \"G4\"]], 0.2, \"chip\")\n"
                   "?loc.begin\n  musica.Play()\n");
    CHECK_EQ(ran(code + "var pontos = musica.Samples()\n", "pontos"),
             ran("var pontos = audio.Notes([\"C4\", \"-\", 0, [\"E4\", \"G4\"]], 0.2).Samples()\n", "pontos"));

    // OUVIR plays the recording as it was played, lighting its keys.
    g.key("enter", 1);
    CHECK(g.num("ouvindo") > 0);
    CHECK(g.text("acesas").find("true") != std::string::npos);
    g.step(26);
    CHECK(g.text("acesas").find("true") == std::string::npos);  // the rest
    g.step(60);
    CHECK_EQ(g.text("ouvindo"), "-1");

    // The rhythm changes the code. The timbre is for the next recording.
    g.key("down", 1);
    g.key("up", 1);
    g.key("p", 1);
    CHECK(g.rt->take_copied(code) && code.find("0.15, \"chip\")") != std::string::npos);
}

// A long recording breaks its line of code and stops by itself after a minute,
// even with a key held.
void test_piano_records_a_minute() {
    const TempDir dir;
    Game g("piano", dir.path.string());
    std::string code;
    g.key("space", 1);
    for (int i = 0; i < 260; ++i) g.key(i % 3 ? "s" : "i", 9 + i % 7);
    CHECK_EQ(g.text("gravando"), "true");
    g.rt->key_event("x", true);
    g.step(300);
    CHECK_EQ(g.text("gravando"), "false");
    CHECK(g.shows("Salvar gravação"));
    // The held key sounds for two seconds; the silence after it is left out.
    CHECK(g.num("musica.length") > 58 && g.num("musica.length") < 60.1);
    g.rt->key_event("x", false);
    g.step();
    g.press("SALVAR");
    g.key("p", 1);
    CHECK(g.rt->take_copied(code));
    CHECK(code.find("\n^ ") != std::string::npos && code.find("C#4") != std::string::npos && code.find("C6") != std::string::npos);
    CHECK(std::stod(ran(code + "var tamanho = musica.length\n", "tamanho")) <= 60);
}

// Naming: typing plays nothing, a bad name is refused, and an old one is
// only replaced when asked twice.
void test_piano_asks_the_name() {
    const TempDir dir;
    Game g("piano", dir.path.string());
    const auto files = [&] {
        std::string all;
        if (!fs::exists(dir.path / "audio")) return all;
        std::vector<std::string> names;
        for (const auto& f : fs::directory_iterator(dir.path / "audio")) names.push_back(f.path().filename().u8string());
        std::sort(names.begin(), names.end());
        for (const std::string& n : names) all += n + ";";
        return all;
    };
    const auto content = [&] {
        std::ifstream in(dir.path / "audio" / fs::u8path("Canção do João.wav"), std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(in)), {});
    };
    g.key("space", 1);  // nothing played: nothing to save
    g.key("space", 1);
    CHECK_EQ(g.text("janela"), "null");

    record(g, {"z", "c"});
    rename_to(g, "");
    g.rt->key_event("z", true);
    g.type("z");
    CHECK(g.text("agora").find("true") == std::string::npos);
    g.rt->key_event("z", false);
    g.step();
    for (const std::string bad : {"", "   ", ".x", "a/b", "a\\b", "a:b", ".wav"}) {
        rename_to(g, bad);
        g.press("SALVAR");
        CHECK(g.shows("Escreva um nome"));
        CHECK_EQ(files(), "");
    }
    rename_to(g, " Canção do João.WAV ");
    g.press("SALVAR");
    CHECK_EQ(files(), "Canção do João.wav;");
    CHECK(g.shows("Salva em MÚSICAS"));

    record(g, {"q"});
    rename_to(g, "Canção do João");
    g.press("SALVAR");
    CHECK(g.shows("já existe"));
    const std::string before = content();
    rename_to(g, "outra");  // another name forgets the question
    rename_to(g, "Canção do João");
    g.press("SALVAR");
    CHECK(content() == before);
    g.press("SALVAR");
    CHECK(content() != before);

    record(g, {"z"});
    g.press("DESCARTAR");
    CHECK(g.text("janela") != "null");
    g.press("DESCARTAR");
    CHECK_EQ(g.text("janela"), "null");
    CHECK_EQ(files(), "Canção do João.wav;");
    g.key("p", 1);
    std::string code;
    CHECK(!g.rt->take_copied(code));
}

// The songs survive leaving, and the manager plays, renames, copies, exports
// and deletes them.
void test_piano_manages_songs() {
    const TempDir dir;
    const fs::path songs = dir.path / "audio";
    {
        Game g("piano", dir.path.string());
        record(g, {"z", "c"});
        g.press("SALVAR");
        g.key("up", 1);  // lead
        record(g, {"q"});
        CHECK(g.shows("musica-2"));
        g.press("SALVAR");
    }
    fs::copy_file(songs / "musica-1.wav", songs / "sem notas.wav");
    Game g("piano", dir.path.string());
    std::string code, name, bytes;
    g.press("MÚSICAS");
    CHECK(g.shows("Minhas músicas") && g.shows("musica-1.wav") && g.shows("musica-2.wav") && g.shows("sem notas.wav") && g.shows("0:01  lead"));
    g.press("musica-2.wav");
    CHECK_EQ(g.text("arquivo"), "musica-2.wav");
    g.press("CÓDIGO");
    CHECK(g.rt->take_copied(code) && code.find("\"C5\"") != std::string::npos && code.find("\"lead\"") != std::string::npos);
    g.press("OUVIR");
    CHECK(g.num("ouvindo") > 0);
    g.press("EXPORTAR");  // no host here to choose where
    CHECK(g.shows("Aqui não há"));
    g.rt->set_export(true);
    g.press("EXPORTAR");
    CHECK(g.rt->take_export(name, bytes));
    CHECK_EQ(name, "musica-2.wav");
    std::ifstream saved(songs / "musica-2.wav", std::ios::binary);
    CHECK(bytes == std::string((std::istreambuf_iterator<char>(saved)), {}));
    saved.close();

    g.press("RENOMEAR");
    CHECK(g.shows("Mudar o nome"));
    rename_to(g, "musica-1");
    g.press("SALVAR");
    CHECK(g.shows("Já existe"));
    rename_to(g, "tema");
    g.press("SALVAR");
    CHECK(g.shows("Minhas músicas") && g.shows("tema.wav"));
    CHECK(fs::exists(songs / "tema.wav") && !fs::exists(songs / "musica-2.wav"));
    g.press("CÓDIGO");
    CHECK(g.rt->take_copied(code) && code.find("\"C5\"") != std::string::npos);

    // A WAV that came without its notes plays, but has no code.
    g.press("sem notas.wav");
    g.press("CÓDIGO");
    CHECK(!g.rt->take_copied(code) && g.shows("não tem as notas"));
    g.press("OUVIR");
    CHECK(g.num("ouvindo") > 0);

    g.press("APAGAR");
    CHECK(fs::exists(songs / "sem notas.wav") && g.shows("Toque de novo"));
    g.press("musica-1.wav");  // another song forgets the question
    g.press("APAGAR");
    CHECK(fs::exists(songs / "musica-1.wav"));
    g.press("APAGAR");
    CHECK(!fs::exists(songs / "musica-1.wav") && fs::exists(songs / "sem notas.wav") && fs::exists(songs / "tema.wav"));
    for (int i = 0; i < 4; ++i) g.press("APAGAR");
    CHECK(g.shows("Nenhuma música") && fs::is_empty(songs));
    g.press("X");
    CHECK_EQ(g.text("janela"), "null");
    g.key("z", 3);
    CHECK(g.shows("GRAVAR"));
}

// The keyboard of a phone covers half of the game: it waits for a tap.
void test_piano_on_a_phone() {
    const TempDir dir;
    Game g("piano", dir.path.string(), true);
    record(g, {"z"});
    CHECK_EQ(g.text("campo.focused"), "false");
    Game pc("piano", dir.path.string());
    record(pc, {"z"});
    CHECK_EQ(pc.text("campo.focused"), "true");
}

// Sliding a finger plays the keys it passes, and letting go stops the note.
void test_piano_slides() {
    Game g("piano");
    g.step(30);
    g.down(0, 3, 20);  // C
    CHECK(g.text("agora").find("true") != std::string::npos);
    const auto playing = [&](int t) {
        Value v;
        g.rt->main().get_member(g.rt->interpreter(), "agora", v, SourceLoc{});
        return g.rt->interpreter().to_text(v).find("true") != std::string::npos && g.num("tecla") == t;
    };
    CHECK(playing(0));
    g.move(0, 7, 20);  // D
    CHECK(playing(2));
    g.move(0, 5, 10);  // C#, the black key between them
    CHECK(playing(1));
    g.up(0, 5, 10);
    CHECK(g.text("agora").find("true") == std::string::npos);
    g.key("left", 1);
    CHECK_EQ(g.num("oitava"), 3);
    for (int i = 0; i < 12; ++i) g.key("left", 1);
    g.key("z", 3);  // the lowest and the highest notes exist
    for (int i = 0; i < 12; ++i) g.key("right", 1);
    g.key("i", 3);
}

// Fingers on the well of Blocos, on a phone: x 2 to 41, y 6 to 45, 4x2 a cell.
void test_blocos_with_fingers() {
    Game g("blocos", "", true);
    g.step(40);
    CHECK_EQ(g.rt->config().orientation, "vertical");
    CHECK_EQ(g.num("estado"), 0);
    g.tap(20, 20);
    CHECK_EQ(g.num("estado"), 1);
    CHECK_EQ(g.num("giro"), 0);  // the tap that starts turns nothing

    const double x = g.num("x");
    g.down(0, 20, 20);
    g.move(0, 24, 20);
    CHECK_EQ(g.num("x"), x + 1);
    g.move(0, 16, 20);
    g.step(3);
    CHECK_EQ(g.num("x"), x - 1);
    g.up(0, 16, 20);
    CHECK_EQ(g.num("giro"), 0);  // a drag is not a tap

    const std::string next = g.text("fila").substr(0, 2), type = g.text("tipo");
    g.down(0, 20, 10);
    g.move(0, 20, 14);
    g.move(0, 20, 20);
    g.up(0, 20, 20);  // thrown down
    CHECK(g.text("poco").find(type) != std::string::npos);
    CHECK_EQ(next.substr(1), g.text("tipo"));
    CHECK_EQ(g.num("y") <= 0, true);

    const std::string held = g.text("tipo");
    g.tap(5, 2);
    CHECK_EQ(g.text("guardada"), held);
    const std::string now = g.text("tipo");
    g.tap(5, 2);  // once per piece
    CHECK_EQ(g.text("tipo"), now);

    const double before = g.num("x");
    g.tap(3, 48);  // the buttons below
    CHECK_EQ(g.num("x"), before - 1);
    g.tap(12, 48);
    CHECK_EQ(g.num("x"), before);

    g.tap(18, 2);  // the score pauses
    CHECK_EQ(g.num("estado"), 4);
    const std::string music = g.text("comMusica");
    g.tap(20, 48);
    CHECK(g.text("comMusica") != music);
    CHECK_EQ(g.num("estado"), 4);
    g.tap(20, 30);
    CHECK_EQ(g.num("estado"), 1);
}

// Fills rows but for the cells of the piece that comes, and drops it.
void test_blocos_clears_lines() {
    TempDir storage;
    Game g("blocos", storage.path.string());
    g.step(40);
    g.key("enter", 1);
    Interpreter& in = g.rt->interpreter();
    Value well;
    g.rt->main().get_member(in, "poco", well, SourceLoc{});
    auto& cells = static_cast<ArrayObject*>(well.as_object().get())->items;
    CHECK_EQ(cells.size(), std::size_t(200));
    if (cells.size() != 200) return;
    const auto fill = [&](int from, int hole) {
        for (int y = from; y < 20; ++y)
            for (int x = 0; x < 10; ++x) cells[static_cast<std::size_t>(y * 10 + x)] = Value::integer(x == hole ? -1 : 3);
    };
    // Only the long piece, upright in a well one cell wide, clears four.
    for (int n = 0; n < 14 && g.num("tipo") != 0; ++n) {
        for (Value& v : cells) v = Value::integer(-1);
        g.key("space", 1);
        g.step(3);
    }
    CHECK_EQ(g.num("tipo"), 0);
    fill(16, 9);
    g.key("up", 1);
    CHECK_EQ(g.num("giro"), 1);
    g.key("right", 60);
    const double score = g.num("pontos");
    g.key("space", 1);
    CHECK_EQ(g.num("estado"), 2);
    CHECK_EQ(g.text("grita"), "QUADRA!");
    CHECK_EQ(g.num("total"), 4);
    CHECK(g.num("pontos") >= score + 800);
    g.step(30);
    CHECK_EQ(g.num("estado"), 1);
    CHECK_EQ(g.text("poco").find('3'), std::string::npos);  // the rows are gone

    // A full well ends the match and keeps the record.
    g.step(100);
    const double points = g.num("pontos");
    for (int n = 0; n < 40 && g.num("estado") != 3; ++n) {
        fill(1, n % 10);
        g.key("space", 1);
        g.step(25);
    }
    CHECK_EQ(g.num("estado"), 3);
    CHECK(g.num("recorde") >= points);
    g.step(60);
    CHECK(g.shows("Novo recorde"));
    const double record = g.num("recorde");
    g.key("enter", 1);
    CHECK_EQ(g.num("estado"), 1);
    CHECK_EQ(g.num("pontos"), 0);
    Game again("blocos", storage.path.string());
    CHECK_EQ(again.num("recorde"), record);
}

}  // namespace

void test_noticias_asks_shows_and_tries_again() {
    Game g("noticias");
    g.step();
    CHECK(g.rt->screen().text().find("não há rede aqui") != std::string::npos);
    g.rt->set_network(true);
    const auto answer = [&](int status, const std::string& body, const std::string& error) {
        g.tap(5, 5);
        HttpRequest q;
        CHECK(g.rt->http()->take(q));
        CHECK(q.url.find("https://api.github.com/") == 0);
        g.rt->http()->finish(q.id, {status, {}, body, error});
        g.step();
        return g.rt->screen().text();
    };
    CHECK(answer(403, "{}", "").find("o site respondeu 403") != std::string::npos);
    CHECK(answer(200, "<html>", "").find("não é JSON") != std::string::npos);
    const std::string page = R"([{"tag_name":"v0.3.0","published_at":"2026-12-28T14:54:00Z","assets":[1,2]},{"tag_name":"v0.2.0"}])";
    std::string seen = answer(200, page, "");
    CHECK(seen.find("v0.3.0     2026-12-28   2 arquivos") != std::string::npos);
    CHECK(seen.find("v0.2.0") != std::string::npos);
    // Offline, what it had stays there.
    seen = answer(0, "", "endereço não encontrado: confira a internet e o nome do site");
    CHECK(seen.find("v0.3.0") != std::string::npos && seen.find("endereço não encontrado") != std::string::npos);
}

// A place of E1M1, looking at `ang`: the floor there is part of the map.
void stand(Game& g, double x, double y, double ang) {
    for (const auto& [name, v] : {std::pair<const char*, double>{"px", x}, {"py", y}, {"ang", ang}}) {
        CHECK(g.rt->main().set_member(g.rt->interpreter(), name, Value::number(v), SourceLoc{}));
    }
    g.step(40);  // the eyes come to 41 above the floor
}

// Moves until nothing changes, and says how far it went.
double walk(Game& g, int frames) {
    const double x = g.num("px"), y = g.num("py");
    g.key("w", frames);
    return std::hypot(g.num("px") - x, g.num("py") - y);
}

std::vector<Value>& list(Game& g, const std::string& name) {
    Value v;
    g.rt->main().get_member(g.rt->interpreter(), name, v, SourceLoc{});
    return v.as_object()->as_array()->items;
}

void set(Game& g, const std::string& name, Value v) {
    CHECK(g.rt->main().set_member(g.rt->interpreter(), name, v, SourceLoc{}));
}

// Nobody on the way.
void alone(Game& g) {
    for (const char* name : {"vivos", "solidos"}) list(g, name).clear();
}

void test_freedoom_walks_and_opens() {
    Game g("freedoom/main");
    alone(g);
    CHECK(walk(g, 10) > 60);
    stand(g, -560, 256, M_PI);  // the wall behind the start
    g.key("w", 60);
    CHECK_EQ(walk(g, 5), 0.0);

    // A door: shut, open, and shut again by itself.
    stand(g, 832, 472, M_PI / 2);
    g.key("w", 30);
    CHECK(g.num("py") < 512);
    g.key("space", 1);
    g.step(40);
    CHECK(walk(g, 20) > 100);
    stand(g, 832, 400, M_PI / 2);
    g.step(200);
    g.key("w", 60);
    CHECK(g.num("py") < 512);

    // The lift goes down when touched, and brings up who stands on it.
    stand(g, 232, 256, M_PI);
    CHECK_EQ(g.num("pz"), -128.0 + 41);
    g.key("space", 1);
    g.step(40);
    g.key("w", 10);
    g.step(200);
    CHECK_EQ(g.num("pz"), 12.0 + 41);

    // The switch at the end.
    stand(g, -360, 1296, M_PI);
    g.key("space", 1);
    CHECK(g.shows("fim da E1M1"));
}

void test_freedoom_fights() {
    Game g("freedoom/main");
    const double all = g.num("total"), living = static_cast<double>(list(g, "vivos").size());
    CHECK(all > 20 && living > all);
    // An imp ahead: shots wake it up, and kill.
    stand(g, 848, 900, M_PI / 2);
    for (int i = 0; i < 400 && g.num("mortes") < 1; ++i) {
        set(g, "vida", Value::number(100.0));
        g.key("f", 1);
    }
    CHECK(g.num("mortes") >= 1);
    CHECK(g.num("balas") < 50);

    // The demon comes and bites, and the game starts again.
    Game d("freedoom/main");
    stand(d, 300, 1616, M_PI);
    d.step(300);
    CHECK(d.num("vida") < 100);
    set(d, "vida", Value::number(1.0));
    d.step(300);
    CHECK_EQ(d.num("modo"), 1.0);
    CHECK_EQ(d.num("vida"), 0.0);
    CHECK(d.shows("VOCÊ MORREU"));
    d.key("space", 2);
    CHECK_EQ(d.num("modo"), 0.0);
    CHECK_EQ(d.num("vida"), 100.0);
    CHECK_EQ(static_cast<double>(list(d, "vivos").size()), living);
}

void test_freedoom_barrels_in_a_row() {
    Game g("freedoom/main");
    const auto barrels = [&] {
        int n = 0;
        for (const Value& i : list(g, "vivos")) n += list(g, "cn")[static_cast<std::size_t>(i.as_double())].as_double() == 2035;
        return n;
    };
    const int before = barrels();
    stand(g, 2400, -400, 0);
    for (int i = 0; i < 200 && barrels() == before; ++i) {
        set(g, "vida", Value::number(100.0));
        g.key("f", 1);
    }
    for (int i = 0; i < 200; ++i) {
        set(g, "vida", Value::number(100.0));
        g.step();
    }
    CHECK(barrels() <= before - 8);
}

void test_freedoom_items_and_the_blue_key() {
    Game g("freedoom/main");
    alone(g);
    stand(g, 832, 1440, M_PI / 2);
    const std::string shut = g.text("TETO");
    g.key("space", 1);
    CHECK(g.shows("pede a chave azul"));
    g.step(20);
    CHECK_EQ(g.text("TETO"), shut);
    stand(g, 2192, 576, 0);
    CHECK_EQ(g.text("chave"), "true");
    CHECK(g.num("pegos") >= 1);
    stand(g, 832, 1440, M_PI / 2);
    g.key("space", 1);
    g.step(20);
    CHECK(g.text("TETO") != shut);

    // The saw goes to the hand, and the others are one key away.
    stand(g, 3104, 2160, 0);
    CHECK_EQ(g.num("arma"), 4.0);
    g.key("2", 2);
    CHECK_EQ(g.num("arma"), 2.0);
    g.key("3", 2);  // not found yet
    CHECK_EQ(g.num("arma"), 2.0);
    g.key("tab", 2);
    CHECK_EQ(g.num("arma"), 4.0);
}

void test_freedoom_with_fingers() {
    Game g("freedoom/main");
    alone(g);
    const double x = g.num("px"), ang = g.num("ang");
    g.down(0, 20, 14);
    g.move(0, 20, 8);
    g.step(5);
    CHECK(g.num("px") > x + 20);
    g.down(1, 70, 10);
    g.move(1, 76, 10);
    CHECK(g.num("ang") < ang);
    g.up(1, 76, 10);
    g.up(0, 20, 8);

    // The finger that fires also aims.
    const double ammo = g.num("balas"), before = g.num("ang");
    g.down(0, 110, 30);
    g.move(0, 100, 30);
    g.step(20);
    CHECK(g.num("ang") > before);
    CHECK(g.num("balas") < ammo - 1);
    g.up(0, 100, 30);
    g.press("ARMA");
    CHECK_EQ(g.num("arma"), 1.0);

    // Each background: braille, letters, and plain colour.
    for (const double next : {2.0, 0.0, 1.0}) {
        g.press("FUNDO");
        CHECK_EQ(g.num("estilo"), next);
    }
    stand(g, 832, 472, M_PI / 2);
    g.press("ABRIR");
    g.step(40);
    CHECK(walk(g, 20) > 100);
}

// From everywhere something stands on the map.
void test_freedoom_draws_everywhere() {
    Game g("freedoom/main");
    Value map, things;
    g.rt->main().get_member(g.rt->interpreter(), "MAPA", map, SourceLoc{});
    map.as_object()->get_member(g.rt->interpreter(), "COISAS", things, SourceLoc{});
    const auto& list = things.as_object()->as_array()->items;
    CHECK(list.size() > 1000);
    for (std::size_t i = 0; i < list.size(); i += 5) {
        Interpreter& in = g.rt->interpreter();
        g.rt->main().set_member(in, "px", Value::number(list[i].as_double()), SourceLoc{});
        g.rt->main().set_member(in, "py", Value::number(list[i + 1].as_double()), SourceLoc{});
        g.rt->main().set_member(in, "ang", Value::number(static_cast<double>(i / 5 % 4) * M_PI / 2 + 0.1), SourceLoc{});
        g.step();
        CHECK_EQ(g.num("abertas"), 0.0);  // no column was left without a wall
    }
}

int main() {
    test_freedoom_walks_and_opens();
    test_freedoom_fights();
    test_freedoom_barrels_in_a_row();
    test_freedoom_items_and_the_blue_key();
    test_freedoom_with_fingers();
    test_freedoom_draws_everywhere();
    test_noticias_asks_shows_and_tries_again();
    test_blocos_with_fingers();
    test_blocos_clears_lines();
    test_piano_hears_quick_taps();
    test_piano_records_and_copies_code();
    test_piano_records_a_minute();
    test_piano_asks_the_name();
    test_piano_manages_songs();
    test_piano_on_a_phone();
    test_piano_slides();
    test_cripta_aims_with_the_fire_button();
    if (g_failures == 0) std::cout << "examples: all tests passed\n";
    return g_failures == 0 ? 0 : 1;
}
