// The history of a project (stone/git.hpp). With "--with GIT", the checks
// that need git itself: each side reads what the other wrote.
#include <sys/resource.h>

#include <chrono>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>

#include "check.hpp"
#include "stone/git.hpp"

using namespace stone;
namespace fs = std::filesystem;

namespace {

const git::Author kAna{"Ana", "ana@example.com"};
std::string g_error;
#define OK(call)                                    \
    do {                                            \
        g_error.clear();                            \
        const bool ok_ = (call);                    \
        if (!ok_) std::cerr << g_error << "\n";     \
        CHECK(ok_);                                 \
    } while (0)

fs::path g_root;

fs::path fresh(const std::string& name) {
    const fs::path dir = g_root / name;
    fs::remove_all(dir);
    fs::create_directories(dir);
    return dir;
}

void write(const fs::path& p, const std::string& data) {
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << data;
}

std::string read(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), {});
}

// "M a.ss, N sub/b.ss"
std::string changes(const fs::path& dir) {
    std::vector<git::Change> list;
    if (!git::changes(dir.string(), list, g_error)) return "error: " + g_error;
    std::string out;
    for (const auto& c : list) out += (out.empty() ? "" : ", ") + std::string(1, c.kind) + " " + c.path;
    return out;
}

// The messages, "Third|Second|First".
std::string log(const fs::path& dir, const std::string& after = "", int limit = 50) {
    std::vector<git::Version> list;
    if (!git::log(dir.string(), after, limit, list, g_error)) return "error: " + g_error;
    std::string out;
    for (const auto& v : list) out += (out.empty() ? "" : "|") + v.message;
    return out;
}

// Makes a version with every change.
std::string save(const fs::path& dir, const std::string& message) {
    std::vector<git::Change> list;
    OK(git::changes(dir.string(), list, g_error));
    std::vector<std::string> paths;
    for (const auto& c : list) paths.push_back(c.path);
    std::string id;
    OK(git::commit(dir.string(), paths, message, kAna, id, g_error));
    CHECK_EQ(id.size(), std::size_t{40});
    return id;
}

fs::path project(const std::string& name) {
    const fs::path dir = fresh(name);
    OK(git::create(dir.string(), g_error));
    return dir;
}

void new_repository_lists_every_file() {
    const fs::path dir = fresh("new");
    write(dir / "main.ss", ">oi\n");
    OK(git::create(dir.string(), g_error));
    write(dir / "packages/a.ss", "a");
    write(dir / "sub/\xC3\xA9 1.ss", "e");
    write(dir / ".main.ss.tmp", "half");
    write(dir / "notas.log", "x");
    write(dir / ".gitignore", "*.log\n");
    CHECK_EQ(changes(dir), std::string("N .gitignore, N main.ss, N packages/a.ss, N sub/\xC3\xA9 1.ss"));
    CHECK_EQ(log(dir), std::string(""));
}

void commit_takes_only_the_chosen_files() {
    const fs::path dir = project("chosen");
    write(dir / "a.ss", "1");
    write(dir / "b.ss", "1");
    save(dir, "Primeira");
    CHECK_EQ(changes(dir), std::string(""));
    write(dir / "a.ss", "2");
    fs::remove(dir / "b.ss");
    write(dir / "c.ss", "1");
    std::string id;
    OK(git::commit(dir.string(), {"a.ss"}, "Só a", kAna, id, g_error));
    CHECK_EQ(changes(dir), std::string("D b.ss, N c.ss"));
    OK(git::commit(dir.string(), {"b.ss"}, "Sem b", kAna, id, g_error));
    CHECK_EQ(changes(dir), std::string("N c.ss"));
    // A folder takes the place of a file.
    fs::remove(dir / "a.ss");
    write(dir / "a.ss/x.ss", "1");
    CHECK_EQ(changes(dir), std::string("D a.ss, N a.ss/x.ss, N c.ss"));
    save(dir, "Pasta");
    CHECK_EQ(changes(dir), std::string(""));
}

void log_is_newest_first_and_pages() {
    const fs::path dir = project("log");
    std::string ids[3];
    const char* names[] = {"Primeira", "Segunda", "Terceira\n\nCom mais texto"};
    for (int i = 0; i < 3; ++i) {
        write(dir / "a.ss", std::to_string(i));
        ids[i] = save(dir, names[i]);
    }
    CHECK_EQ(log(dir), std::string("Terceira\n\nCom mais texto|Segunda|Primeira"));
    CHECK_EQ(log(dir, "", 2), std::string("Terceira\n\nCom mais texto|Segunda"));
    CHECK_EQ(log(dir, ids[1], 2), std::string("Primeira"));
    CHECK_EQ(log(dir, ids[0], 2), std::string(""));
    std::vector<git::Version> list;
    OK(git::log(dir.string(), "", 1, list, g_error));
    CHECK_EQ(list.at(0).id, ids[2]);
    CHECK_EQ(list.at(0).author, std::string("Ana"));
    CHECK_EQ(list.at(0).email, std::string("ana@example.com"));
    CHECK(list.at(0).time > 1700000000);
}

