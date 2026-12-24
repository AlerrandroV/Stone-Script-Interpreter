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
    CHECK_EQ(numbers, std::string("-1:-1 1:1 2:-1 -1:2 "));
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

void checkout_does_not_follow_links() {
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
    OK(git::checkout(dir.string(), first, g_error));
    for (const char* f : {"a.ss", "c.ss", "d.ss"}) CHECK_EQ(read(out / f), std::string("de fora"));
    CHECK_EQ(read(dir / "a.ss") + read(dir / "sub/x/c.ss"), std::string("11"));
    CHECK(!fs::is_symlink(dir / "a.ss"));
    CHECK(fs::is_symlink(dir / "outro"));  // in no version: it stays
}

void checkout_matches_the_version() {
    const fs::path dir = project("checkout");
    write(dir / ".gitignore", "*.log\n");
    write(dir / "a.ss", "1"), write(dir / "b.ss", "1"), write(dir / "x.log", "fica");
    const std::string first = save(dir, "Primeira");
    write(dir / "a.ss", "2"), write(dir / "sub/c.ss", "1"), fs::remove(dir / "b.ss");
    const std::string second = save(dir, "Segunda");
    write(dir / "solto.ss", "fica");
    OK(git::checkout(dir.string(), first, g_error));
    CHECK_EQ(read(dir / "a.ss") + read(dir / "b.ss") + read(dir / "x.log") + read(dir / "solto.ss"), std::string("11ficafica"));
    CHECK(!fs::exists(dir / "sub/c.ss"));
    CHECK_EQ(log(dir), std::string("Segunda|Primeira"));
    CHECK_EQ(changes(dir), std::string("M a.ss, N b.ss, N solto.ss, D sub/c.ss"));
    save(dir, "Volta");
    CHECK_EQ(changes(dir), std::string(""));
    OK(git::checkout(dir.string(), second, g_error));
    CHECK_EQ(changes(dir), std::string("M a.ss, D b.ss, D solto.ss, N sub/c.ss"));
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
    OK(git::discard(dir.string(), "a.ss", g_error));
    write(dir / ".git/index.lock", "");
    OK(git::checkout(dir.string(), second, g_error));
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
    OK(git::checkout(dir.string(), id, g_error));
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
        CHECK(!git::checkout(dir.string(), first, g_error));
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

void a_link_in_a_version_is_not_made() {
    const fs::path dir = fresh("pclink"), out = fresh("pclink-out");
    write(out / "a.ss", "de fora");
    run_git(dir, "init -q -b main");
    fs::create_directory_symlink(out, dir / "pasta");
    run_git(dir, "add .");
    run_git(dir, "commit -q -m Atalho");
    fs::remove(dir / "pasta");
    write(dir / "pasta/a.ss", "1");
    save(dir, "Pasta");
    std::vector<git::Version> list;
    OK(git::log(dir.string(), "", 5, list, g_error));
    OK(git::checkout(dir.string(), list.at(1).id, g_error));
    CHECK(!fs::is_symlink(dir / "pasta"));
    OK(git::checkout(dir.string(), list.at(0).id, g_error));
    CHECK_EQ(read(dir / "pasta/a.ss"), std::string("1"));
    CHECK_EQ(read(out / "a.ss"), std::string("de fora"));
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
        a_link_in_a_version_is_not_made();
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
        checkout_matches_the_version();
        checkout_does_not_follow_links();
        a_forgotten_lock_does_not_block();
        a_full_disk_keeps_everything();
        foreign_repositories_stay_inside();
    }
    fs::remove_all(g_root);
    return finish(interop ? "git_interop" : "git");
}
