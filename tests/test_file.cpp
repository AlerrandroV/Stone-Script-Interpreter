// `file` (SPEC 14.7), `sys.args` and scripts that run without a screen.
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>

#include "check.hpp"
#include "stone/http.hpp"
#include "stone/runtime.hpp"

using namespace stone;
namespace fs = std::filesystem;

namespace {

struct TempDir {
    fs::path path = make_temp_dir("mindstone-file");
    ~TempDir() { fs::remove_all(path); }
};

void write(const fs::path& p, const std::string& text) {
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << text;
}

std::string read(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), {});
}

// Runs a script without a screen; `dir/game` has its files and `dir/work` is
// the folder it works in.
struct Run {
    std::string out, err;
    int code = 0;
    std::unique_ptr<Runtime> rt;
};

Run run(const TempDir& dir, const std::string& src, Runtime::Options o = {}, bool own = false) {
    Run r;
    std::ostringstream err;
    write(dir.path / "game/main.ss", src);
    fs::create_directories(dir.path / "work");
    if (own) o.storage_dir = (dir.path / "data").string();
    else if (!o.files) o.files_dir = (dir.path / "work").string();
    o.text_out = [&r](const std::string& line) { r.out += line + "\n"; };
    r.rt = std::make_unique<Runtime>(o);
    const std::string file = (dir.path / "game/main.ss").string();
    Diagnostics d(file);
    CHECK(r.rt->load_file(file, d));
    r.code = r.rt->run_text(err);
    r.err = err.str();
    return r;
}

void text_programs() {
    TempDir dir;
    Runtime::Options o;
    o.args = {"um", "dois três", "-x"};
    Run r = run(dir, ">@sys.args.Count()@\nfor a : sys.args\n  >[@a@]\n", o);
    CHECK_EQ(r.out, std::string("3\n[um]\n[dois três]\n[-x]\n"));
    CHECK_EQ(r.code, 0);
    CHECK_EQ(run(dir, ">@sys.args.Count()@\n").out, std::string("0\n"));

    // The same line that a game draws somewhere, without the place and the color.
    CHECK_EQ(run(dir, ">`3,4,#red,a,b\n>c0,0,c\n>`1,2,#titulo\n>d\\ne\nequip espada\n").out, std::string("a,b\nc\n#titulo\nd\ne\n"));
    // It ends by itself, and an error is the exit code.
    r = run(dir, "var n = 0\nn++\n>@n@\n>@file.Size(\"falta\")@\n");
    CHECK_EQ(r.out, std::string("1\n"));
    CHECK_EQ(r.code, 1);
    CHECK(r.err.find("main.ss:4") != std::string::npos);
}

// With requests on their way it goes on, until the last answer was seen.
void waits_for_the_network() {
    TempDir dir;
    std::string out;
    std::ostringstream err;
    Runtime::Options o;
    o.text_out = [&out](const std::string& line) { out += line + "\n"; };
    Runtime rt(o);
    rt.set_network(true);
    rt.config().fps = 240;
    int frames = 0;
    rt.serve_http = [&] {
        HttpRequest q;
        if (++frames == 3) CHECK(rt.http()->take(q));
        if (frames == 3) rt.http()->finish(q.id, {200, {}, "chegou", ""});
    };
    Diagnostics d("x.ss");
    CHECK(rt.load_text("x.ss", "var r\n?loc.begin\n  r = http.Get(\"https://a.b/\")\n?r.done\n  >@r.text@\n", d));
    CHECK_EQ(rt.run_text(err), 0);
    CHECK_EQ(out, std::string("chegou\n"));
    CHECK_EQ(frames, 4);
}