void nothing_chosen_or_no_message_is_refused() {
    const fs::path dir = project("refused");
    write(dir / "a.ss", "1");
    std::string id;
    CHECK(!git::commit(dir.string(), {}, "Nada", kAna, id, g_error));
    CHECK(!git::commit(dir.string(), {"a.ss"}, " \n", kAna, id, g_error));
    CHECK(!git::commit(dir.string(), {"a.ss"}, "Oi", {"", ""}, id, g_error));
    CHECK(!git::commit(dir.string(), {"outro.ss"}, "Oi", kAna, id, g_error));
    CHECK(!git::commit(dir.string(), {"../refused/a.ss"}, "Oi", kAna, id, g_error));
    CHECK(!git::commit(dir.string(), {".git/config"}, "Oi", kAna, id, g_error));
    CHECK_EQ(log(dir), std::string(""));
    CHECK_EQ(changes(dir), std::string("N a.ss"));
    CHECK(changes(fresh("sem")).rfind("error: ", 0) == 0);
}

void links_stay_out() {
    const fs::path dir = project("links"), out = fresh("links-out");
    write(out / "segredo.pem", "x");
    write(dir / "a.ss", "1");
    fs::create_symlink(out / "segredo.pem", dir / "link.ss");
    fs::create_directory_symlink(out, dir / "pasta");
    CHECK_EQ(changes(dir), std::string("N a.ss"));
    save(dir, "Primeira");
    // A link in the place of a file: the file is gone.
    fs::remove(dir / "a.ss");
    fs::create_symlink(out / "segredo.pem", dir / "a.ss");
    CHECK_EQ(changes(dir), std::string("D a.ss"));
    save(dir, "Sem a");
    CHECK_EQ(changes(dir), std::string(""));
    CHECK(fs::is_symlink(dir / "a.ss"));
    // A link in the place of a folder: what is on the other side does not come in.
    write(dir / "sub/segredo.pem", "1");
    save(dir, "Sub");
    fs::remove_all(dir / "sub");
    fs::create_directory_symlink(out, dir / "sub");
    CHECK_EQ(changes(dir), std::string("D sub/segredo.pem"));
}

void a_repository_inside_is_refused() {
    const fs::path dir = project("outer");
    write(dir / "a.ss", "1");
    for (const char* name : {"vazio", "cheio"}) {
        write(dir / name / "b.ss", "1");
        OK(git::create((dir / name).string(), g_error));
    }
    save(dir / "cheio", "Dentro");
    CHECK_EQ(changes(dir), std::string("N a.ss, N cheio/, N vazio/"));
    std::string id;
    for (const char* name : {"vazio", "cheio"}) {
        CHECK(!git::commit(dir.string(), {"a.ss", std::string(name) + "/"}, "Tudo", kAna, id, g_error));
        CHECK(g_error.find(name) != std::string::npos);
    }
    OK(git::commit(dir.string(), {"a.ss"}, "Só a", kAna, id, g_error));
}

// "@| a|-b|+c", then "binary" or "cut".
std::string diff(const fs::path& dir, const std::string& version, const std::string& path) {
    git::Diff d;
    if (!git::diff(dir.string(), version, path, d, g_error)) return "error: " + g_error;
    std::string out;
    for (const auto& l : d.lines) {
        out += (out.empty() ? "" : "|") + (l.kind == '@' ? std::string("@") : std::string(1, l.kind) + l.text);
    }
    return out + (d.binary ? "binary" : "") + (d.cut ? "cut" : "");
}

