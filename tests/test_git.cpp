// The history of a project (stone/git.hpp). With "--with GIT", the checks
// that need git itself: each side reads what the other wrote.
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

}  // namespace

int main(int argc, char** argv) {
    const bool interop = argc == 3 && std::string(argv[1]) == "--with";
    g_root = fs::canonical(make_temp_dir("mindstone-git"));
    if (interop) {
        g_git = argv[2];
        git_reads_what_we_write();
        we_read_what_git_writes();
    } else {
        new_repository_lists_every_file();
        commit_takes_only_the_chosen_files();
        log_is_newest_first_and_pages();
        nothing_chosen_or_no_message_is_refused();
        links_stay_out();
        a_repository_inside_is_refused();
    }
    fs::remove_all(g_root);
    return finish(interop ? "git_interop" : "git");
}