void writes_and_reads() {
    TempDir dir;
    const fs::path work = dir.path / "work";
    Run r = run(dir,
                "file.Write(\"a.txt\", \"um\")\nfile.Append(\"a.txt\", \" dois\")\nfile.Append(\"x/y/b.txt\", 3)\n"
                ">@file.Read(\"a.txt\")@ @file.Read(\"x/y/b.txt\")@ @file.Size(\"a.txt\")@ @file.Exists(\"x/y/b.txt\")@\n"
                "file.Write(\"a.txt\", \"novo\")\n>@file.Read(\"a.txt\")@\n");
    CHECK_EQ(r.err, std::string());
    CHECK_EQ(r.out, std::string("um dois 3 7 true\nnovo\n"));
    CHECK_EQ(read(work / "a.txt"), std::string("novo"));
    CHECK_EQ(std::distance(fs::directory_iterator(work), fs::directory_iterator{}), 2);  // nothing left aside

    // The person's own files: not the ones with a name like the one used aside.
    write(work / "a.txt.tmp", "meu");
    run(dir, "file.Write(\"a.txt\", \"outra vez\")\n");
    CHECK_EQ(read(work / "a.txt.tmp"), std::string("meu"));
#ifndef _WIN32
    fs::permissions(work / "a.txt", fs::perms::owner_all);
    run(dir, "file.Write(\"a.txt\", \"programa\")\n");
    CHECK(fs::status(work / "a.txt").permissions() == fs::perms::owner_all);
#endif

    CHECK_EQ(run(dir, ">@file.Read(\"falta\") = null@ @file.Read(\"x\") = null@\n").out, std::string("true true\n"));

    // Not a place for a file, or a file as big as the memory.
    CHECK(run(dir, "file.Write(\"x\", \"a\")\n").err.find("could not write 'x'") != std::string::npos);
    CHECK(run(dir, "file.Append(\"x\", \"a\")\n").err.find("could not write 'x'") != std::string::npos);
    CHECK(run(dir, "file.Write(\"a.txt/b\", \"a\")\n").err.find("could not write") != std::string::npos);
    write(work / "grande", "");
    fs::resize_file(work / "grande", (16 << 20) + 1);
    CHECK(run(dir, "var a = file.Read(\"grande\")\n").err.find("more than 16 MB") != std::string::npos);
    CHECK_EQ(run(dir, ">@file.Size(\"grande\")@\n").out, std::string("16777217\n"));
}

void folders() {
    TempDir dir;
    const fs::path work = dir.path / "work";
    write(work / "b.txt", "b");
    write(work / "a.txt", "a");
    write(work / "sub/c.txt", "c");
    const std::string list = "func L(p)\n  return string.Join(\" \", file.List(p))\n";
    Run r = run(dir, list + ">@string.Join(\" \", file.List())@|@L(\"\")@|@L(\"sub\")@|@L(\"falta\")@|@L(\"a.txt\")@\n"
                             ">@file.IsFolder(\"sub\")@ @file.IsFolder(\"a.txt\")@ @file.IsFolder(\"falta\")@ @file.Exists(\"sub\")@\n"
                             "file.MakeFolder(\"n/m\")\nfile.MakeFolder(\"n/m\")\n>@L(\"n\")@\n");
    CHECK_EQ(r.err, std::string());
    CHECK_EQ(r.out, std::string("a.txt b.txt sub/|a.txt b.txt sub/|c.txt||\ntrue false false false\nm/\n"));
    CHECK(run(dir, "file.MakeFolder(\"a.txt\")\n").err.find("could not make 'a.txt'") != std::string::npos);

    // Copies and moves do not replace, and a folder does not go into itself.
    r = run(dir, list + ">@file.Copy(\"a.txt\", \"b.txt\")@ @file.Copy(\"a.txt\", \"z/a.txt\")@ @file.Copy(\"sub\", \"sub2\")@ "
                        "@file.Copy(\"sub\", \"sub/dentro\")@ @file.Copy(\"falta\", \"q\")@\n"
                        ">@file.Move(\"a.txt\", \"b.txt\")@ @file.Move(\"a.txt\", \"k/a2.txt\")@ @file.Move(\"sub\", \"sub/dentro\")@ "
                        "@file.Move(\"falta\", \"q\")@\n>@L(\"\")@|@L(\"sub\")@|@L(\"sub2\")@|@L(\"k\")@|@L(\"z\")@\n");
    CHECK_EQ(r.err, std::string());
    CHECK_EQ(r.out, std::string("false true true false false\nfalse true false false\n"
                                "b.txt k/ n/ sub/ sub2/ z/|c.txt|c.txt|a2.txt|a.txt\n"));
    CHECK_EQ(read(work / "b.txt"), std::string("b"));

    // A full folder goes only when the script says so.
    r = run(dir, list + ">@file.Delete(\"sub\")@ @file.Delete(\"n/m\")@ @file.Delete(\"b.txt\")@ @file.Delete(\"b.txt\")@ "
                        "@file.Delete(\"sub2\", true)@\n>@L(\"\")@\n");
    CHECK_EQ(r.out, std::string("false true true false true\nk/ n/ sub/ z/\n"));
}