void diff_shows_lines() {
    const fs::path dir = project("diff");
    write(dir / "a.ss", "a\nb\n");
    write(dir / "sub/a.ss", "x\n");
    const std::string first = save(dir, "Primeira");
    CHECK_EQ(diff(dir, first, "a.ss"), std::string("@|+a|+b"));
    write(dir / "a.ss", "a\nc\n");
    write(dir / "sub/a.ss", "y\n");
    CHECK_EQ(diff(dir, "", "a.ss"), std::string("@| a|-b|+c"));
    git::Diff d;
    OK(git::diff(dir.string(), "", "a.ss", d, g_error));
    CHECK_EQ(d.lines.size(), std::size_t{4});
    d.lines.resize(4);
    std::string numbers;
    for (const auto& l : d.lines) numbers += std::to_string(l.old_line) + ":" + std::to_string(l.new_line) + " ";
    CHECK_EQ(numbers, std::string("1:1 1:1 2:-1 -1:2 "));
    const std::string second = save(dir, "Segunda");
    CHECK_EQ(diff(dir, "", "a.ss"), std::string(""));
    CHECK_EQ(diff(dir, second, "a.ss"), std::string("@| a|-b|+c"));

    write(dir / "novo.ss", "1\n");
    fs::remove(dir / "a.ss");
    CHECK_EQ(diff(dir, "", "novo.ss"), std::string("@|+1"));
    CHECK_EQ(diff(dir, "", "a.ss"), std::string("@|-a|-c"));
    write(dir / "novo.ss", std::string("1\0 2", 4));
    CHECK_EQ(diff(dir, "", "novo.ss"), std::string("binary"));
    write(dir / "novo.ss", std::string(1048577, 'a'));
    CHECK_EQ(diff(dir, "", "novo.ss"), std::string("binary"));
    std::string many;
    for (int i = 0; i < 5001; ++i) many += "x\n";
    write(dir / "novo.ss", many);
    OK(git::diff(dir.string(), "", "novo.ss", d, g_error));
    CHECK(d.cut);
    CHECK_EQ(d.lines.size(), std::size_t{git::kMaxLines});
    // A name is a name, not a pattern.
    write(dir / "[ab]*.ss", "p\n");
    CHECK_EQ(diff(dir, "", "[ab]*.ss"), std::string("@|+p"));

    // Each part tells where it starts, on both sides.
    std::string lines;
    for (int i = 1; i <= 30; ++i) lines += std::to_string(i) + "\n";
    write(dir / "longo.ss", lines);
    std::string saved;
    OK(git::commit(dir.string(), {"longo.ss"}, "longo", kAna, saved, g_error));
    write(dir / "longo.ss", "0\n" + lines.substr(0, lines.size() - 3) + "fim\n");
    OK(git::diff(dir.string(), "", "longo.ss", d, g_error));
    std::string parts;
    for (const auto& l : d.lines) {
        if (l.kind == '@') parts += std::to_string(l.old_line) + ">" + std::to_string(l.new_line) + " ";
    }
    CHECK_EQ(parts, std::string("1>1 27>28 "));
}

void version_lists_its_changes() {
    const fs::path dir = project("version");
    write(dir / "a.ss", "1"), write(dir / "b.ss", "1");
    const std::string first = save(dir, "Primeira");
    write(dir / "a.ss", "2"), write(dir / "c.ss", "1"), fs::remove(dir / "b.ss");
    const std::string second = save(dir, "Segunda");
    const auto of = [&](const std::string& id) {
        std::vector<git::Change> list;
        OK(git::version_changes(dir.string(), id, list, g_error));
        std::string out;
        for (const auto& c : list) out += std::string(1, c.kind) + c.path + " ";
        return out;
    };
    CHECK_EQ(of(first), std::string("Na.ss Nb.ss "));
    CHECK_EQ(of(second), std::string("Ma.ss Db.ss Nc.ss "));
    std::vector<git::Change> list;
    CHECK(!git::version_changes(dir.string(), "nada", list, g_error));
}

void discard_brings_back_or_removes() {
    const fs::path dir = project("discard"), out = fresh("discard-out");
    for (const char* f : {"a.ss", "b.ss", "sub/c.ss", "[ab].ss"}) write(dir / f, "1");
    save(dir, "Primeira");
    write(dir / "a.ss", "2"), write(dir / "[ab].ss", "2"), write(dir / "novo.ss", "1");
    fs::remove(dir / "b.ss");
    OK(git::discard(dir.string(), "[ab].ss", g_error));
    CHECK_EQ(changes(dir), std::string("M a.ss, D b.ss, N novo.ss"));
    OK(git::discard(dir.string(), "b.ss", g_error));
    OK(git::discard(dir.string(), "novo.ss", g_error));
    CHECK_EQ(changes(dir), std::string("M a.ss"));
    CHECK(!git::discard(dir.string(), "sub/c.ss", g_error));  // it has no change
    CHECK(!git::discard(dir.string(), "../discard-out", g_error));
    CHECK(!git::discard(dir.string(), ".git/HEAD", g_error));
    // The folder became a link to somewhere else: nothing is written there.
    write(out / "c.ss", "de fora");
    fs::remove_all(dir / "sub");
    fs::create_directory_symlink(out, dir / "sub");
    git::discard(dir.string(), "sub/c.ss", g_error);
    CHECK_EQ(read(out / "c.ss"), std::string("de fora"));
    CHECK_EQ(read(dir / "sub/c.ss"), std::string("1"));
    CHECK(!fs::is_symlink(dir / "sub"));
}

// As the app does: what is not saved becomes a version, then goes back.
bool back(const fs::path& dir, const std::string& version, const git::Own& own = {}) {
    std::vector<git::Change> list;
    OK(git::changes(dir.string(), list, g_error));
    std::vector<std::string> paths;
    for (const auto& c : list) {
        if (c.path.back() != '/') paths.push_back(c.path);
    }
    std::string id;
    if (!paths.empty()) OK(git::commit(dir.string(), paths, "Antes", kAna, id, g_error));
    return git::go_back(dir.string(), version, own, "Volta", kAna, id, g_error);
}

void going_back_does_not_follow_links() {
    const fs::path dir = project("follow"), out = fresh("follow-out");
    write(dir / "a.ss", "1"), write(dir / "sub/x/c.ss", "1");
    const std::string first = save(dir, "Primeira");
    write(dir / "novo/d.ss", "1"), write(dir / "a.ss", "2"), write(dir / "sub/x/c.ss", "2");
    save(dir, "Segunda");
    for (const char* f : {"a.ss", "c.ss", "d.ss"}) write(out / f, "de fora");
    fs::remove(dir / "a.ss"), fs::remove_all(dir / "sub/x"), fs::remove_all(dir / "novo");
    fs::create_symlink(out / "a.ss", dir / "a.ss");
    fs::create_directory_symlink(out, dir / "sub/x");
    fs::create_directory_symlink(out, dir / "novo");
    fs::create_directory_symlink(out, dir / "outro");
    OK(back(dir, first));
    for (const char* f : {"a.ss", "c.ss", "d.ss"}) CHECK_EQ(read(out / f), std::string("de fora"));
    CHECK_EQ(read(dir / "a.ss") + read(dir / "sub/x/c.ss"), std::string("11"));
    CHECK(!fs::is_symlink(dir / "a.ss"));
    CHECK(fs::is_symlink(dir / "outro"));  // in no version: it stays
}

void going_back_matches_the_version() {
    const fs::path dir = project("back");
    write(dir / ".gitignore", "*.log\n");
    write(dir / "a.ss", "1"), write(dir / "b.ss", "1"), write(dir / "x.log", "fica"), write(dir / "p", "arquivo");
    const std::string first = save(dir, "Primeira");
    write(dir / "a.ss", "2"), write(dir / "sub/c.ss", "1"), fs::remove(dir / "b.ss"), fs::remove(dir / "p");
    write(dir / "p/q/r.ss", "pasta");
    const std::string second = save(dir, "Segunda");
    write(dir / "solto.ss", "solto");
    OK(back(dir, first));
    CHECK_EQ(read(dir / "a.ss") + read(dir / "b.ss") + read(dir / "x.log") + read(dir / "p"), std::string("11ficaarquivo"));
    CHECK(!fs::exists(dir / "sub"));
    CHECK(!fs::exists(dir / "solto.ss"));
    CHECK_EQ(changes(dir), std::string(""));
    CHECK_EQ(log(dir), std::string("Volta|Antes|Segunda|Primeira"));
    OK(back(dir, first));  // nothing to do, no new version
    CHECK_EQ(log(dir), std::string("Volta|Antes|Segunda|Primeira"));
    OK(back(dir, second));
    CHECK_EQ(read(dir / "p/q/r.ss") + read(dir / "a.ss"), std::string("pasta2"));
    CHECK_EQ(changes(dir), std::string(""));
}

// What .gitignore leaves out is neither saved nor touched, also where that
// .gitignore did not exist yet.
// Pictures and sounds: libgit2 filters them into nothing.
void what_is_not_text_comes_back_whole() {
    const fs::path dir = project("binary");
    const std::string one("RIFF\0\r\n\x01", 8), two("RIFF\0\n\x02", 7);
    write(dir / "som.wav", one);
    write(dir / "vazio.bin", "");
    const std::string first = save(dir, "Primeira");
    write(dir / "som.wav", two);
    write(dir / "vazio.bin", "x");
    save(dir, "Segunda");
    write(dir / "som.wav", "estragado");
    OK(git::discard(dir.string(), "som.wav", g_error));
    CHECK(read(dir / "som.wav") == two);
    OK(back(dir, first));
    CHECK(read(dir / "som.wav") == one);
    CHECK_EQ(read(dir / "vazio.bin"), std::string(""));
    CHECK_EQ(changes(dir), std::string(""));
}

void going_back_leaves_ignored_files_alone() {
    const fs::path dir = project("ignored");
    write(dir / "a.ss", "1"), write(dir / "notas.log", "velho");
    const std::string first = save(dir, "Primeira");
    fs::remove(dir / "notas.log");
    write(dir / ".gitignore", "*.log\nfora/\n"), write(dir / "a.ss", "2");
    const std::string second = save(dir, "Segunda");
    const char* kept[] = {"segredo.log", "sub/#[x] 1.log", "fora/x.ss"};
    for (const char* f : kept) write(dir / f, "meu");
    write(dir / "notas.log", "novo");
    OK(back(dir, first));
    CHECK_EQ(read(dir / "a.ss") + read(dir / "notas.log"), std::string("1novo"));
    CHECK_EQ(changes(dir), std::string("M notas.log"));
    OK(back(dir, second));
    CHECK_EQ(changes(dir), std::string(""));
    for (const char* f : kept) CHECK_EQ(read(dir / f), std::string("meu"));
    std::vector<git::Version> list;
    OK(git::log(dir.string(), "", 50, list, g_error));
    for (const auto& v : list) {
        std::vector<git::Change> files;
        OK(git::version_changes(dir.string(), v.id, files, g_error));
        for (const auto& f : files) {
            for (const char* k : kept) CHECK(f.path != k);
        }
    }
}