void stays_inside() {
    TempDir dir;
    write(dir.path / "segredo.txt", "s");
    for (const char* bad : {"../segredo.txt", "/etc/passwd", "", ".", "a/../../segredo.txt", "a\\b", "c:/x", "a//b", ".. /x", ".../x"}) {
        for (const char* use : {"file.Read(p)", "file.Write(p, \"x\")", "file.Delete(p, true)", "file.Copy(p, \"ok\")", "file.Move(\"ok\", p)", "file.MakeFolder(p)"}) {
            const Run r = run(dir, "var p = \"" + std::string(bad) + "\"\nvar r = " + use + "\n");
            CHECK(r.err.find("is not a path inside") != std::string::npos);
        }
    }
    // A zero ends a name for the system: "..\0" would be "..".
    CHECK(run(dir, "var p = lua.Eval(\"'..\\\\0/segredo.txt'\")\n>@file.Read(p)@\n").err.find("is not a path inside") != std::string::npos);
    CHECK_EQ(read(dir.path / "segredo.txt"), std::string("s"));
#ifndef _WIN32
    const fs::path work = dir.path / "work";
    write(dir.path / "fora/f.txt", "f");
    fs::create_directory_symlink(dir.path / "fora", work / "link");
    fs::create_symlink(dir.path / "segredo.txt", work / "s.txt");
    fs::create_directory_symlink(work, work / "volta");
    for (const char* use : {"file.Read(\"link/f.txt\")", "file.Read(\"s.txt\")", "file.Write(\"link/f.txt\", \"x\")", "file.Write(\"link/novo/f.txt\", \"x\")",
                            "file.Append(\"s.txt\", \"x\")", "file.Delete(\"link/f.txt\")", "file.Copy(\"s.txt\", \"q\")", "file.List(\"link\")",
                            "file.Size(\"s.txt\")", "file.Modified(\"s.txt\")", "file.MakeFolder(\"link/n\")", "file.Move(\"link/f.txt\", \"q\")"}) {
        const Run r = run(dir, "var r = " + std::string(use) + "\n");
        if (r.err.find("leads out of the folder") == std::string::npos) std::cerr << use << ": " << r.err << "\n";
        CHECK(r.err.find("leads out of the folder") != std::string::npos);
    }
    CHECK_EQ(read(dir.path / "fora/f.txt"), std::string("f"));
    CHECK_EQ(read(dir.path / "segredo.txt"), std::string("s"));
    // Nor by the file that a write leaves aside for a moment.
    fs::create_symlink(dir.path / "segredo.txt", work / "n.txt.mindstone-tmp");
    run(dir, "file.Write(\"n.txt\", \"novo\")\n");
    CHECK_EQ(read(dir.path / "segredo.txt"), std::string("s"));
    CHECK_EQ(read(work / "n.txt"), std::string("novo"));
    // A copy takes the links as links; the links themselves can go, and what they point to stays.
    write(work / "pasta/a", "a");
    fs::create_directory_symlink(dir.path / "fora", work / "pasta/l");
    const Run r = run(dir, ">@file.Copy(\"pasta\", \"pasta2\")@ @file.Delete(\"pasta\", true)@ @file.Delete(\"link\", true)@ @file.Delete(\"s.txt\")@\n");
    CHECK_EQ(r.out, std::string("true true true true\n"));
    CHECK(fs::is_symlink(work / "pasta2/l"));
    CHECK(fs::exists(dir.path / "fora/f.txt") && fs::exists(dir.path / "segredo.txt"));
#endif
}