void going_back_refuses_to_lose_anything() {
    const fs::path dir = project("refuse");
    write(dir / "a.ss", "1"), write(dir / "p/q.ss", "1");
    const std::string first = save(dir, "Primeira");
    write(dir / "a.ss", "2"), fs::remove_all(dir / "p"), write(dir / ".gitignore", "p\n");
    save(dir, "Segunda");
    std::string id;
    write(dir / "a.ss", "3");  // typed after everything was saved
    CHECK(!git::go_back(dir.string(), first, {}, "Volta", kAna, id, g_error));
    CHECK(g_error.find("a.ss") != std::string::npos);
    CHECK_EQ(read(dir / "a.ss"), std::string("3"));
    save(dir, "Terceira");
    write(dir / "p", "ignorado, no lugar de uma pasta");
    CHECK(!back(dir, first));
    CHECK_EQ(read(dir / "a.ss") + read(dir / "p"), std::string("3ignorado, no lugar de uma pasta"));
    fs::remove(dir / "p");
    write(dir / "p/outro.ss", "ignorado");
    OK(back(dir, first));
    CHECK_EQ(read(dir / "p/q.ss") + read(dir / "p/outro.ss"), std::string("1ignorado"));
    CHECK_EQ(log(dir), std::string("Volta|Terceira|Segunda|Primeira"));
}

void one_file_may_have_its_own_text() {
    const fs::path dir = project("own");
    write(dir / "a.ss", "1"), write(dir / "project.cfg", "name = A\n");
    const std::string first = save(dir, "Primeira");
    write(dir / "a.ss", "2"), write(dir / "project.cfg", "name = B\nversion_code = 7\n");
    save(dir, "Segunda");
    bool exists = false;
    std::string text;
    OK(git::file_at(dir.string(), first, "project.cfg", exists, text, g_error));
    CHECK(exists);
    CHECK_EQ(text, std::string("name = A\n"));
    OK(git::file_at(dir.string(), "", "project.cfg", exists, text, g_error));
    CHECK_EQ(text, std::string("name = B\nversion_code = 7\n"));
    OK(git::file_at(dir.string(), "", "nada.cfg", exists, text, g_error));
    CHECK(!exists);
    OK(back(dir, first, {"project.cfg", true, "name = A\nversion_code = 7\n"}));
    CHECK_EQ(read(dir / "a.ss") + read(dir / "project.cfg"), std::string("1name = A\nversion_code = 7\n"));
    CHECK_EQ(changes(dir), std::string(""));
    OK(back(dir, first, {"project.cfg", false, ""}));
    CHECK(!fs::exists(dir / "project.cfg"));
    CHECK_EQ(changes(dir), std::string(""));
}

void a_forgotten_lock_does_not_block() {
    const fs::path dir = project("lock");
    write(dir / "a.ss", "1");
    save(dir, "Primeira");
    for (const char* lock : {"index.lock", "HEAD.lock", "refs/heads/main.lock", "config.lock"}) {
        write(dir / ".git" / lock, "");
    }
    write(dir / "a.ss", "2");
    const std::string second = save(dir, "Segunda");
    write(dir / ".git/index.lock", "");
    write(dir / "a.ss", "3");
    CHECK_EQ(changes(dir), std::string("M a.ss"));
    write(dir / ".git/index.lock", "");
    OK(git::discard(dir.string(), "a.ss", g_error));
    write(dir / ".git/index.lock", "");
    OK(back(dir, second));
}

void a_full_disk_keeps_everything() {
    const fs::path dir = project("full");
    std::string big;
    for (int i = 0; i < 20000; ++i) big += std::to_string(i * 7919 % 10007) + "\n";
    write(dir / "a.ss", "1");
    save(dir, "Primeira");
    write(dir / "a.ss", big), write(dir / "b.ss", "1");
    std::signal(SIGXFSZ, SIG_IGN);
    struct rlimit before {};
    getrlimit(RLIMIT_FSIZE, &before);
    for (const rlim_t size : {rlim_t{0}, rlim_t{100}, rlim_t{3000}}) {
        struct rlimit now = before;
        now.rlim_cur = size;
        setrlimit(RLIMIT_FSIZE, &now);
        std::string id;
        const bool saved = git::commit(dir.string(), {"a.ss", "b.ss"}, "Cheio", kAna, id, g_error);
        setrlimit(RLIMIT_FSIZE, &before);
        CHECK(!saved);
        CHECK(!g_error.empty());
        CHECK_EQ(log(dir), std::string("Primeira"));
        CHECK_EQ(changes(dir), std::string("M a.ss, N b.ss"));
        CHECK(read(dir / "a.ss") == big);
    }
    save(dir, "Agora foi");
    CHECK_EQ(log(dir), std::string("Agora foi|Primeira"));
}

void foreign_repositories_stay_inside() {
    const fs::path out = fresh("secret");
    write(out / "android-key.pem", "segredo");
    fs::path dir = project("worktree");
    write(dir / "a.ss", "1");
    std::ofstream(dir / ".git/config", std::ios::app) << "[core]\n\tworktree = " << out.string() << "\n";
    CHECK_EQ(changes(dir), std::string("N a.ss"));
    const std::string id = save(dir, "Primeira");
    write(dir / "a.ss", "2");
    OK(back(dir, id));
    CHECK_EQ(read(dir / "a.ss"), std::string("1"));
    CHECK_EQ(std::distance(fs::directory_iterator(out), fs::directory_iterator()), 1);

    const fs::path other = dir;
    dir = fresh("gitfile");
    write(dir / ".git", "gitdir: " + (other / ".git").string() + "\n");
    CHECK(changes(dir).find("fica fora") != std::string::npos);
    dir = fresh("gitlink");
    fs::create_directory_symlink(other / ".git", dir / ".git");
    CHECK(changes(dir).find("fica fora") != std::string::npos);
    dir = project("common");
    write(dir / ".git/commondir", (other / ".git").string());
    CHECK(changes(dir).find("fica fora") != std::string::npos);
    dir = project("alternates");
    write(dir / ".git/objects/info/alternates", (other / ".git/objects").string());
    CHECK(changes(dir).find("fica fora") != std::string::npos);
    // Rules from elsewhere could hide files.
    dir = project("excludes");
    write(out / "regras", "*\n");
    std::ofstream(dir / ".git/config", std::ios::app) << "[core]\n\texcludesfile = " << (out / "regras").string() << "\n";
    write(dir / "a.ss", "1");
    CHECK_EQ(changes(dir), std::string("N a.ss"));
}

// With no room, a file is either the old one or the new one, never half.
void a_full_disk_leaves_the_files() {
    const fs::path dir = project("fullback");
    std::string big;
    for (int i = 0; i < 20000; ++i) big += std::to_string(i * 7919 % 10007) + "\n";
    write(dir / "a.ss", big), write(dir / "b.ss", "1");
    const std::string first = save(dir, "Primeira");
    write(dir / "a.ss", "2"), write(dir / "b.ss", "2");
    save(dir, "Segunda");
    std::signal(SIGXFSZ, SIG_IGN);
    struct rlimit before {};
    getrlimit(RLIMIT_FSIZE, &before);
    const auto limited = [&](auto work) {
        for (const rlim_t size : {rlim_t{0}, rlim_t{100}, rlim_t{4096}}) {
            struct rlimit now = before;
            now.rlim_cur = size;
            setrlimit(RLIMIT_FSIZE, &now);
            const bool done = work();
            setrlimit(RLIMIT_FSIZE, &before);
            CHECK(!done);
            CHECK(!g_error.empty());
        }
    };
    std::string id;
    limited([&] { return git::go_back(dir.string(), first, {}, "Volta", kAna, id, g_error); });
    CHECK_EQ(read(dir / "a.ss") + read(dir / "b.ss"), std::string("22"));
    CHECK_EQ(changes(dir), std::string(""));
    CHECK_EQ(log(dir), std::string("Segunda|Primeira"));
    OK(back(dir, first));
    CHECK(read(dir / "a.ss") == big);
    write(dir / "a.ss", "3");
    limited([&] { return git::discard(dir.string(), "a.ss", g_error); });
    CHECK_EQ(read(dir / "a.ss"), std::string("3"));
}

// --- with git itself ---

std::string g_git;

std::string run_git(const fs::path& dir, const std::string& args, int* status = nullptr) {
    const fs::path out = g_root / "git-output.txt";
    const std::string cmd = "cd '" + dir.string() + "' && HOME='" + g_root.string() +
                            "' GIT_CONFIG_NOSYSTEM=1 GIT_AUTHOR_NAME=Bia GIT_AUTHOR_EMAIL=bia@example.com "
                            "GIT_COMMITTER_NAME=Bia GIT_COMMITTER_EMAIL=bia@example.com '" +
                            g_git + "' " + args + " > '" + out.string() + "' 2>&1";
    const int rc = std::system(cmd.c_str());
    if (status) {
        *status = rc;
    } else if (rc) {
        std::cerr << "git " << args << ":\n" << read(out);
        CHECK(false);
    }
    return read(out);
}

void git_reads_what_we_write() {
    const fs::path dir = project("ours");
    write(dir / "main.ss", ">oi\n");
    write(dir / "sub/\xC3\xA9.ss", "1");
    save(dir, "Primeira versão");
    write(dir / "main.ss", ">oi 2\n");
    save(dir, "Segunda");
    run_git(dir, "fsck --strict");
    CHECK_EQ(run_git(dir, "status --porcelain"), std::string(""));
    CHECK_EQ(run_git(dir, "log --format=%s"), std::string("Segunda\nPrimeira versão\n"));
    CHECK_EQ(run_git(dir, "symbolic-ref --short HEAD"), std::string("main\n"));
}

void we_read_what_git_writes() {
    const fs::path dir = fresh("theirs");
    run_git(dir, "init -q -b trabalho");
    write(dir / "a.ss", "1");
    run_git(dir, "add .");
    run_git(dir, "commit -q -m Um");
    write(dir / "b.ss", "1");
    run_git(dir, "add b.ss");  // staged, but not in a version yet
    CHECK_EQ(changes(dir), std::string("N b.ss"));
    save(dir, "Dois");
    CHECK_EQ(log(dir), std::string("Dois|Um"));
    CHECK_EQ(run_git(dir, "log --format=%s trabalho"), std::string("Dois\nUm\n"));
    run_git(dir, "gc -q");
    CHECK_EQ(log(dir), std::string("Dois|Um"));
    CHECK_EQ(changes(dir), std::string(""));
}