// What comes with the program, or was downloaded, is read and copied, never changed.
void files_of_the_program() {
    TempDir dir;
    write(dir.path / "game/modelo.txt", "modelo");
    Run r = run(dir, ">@file.Read(\"modelo.txt\")@ @file.Delete(\"modelo.txt\")@ @file.Copy(\"modelo.txt\", \"meu.txt\")@ @file.Read(\"meu.txt\")@\n"
                     "file.Write(\"modelo.txt\", \"meu\")\n>@file.Read(\"modelo.txt\")@ @file.Delete(\"modelo.txt\")@ @file.Read(\"modelo.txt\")@\n", {}, true);
    CHECK_EQ(r.err, std::string());
    CHECK_EQ(r.out, std::string("modelo false true modelo\nmeu true modelo\n"));
    CHECK_EQ(read(dir.path / "game/modelo.txt"), std::string("modelo"));
    // Without a folder given, in the program's own data.
    CHECK(fs::exists(dir.path / "data/files"));

    Runtime::Options packed;
    packed.files = std::make_shared<const std::map<std::string, std::string>>(std::map<std::string, std::string>{{"d/a.bin", std::string("a\0\r", 3)}});
    std::string out;
    std::ostringstream err;
    packed.text_out = [&out](const std::string& line) { out += line + "\n"; };
    packed.storage_dir = (dir.path / "jogo").string();
    Runtime rt(packed);
    Diagnostics d("main.ss");
    CHECK(rt.load_text("bundle:/main.ss", ">@file.Size(\"d/a.bin\")@ @file.Copy(\"d/a.bin\", \"b.bin\")@ @file.Size(\"b.bin\")@\n", d));
    CHECK_EQ(rt.run_text(err), 0);
    CHECK_EQ(out, std::string("3 true 3\n"));
    CHECK_EQ(read(dir.path / "jogo/files/b.bin"), std::string("a\0\r", 3));

    // --no-storage: nowhere to write, and reading still works.
    packed.storage_dir.clear();
    out.clear();
    Runtime none(packed);
    CHECK(none.load_text("bundle:/main.ss", ">@file.Exists(\"d/a.bin\")@ @file.List().Count()@ @file.Delete(\"a\")@\nfile.Write(\"a\", \"b\")\n", d));
    CHECK_EQ(none.run_text(err), 1);
    CHECK_EQ(out, std::string("true 0 false\n"));
    CHECK(err.str().find("has no folder for its files") != std::string::npos);
}

void times_and_exports() {
    TempDir dir;
    write(dir.path / "work/a.csv", "1,2");
    Run r = run(dir, "var m = file.Modified(\"a.csv\")\nvar a = time.year\n>@string.Size(m)@ @string.Sub(m, 0, 4) = a@\n>@file.Export(\"a.csv\")@\n");
    CHECK_EQ(r.err, std::string());
    CHECK_EQ(r.out, std::string("19 true\nfalse\n"));
    CHECK(run(dir, "var m = file.Modified(\"nada\")\n").err.find("'nada' not found") != std::string::npos);

    Runtime::Options o;
    o.files_dir = (dir.path / "work").string();
    Runtime rt(o);
    rt.set_export(true);
    Diagnostics d("x.ss");
    CHECK(rt.load_text("x.ss", "file.Write(\"p/b.txt\", \"oi\")\nvar ok = file.Export(\"p/b.txt\")\n", d));
    rt.step();
    std::string name, bytes;
    CHECK(rt.take_export(name, bytes));
    CHECK_EQ(name + "=" + bytes, std::string("b.txt=oi"));
}

// A stage of the ui is a sample: it gets neither the arguments nor the files.
void stages_get_nothing() {
    TempDir dir;
    Runtime::Options o;
    o.args = {"a"};
    o.files_dir = dir.path.string();
    Runtime rt(o);
    Diagnostics d("x.ss");
    write(dir.path / "cena.ss", "file.Write(\"novo\", \"x\")\n");
    CHECK(rt.load_text("x.ss", "?loc.begin\n  var c = ui.AddStage(file.Read(\"cena.ss\"))\n  c.w = 20\n  c.h = 5\n", d));
    for (int i = 0; i < 3; ++i) rt.step();
    CHECK(!fs::exists(dir.path / "novo"));
}

} // namespace

int main() {
    text_programs();
    waits_for_the_network();
    writes_and_reads();
    folders();
    stays_inside();
    files_of_the_program();
    times_and_exports();
    stages_get_nothing();
    return finish("file");
}