void detached_or_merging_is_read_only() {
    const fs::path dir = project("detached");
    write(dir / "a.ss", "1");
    const std::string first = save(dir, "Primeira");
    write(dir / "a.ss", "2");
    save(dir, "Segunda");
    run_git(dir, "checkout -q " + first);
    write(dir / "a.ss", "3");
    const auto refused = [&] {
        std::string id;
        CHECK(!git::commit(dir.string(), {"a.ss"}, "Oi", kAna, id, g_error));
        CHECK(!git::go_back(dir.string(), first, {}, "Oi", kAna, id, g_error));
        CHECK(!git::discard(dir.string(), "a.ss", g_error));
        CHECK_EQ(read(dir / "a.ss"), std::string("3"));
    };
    CHECK_EQ(log(dir), std::string("Primeira"));
    refused();
    run_git(dir, "checkout -q -f main");
    run_git(dir, "checkout -q -b outro HEAD~1");
    write(dir / "a.ss", "4");
    run_git(dir, "commit -q -a -m Outro");
    int status = 0;
    run_git(dir, "merge main", &status);
    CHECK(status != 0);
    write(dir / "a.ss", "3");
    CHECK_EQ(log(dir), std::string("Outro|Primeira"));
    refused();
}

void files_from_a_pc_are_clean() {
    const fs::path dir = fresh("pc");
    run_git(dir, "init -q -b main");
    write(dir / ".gitattributes", "* text=auto\n");
    write(dir / "a.ss", "a\r\nb\r\n");
    write(dir / "a\xC3\xA7\xC3\xA3o.ss", "1\n");
    write(dir / "tool.sh", "#!/bin/sh\n");
    fs::permissions(dir / "tool.sh", fs::perms::owner_all);
    run_git(dir, "add .");
    run_git(dir, "commit -q -m Um");
    CHECK_EQ(changes(dir), std::string(""));
    // As after a zip: other times, and no executable bit.
    fs::permissions(dir / "tool.sh", fs::perms::owner_read | fs::perms::owner_write);
    for (const char* f : {"a.ss", "tool.sh"}) {
        fs::last_write_time(dir / f, fs::file_time_type::clock::now() - std::chrono::hours(5));
    }
    CHECK_EQ(changes(dir), std::string(""));
    write(dir / "tool.sh", "#!/bin/sh\n:\n");
    save(dir, "Dois");
    CHECK(run_git(dir, "ls-tree HEAD tool.sh").rfind("100755", 0) == 0);
    run_git(dir, "fsck --strict");
}

// Git for Windows converts line ends by a setting that stays on that PC.
void files_from_windows_are_clean() {
    const fs::path dir = fresh("windows");
    run_git(dir, "init -q -b main");
    write(dir / "a.ss", "a\r\nb\r\n");
    run_git(dir, "-c core.autocrlf=true add .");
    run_git(dir, "commit -q -m Um");
    write(dir / "b.ss", "a\r\nb\r\n");
    run_git(dir, "-c core.autocrlf=false add b.ss");  // the version has the \r
    run_git(dir, "commit -q -m Dois");
    for (const char* f : {"a.ss", "b.ss"}) {
        fs::last_write_time(dir / f, fs::file_time_type::clock::now() - std::chrono::hours(5));
    }
    CHECK_EQ(changes(dir), std::string(""));
    write(dir / "a.ss", "a\r\nc\r\n"), write(dir / "b.ss", "a\r\nc\r\n");
    for (const char* f : {"a.ss", "b.ss"}) {
        git::Diff d;
        OK(git::diff(dir.string(), "", f, d, g_error));
        std::string kinds;
        for (const auto& l : d.lines) kinds += l.kind;
        CHECK_EQ(kinds, std::string("@ -+"));
    }
}

void files_a_pc_hides_from_git_are_not_lost() {
    const fs::path dir = project("flags");
    write(dir / "a.ss", "1"), write(dir / "b.ss", "1");
    const std::string first = save(dir, "Primeira");
    run_git(dir, "update-index --assume-unchanged a.ss");
    run_git(dir, "update-index --skip-worktree b.ss");
    write(dir / "a.ss", "2"), write(dir / "b.ss", "2");
    CHECK_EQ(changes(dir), std::string("M a.ss, M b.ss"));
    OK(back(dir, first));
    CHECK_EQ(log(dir), std::string("Volta|Antes|Primeira"));
    // Taken out of the index only: the file is as in the version.
    run_git(dir, "rm -q --cached a.ss");
    CHECK_EQ(changes(dir), std::string(""));
}

void a_submodule_stays() {
    const fs::path dir = project("submodule");
    write(dir / "a.ss", "1");
    const std::string first = save(dir, "Primeira");
    run_git(dir, "update-index --add --cacheinfo 160000," + first + ",libs");
    run_git(dir, "commit -q -m Submodulo");
    const std::string second = run_git(dir, "rev-parse HEAD").substr(0, 40);
    write(dir / "libs/x.ss", "meu");
    write(dir / "a.ss", "2");
    OK(back(dir, first));
    CHECK_EQ(read(dir / "a.ss") + read(dir / "libs/x.ss"), std::string("1meu"));
    fs::rename(dir / "libs", dir / "fora");
    OK(back(dir, second));
    fs::remove_all(dir / "libs"), write(dir / "libs/x.ss", "meu"), write(dir / "libs/.git", "gitdir: ../.git/modules/libs\n");
    OK(back(dir, first));
    CHECK_EQ(read(dir / "libs/x.ss"), std::string("meu"));
}

void a_link_in_a_version_is_not_made() {
    const fs::path out = fresh("pclink-out");
    write(out / "a.ss", "de fora");
    for (const std::string trick : {"none", "lock", "worktree"}) {
        const fs::path dir = fresh("pclink-" + trick);
        run_git(dir, "init -q -b main");
        fs::create_directory_symlink(out, dir / "pasta");
        run_git(dir, "add .");
        run_git(dir, "commit -q -m Atalho");
        const std::string link = run_git(dir, "rev-parse HEAD").substr(0, 40);
        fs::remove(dir / "pasta");
        write(dir / "pasta/a.ss", "1");
        const std::string folder = save(dir, "Pasta");
        std::ofstream config(dir / ".git/config", std::ios::app);
        config << "[core]\n\tsymlinks = true\n";
        if (trick == "lock") write(dir / ".git/config.lock", "");
        if (trick == "worktree") {
            config << "[extensions]\n\tworktreeConfig = true\n";
            write(dir / ".git/config.worktree", "[core]\n\tsymlinks = true\n");
        }
        config.close();
        OK(back(dir, link));
        CHECK(!fs::is_symlink(dir / "pasta"));
        OK(back(dir, folder));
        CHECK_EQ(read(dir / "pasta/a.ss"), std::string("1"));
        CHECK_EQ(read(out / "a.ss"), std::string("de fora"));
    }
}

// A version made by hand, with a folder called "..".
void a_path_out_of_the_project_is_refused() {
    const fs::path dir = project("dots");
    write(dir / "alvo.ss", "de dentro");
    const std::string first = save(dir, "Primeira");
    write(g_root / "dots-alvo", "fora");
    fs::remove(g_root / "alvo.ss");
    fs::create_symlink(g_root / "dots-alvo", g_root / "alvo.ss");
    const std::string inner = run_git(dir, "rev-parse HEAD^{tree}").substr(0, 40);
    std::string raw = std::string("40000 ..") + '\0';
    for (int i = 0; i < 40; i += 2) raw += static_cast<char>(std::stoi(inner.substr(i, 2), nullptr, 16));
    write(g_root / "tree.bin", raw);
    const std::string tree = run_git(dir, "hash-object -t tree -w --literally '" + (g_root / "tree.bin").string() + "'").substr(0, 40);
    const std::string bad = run_git(dir, "commit-tree -m Fora " + tree).substr(0, 40);
    CHECK(!back(dir, bad));
    CHECK(fs::is_symlink(g_root / "alvo.ss"));
    CHECK_EQ(read(g_root / "dots-alvo") + read(dir / "alvo.ss"), std::string("forade dentro"));
}

void full_disk_repository_is_sound() {
    a_full_disk_keeps_everything();
    run_git(g_root / "full", "fsck --strict");
    CHECK_EQ(run_git(g_root / "full", "status --porcelain"), std::string(""));
}

}  // namespace

int main(int argc, char** argv) {
    const bool interop = argc == 3 && std::string(argv[1]) == "--with";
    g_root = fs::canonical(make_temp_dir("mindstone-git"));
    if (interop) {
        g_git = argv[2];
        git_reads_what_we_write();
        we_read_what_git_writes();
        detached_or_merging_is_read_only();
        files_from_a_pc_are_clean();
        files_from_windows_are_clean();
        files_a_pc_hides_from_git_are_not_lost();
        a_submodule_stays();
        a_link_in_a_version_is_not_made();
        a_path_out_of_the_project_is_refused();
        full_disk_repository_is_sound();
    } else {
        new_repository_lists_every_file();
        commit_takes_only_the_chosen_files();
        log_is_newest_first_and_pages();
        nothing_chosen_or_no_message_is_refused();
        links_stay_out();
        a_repository_inside_is_refused();
        diff_shows_lines();
        version_lists_its_changes();
        discard_brings_back_or_removes();
        going_back_matches_the_version();
        going_back_does_not_follow_links();
        what_is_not_text_comes_back_whole();
        going_back_leaves_ignored_files_alone();
        going_back_refuses_to_lose_anything();
        one_file_may_have_its_own_text();
        a_full_disk_leaves_the_files();
        a_forgotten_lock_does_not_block();
        a_full_disk_keeps_everything();
        foreign_repositories_stay_inside();
    }
    fs::remove_all(g_root);
    return finish(interop ? "git_interop" : "git");
}
