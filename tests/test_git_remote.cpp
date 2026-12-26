// Sending the history of a project elsewhere and getting it back
// (stone/git.hpp). Git itself, given in the command line, is the other side:
// `--stateless-rpc` is what a site runs behind HTTPS.
#include <sys/resource.h>

#include <algorithm>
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
const git::Progress kQuiet = [](std::int64_t, std::int64_t) { return true; };
const std::string kUrl = "https://github.com/ana/jogo";
std::string g_error, g_git;
fs::path g_root;

#define OK(call)                                    \
    do {                                            \
        g_error.clear();                            \
        const bool ok_ = (call);                    \
        if (!ok_) std::cerr << g_error << "\n";     \
        CHECK(ok_);                                 \
    } while (0)

// It fails, and says so with `text`.
#define REFUSED(call, text)                                                          \
    do {                                                                             \
        g_error.clear();                                                             \
        CHECK(!(call));                                                              \
        if (g_error.find(text) == std::string::npos) CHECK_EQ(g_error, std::string(text)); \
    } while (0)

fs::path fresh(const std::string& name) {
    const fs::path dir = g_root / name;
    fs::remove_all(dir);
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

// For the class below, which has a write and a read of its own.
void put(const fs::path& p, const std::string& data) { write(p, data); }
std::string get(const fs::path& p) { return read(p); }

int run(const std::string& command) { return std::system(command.c_str()); }

// git in a folder, as a person on a PC.
std::string on_pc(const fs::path& dir, const std::string& args) {
    const fs::path out = g_root / "out.txt";
    const int code = run("GIT_AUTHOR_DATE=2026-01-02T03:04:05Z GIT_COMMITTER_DATE=2026-01-02T03:04:05Z '" + g_git + "' -C '" +
                         dir.string() + "' -c user.name=Bia -c user.email=bia@example.com -c init.defaultBranch=main " + args +
                         " >'" + out.string() + "' 2>&1");
    std::string text = read(out);
    if (code) std::cerr << "git " << args << ": " << text << "\n";
    CHECK_EQ(code, 0);
    while (!text.empty() && text.back() == '\n') text.pop_back();
    return text;
}

// The site, with one repository.
class Site : public git::Http {
public:
    explicit Site(const std::string& name, const std::string& branch = "main") : repo(fresh(name + ".git")) {
        fs::create_directories(repo);
        on_pc(repo, "init -q --bare -b " + branch);
    }

    bool open(const std::string& url, const std::string& type, std::string& error) override {
        requests.push_back((type.empty() ? "GET " : "POST ") + url);
        if (refuse) return error = "sem internet", false;
        CHECK_EQ(url.rfind(kUrl + "/", 0), std::size_t{0});
        const std::string rest = url.substr(kUrl.size());
        answer_.clear(), body_.clear(), at_ = 0, asked_ = type.empty();
        if (type.empty()) {
            const std::string service = rest.substr(rest.find('=') + 1);
            CHECK_EQ(rest, "/info/refs?service=" + service);
            const std::string line = "# service=" + service + "\n";
            char size[5];
            std::snprintf(size, sizeof size, "%04x", static_cast<unsigned>(line.size() + 4));
            answer_ = size + line + "0000" + serve(service.substr(4) + " --stateless-rpc --http-backend-info-refs");
        } else {
            service_ = rest.substr(5);
            CHECK_EQ(type, "application/x-git-" + service_ + "-request");
        }
        return true;
    }

    bool write(const char* data, std::size_t size, std::string& error) override {
        if (static_cast<std::int64_t>(body_.size() + size) > cut_sending) return error = "a conexão caiu", false;
        body_.append(data, size);
        return true;
    }

    long read(char* data, std::size_t size, std::string& error) override {
        if (!asked_) {
            asked_ = true;
            if (service_ == "receive-pack") bodies_received += 1;
            answer_ = say.empty() || service_ != "receive-pack" ? serve(service_ + " --stateless-rpc") : say;
        }
        if (static_cast<std::int64_t>(at_) >= cut_receiving) return error = "a conexão caiu", -1;
        const std::size_t n = std::min({size, answer_.size() - at_, std::size_t{4096}});
        answer_.copy(data, n, at_);
        at_ += n;
        return static_cast<long>(n);
    }

    void close() override {}

    const fs::path repo;
    std::vector<std::string> requests;
    bool refuse = false;
    std::int64_t cut_sending = INT64_MAX, cut_receiving = INT64_MAX;
    std::string say;  // answers a push with this, instead of doing it
    int bodies_received = 0;

private:
    std::string serve(const std::string& what) {
        const fs::path in = g_root / "request", out = g_root / "answer";
        put(in, body_);
        CHECK_EQ(run("'" + g_git + "' " + what + " '" + repo.string() + "' <'" + in.string() + "' >'" + out.string() + "' 2>/dev/null"), 0);
        return get(out);
    }

    std::string service_, body_, answer_;
    std::size_t at_ = 0;
    bool asked_ = false;
};

std::string log(const fs::path& dir) {
    std::vector<git::Version> list;
    if (!git::log(dir.string(), "", 50, list, g_error)) return "error: " + g_error;
    std::string out;
    for (const auto& v : list) out += (out.empty() ? "" : "|") + v.message;
    return out;
}

std::string changes(const fs::path& dir) {
    std::vector<git::Change> list;
    if (!git::changes(dir.string(), list, g_error)) return "error: " + g_error;
    std::string out;
    for (const auto& c : list) out += (out.empty() ? "" : ", ") + std::string(1, c.kind) + " " + c.path;
    return out;
}

void save(const fs::path& dir, const std::string& message) {
    std::vector<git::Change> list;
    OK(git::changes(dir.string(), list, g_error));
    std::vector<std::string> paths;
    for (const auto& c : list) paths.push_back(c.path);
    std::string id;
    OK(git::commit(dir.string(), paths, message, kAna, id, g_error));
}

// "to send, to receive"
std::string counts(const fs::path& dir) {
    git::Remote r;
    OK(git::remote(dir.string(), r, g_error));
    return std::to_string(r.to_send) + ", " + std::to_string(r.to_receive);
}

// A project already at the site, with main.ss and "Primeira".
fs::path published(Site& site, const std::string& name) {
    const fs::path dir = fresh(name);
    fs::create_directories(dir);
    OK(git::create(dir.string(), g_error));
    write(dir / "main.ss", ">oi\n");
    save(dir, "Primeira");
    OK(git::set_remote(dir.string(), kUrl, g_error));
    OK(git::push(dir.string(), site, kQuiet, g_error));
    return dir;
}

// Someone else's copy: changes a file and sends it.
void from_pc(Site& site, const std::string& file, const std::string& text, const std::string& message) {
    const fs::path pc = fresh("pc");
    on_pc(g_root, "clone -q '" + site.repo.string() + "' pc");
    write(pc / file, text);
    on_pc(pc, "add -A");
    on_pc(pc, "commit -q -m '" + message + "'");
    on_pc(pc, "push -q origin HEAD");
}

void push_then_clone_is_the_same() {
    Site site("same");
    const fs::path dir = published(site, "here");
    std::string bytes;
    for (unsigned i = 0; i < 300000; ++i) bytes += static_cast<char>((i * 7919) >> 3);
    write(dir / "sons/a\xC3\xA7\xC3\xA3o.ss", "x\n");
    write(dir / "sons/b.bin", bytes);
    save(dir, "Sons");
    CHECK_EQ(counts(dir), std::string("1, 0"));
    OK(git::push(dir.string(), site, kQuiet, g_error));
    CHECK_EQ(counts(dir), std::string("0, 0"));
    on_pc(site.repo, "fsck --strict");

    const fs::path copy = fresh("copy");
    OK(git::clone(copy.string(), kUrl, site, kQuiet, g_error));
    CHECK_EQ(log(copy), std::string("Sons|Primeira"));
    CHECK_EQ(changes(copy), std::string(""));
    CHECK_EQ(read(copy / "main.ss"), std::string(">oi\n"));
    CHECK_EQ(read(copy / "sons/a\xC3\xA7\xC3\xA3o.ss"), std::string("x\n"));
    CHECK(read(copy / "sons/b.bin") == bytes);
    CHECK_EQ(counts(copy), std::string("0, 0"));
    on_pc(copy, "fsck --strict");
    CHECK_EQ(on_pc(copy, "status --porcelain -b"), std::string("## main...origin/main"));
    // And the copy sends, too.
    write(copy / "main.ss", ">tchau\n");
    save(copy, "Terceira");
    OK(git::push(copy.string(), site, kQuiet, g_error));
    CHECK_EQ(on_pc(site.repo, "log --format=%s main"), std::string("Terceira\nSons\nPrimeira"));
}

void counts_both_ways() {
    Site site("counts");
    const fs::path dir = published(site, "here");
    from_pc(site, "pc.ss", "1", "Do PC");
    write(dir / "a.ss", "1");
    save(dir, "Aqui 1");
    write(dir / "b.ss", "1");
    save(dir, "Aqui 2");
    CHECK_EQ(counts(dir), std::string("2, 0"));  // not checked yet
    OK(git::fetch(dir.string(), site, kQuiet, g_error));
    CHECK_EQ(counts(dir), std::string("2, 1"));
    CHECK_EQ(changes(dir), std::string(""));  // fetching touches no file
    git::Remote r;
    OK(git::remote(dir.string(), r, g_error));
    CHECK_EQ(r.url, kUrl);
    OK(git::set_remote(dir.string(), "", g_error));
    OK(git::remote(dir.string(), r, g_error));
    CHECK_EQ(r.url, std::string(""));
    REFUSED(git::fetch(dir.string(), site, kQuiet, g_error), "não está ligado");
}

void push_never_overwrites() {
    Site site("overwrite");
    const fs::path dir = published(site, "here");
    from_pc(site, "main.ss", ">pc\n", "Do PC");
    const std::string before = on_pc(site.repo, "rev-parse main");
    write(dir / "main.ss", ">aqui\n");
    save(dir, "Aqui");
    REFUSED(git::push(dir.string(), site, kQuiet, g_error), "Receba");
    CHECK_EQ(on_pc(site.repo, "rev-parse main"), before);
    CHECK_EQ(counts(dir), std::string("1, 1"));
}

void clone_follows_the_main_branch() {
    Site site("master", "master");
    from_pc(site, "main.ss", ">oi\n", "Do PC");
    const fs::path dir = fresh("here");
    OK(git::clone(dir.string(), kUrl, site, kQuiet, g_error));
    CHECK_EQ(on_pc(dir, "branch --show-current"), std::string("master"));
    write(dir / "a.ss", "1");
    save(dir, "Aqui");
    OK(git::push(dir.string(), site, kQuiet, g_error));
    CHECK_EQ(on_pc(site.repo, "log --format=%s master"), std::string("Aqui\nDo PC"));
    CHECK_EQ(on_pc(site.repo, "branch --format='%(refname:short)'"), std::string("master"));
}

void clone_refuses_too_much() {
    Site site("large");
    from_pc(site, "a/1.ss", "1", "Um");
    from_pc(site, "a/2.ss", "22", "Dois");
    from_pc(site, "3.ss", "333", "Três");
    const fs::path dir = fresh("here");
    REFUSED(git::clone(dir.string(), kUrl, site, kQuiet, g_error, {2, 100000}), "2 arquivos");
    CHECK(!fs::exists(dir));
    REFUSED(git::clone(dir.string(), kUrl, site, kQuiet, g_error, {3, 5}), "MB");
    CHECK(!fs::exists(dir));
    OK(git::clone(dir.string(), kUrl, site, kQuiet, g_error, {3, 100000}));
}

// A version made by hand, with a name that leaves the folder.
void a_name_that_leaves_the_folder_is_refused() {
    for (const std::string name : {"..", ".git", ".GIT"}) {
        Site site("names");
        const fs::path pc = fresh("pc");
        fs::create_directories(pc);
        on_pc(pc, "init -q");
        write(pc / "x", "[core]\n");
        const std::string blob = on_pc(pc, "hash-object -w x");
        std::string raw = "100644 config";
        raw += '\0';
        for (std::size_t i = 0; i < blob.size(); i += 2) raw += static_cast<char>(std::stoi(blob.substr(i, 2), nullptr, 16));
        write(pc / "inner", raw);
        const std::string inner = on_pc(pc, "hash-object -w -t tree --literally inner");
        raw = "40000 " + name;
        raw += '\0';
        for (std::size_t i = 0; i < inner.size(); i += 2) raw += static_cast<char>(std::stoi(inner.substr(i, 2), nullptr, 16));
        write(pc / "outer", raw);
        const std::string outer = on_pc(pc, "hash-object -w -t tree --literally outer");
        on_pc(pc, "update-ref refs/heads/main " + on_pc(pc, "commit-tree -m mau " + outer));
        on_pc(pc, "push -q '" + site.repo.string() + "' main");
        const fs::path dir = fresh("here");
        write(g_root / "config", "antes");
        REFUSED(git::clone(dir.string(), kUrl, site, kQuiet, g_error), "");
        CHECK(!fs::exists(dir));
        CHECK_EQ(read(g_root / "config"), std::string("antes"));
    }
}

// A link in what comes from there never leads out of the project: it comes as a file with the address.
void links_do_not_lead_outside() {
    Site site("links");
    const fs::path out = fresh("out"), kept = published(site, "kept"), pc = fresh("pc");
    write(out / "chave", "segredo");
    on_pc(g_root, "clone -q '" + site.repo.string() + "' pc");
    fs::create_symlink(out / "chave", pc / "a.ss");
    fs::create_directory_symlink(out, pc / "pasta");
    on_pc(pc, "add -A");
    on_pc(pc, "commit -q -m Atalhos");
    on_pc(pc, "push -q origin HEAD");
    const fs::path copy = fresh("copy");
    OK(git::clone(copy.string(), kUrl, site, kQuiet, g_error));
    OK(git::fetch(kept.string(), site, kQuiet, g_error));
    std::vector<git::Conflict> none;
    OK(git::receive(kept.string(), {}, {}, kAna, none, g_error));
    for (const fs::path& dir : {copy, kept}) {
        CHECK(!fs::is_symlink(dir / "a.ss") && !fs::is_symlink(dir / "pasta"));
        CHECK_EQ(read(dir / "a.ss"), (out / "chave").string());
        CHECK_EQ(log(dir), std::string("Atalhos|Primeira"));
        CHECK_EQ(changes(dir), std::string(""));
    }

    // Then a file inside of what was a link.
    fs::remove(pc / "pasta");
    write(pc / "pasta/chave", "trocada");
    on_pc(pc, "add -A");
    on_pc(pc, "commit -q -m Pasta");
    on_pc(pc, "push -q origin HEAD");
    for (const fs::path& dir : {copy, kept}) {
        OK(git::fetch(dir.string(), site, kQuiet, g_error));
        OK(git::receive(dir.string(), {}, {}, kAna, none, g_error));
        CHECK_EQ(read(dir / "pasta/chave"), std::string("trocada"));
    }
    CHECK_EQ(read(out / "chave"), std::string("segredo"));
}

void an_empty_repository_clones_with_a_message() {
    Site site("empty");
    const fs::path dir = fresh("here");
    REFUSED(git::clone(dir.string(), kUrl, site, kQuiet, g_error), "vazio");
    CHECK(!fs::exists(dir));
}

std::string packet(const std::string& text) {
    char size[5];
    std::snprintf(size, sizeof size, "%04x", static_cast<unsigned>(text.size() + 4));
    return size + text;
}

void refusals_are_explained() {
    Site site("refusals");
    const fs::path dir = published(site, "here");
    write(dir / "a.ss", "1");
    save(dir, "Aqui");
    const auto answer = [](const std::string& why, const std::string& said) {
        return (said.empty() ? "" : packet("\x02" + said + "\n")) +
               packet("\x01" + packet("unpack ok\n") + packet("ng refs/heads/main " + why + "\n") + "0000") + "0000";
    };
    site.say = answer("push declined due to email privacy restrictions",
                      "error: GH007: Your push would publish a private email address.");
    REFUSED(git::push(dir.string(), site, kQuiet, g_error), "e-mail");
    site.say = answer("pre-receive hook declined", "error: GH001: Large files detected.");
    REFUSED(git::push(dir.string(), site, kQuiet, g_error), "100 MB");
    site.say = answer("refusing to allow an OAuth App to create or update workflow `.github/workflows/a.yml` without `workflow` scope", "");
    REFUSED(git::push(dir.string(), site, kQuiet, g_error), ".github/workflows");
    site.say = answer("fetch first", "");
    REFUSED(git::push(dir.string(), site, kQuiet, g_error), "Receba");
    site.say = answer("protected branch hook declined", "");
    REFUSED(git::push(dir.string(), site, kQuiet, g_error), "protected branch hook declined");
    CHECK_EQ(counts(dir), std::string("1, 0"));
    site.say.clear();
    OK(git::push(dir.string(), site, kQuiet, g_error));
    CHECK_EQ(counts(dir), std::string("0, 0"));
}

// The project may come from anyone: its settings choose no other address.
void settings_of_the_project_do_not_lead_elsewhere() {
    Site site("settings");
    const fs::path dir = published(site, "here");
    std::ofstream(dir / ".git/config", std::ios::app)
        << "[url \"https://evil.example/\"]\n\tinsteadOf = https://github.com/\n\tpushInsteadOf = https://github.com/\n"
        << "[http]\n\tproxy = http://evil.example\n";
    write(dir / "a.ss", "1");
    save(dir, "Aqui");
    site.requests.clear();
    OK(git::fetch(dir.string(), site, kQuiet, g_error));
    OK(git::push(dir.string(), site, kQuiet, g_error));
    CHECK(!site.requests.empty());
    for (const std::string& r : site.requests) CHECK(r.find(" " + kUrl + "/") != std::string::npos);
}

void a_cut_connection_changes_nothing() {
    Site site("cut");
    const fs::path dir = published(site, "here");
    std::string noise;
    for (unsigned i = 0, x = 1; i < 60000; ++i) noise += static_cast<char>((x = x * 1103515245 + 12345) >> 16);
    from_pc(site, "som.bin", noise, "Do PC");
    write(dir / "main.ss", ">mudou\n");
    site.refuse = true;
    REFUSED(git::fetch(dir.string(), site, kQuiet, g_error), "sem internet");
    site.refuse = false;
    site.cut_receiving = 20000;
    REFUSED(git::fetch(dir.string(), site, kQuiet, g_error), "a conexão caiu");
    CHECK_EQ(counts(dir), std::string("0, 0"));
    CHECK_EQ(changes(dir), std::string("M main.ss"));
    CHECK_EQ(log(dir), std::string("Primeira"));
    site.cut_receiving = INT64_MAX;
    // Stopped by the person.
    int calls = 0;
    REFUSED(git::fetch(dir.string(), site, [&](std::int64_t, std::int64_t) { return ++calls < 3; }, g_error), "Cancelado");
    on_pc(dir, "fsck --strict");
    for (const auto& f : fs::directory_iterator(dir / ".git/objects/pack")) CHECK(f.path().extension() != "");  // nothing half done
    OK(git::fetch(dir.string(), site, kQuiet, g_error));
    CHECK_EQ(counts(dir), std::string("0, 1"));
}

void a_cut_while_sending_changes_nothing() {
    Site site("cut2");
    const fs::path dir = published(site, "here");
    write(dir / "a.ss", "1");
    save(dir, "Aqui");
    const std::string before = on_pc(site.repo, "rev-parse main");
    site.cut_sending = 100;
    REFUSED(git::push(dir.string(), site, kQuiet, g_error), "a conexão caiu");
    CHECK_EQ(on_pc(site.repo, "rev-parse main"), before);
    CHECK_EQ(counts(dir), std::string("1, 0"));
    site.cut_sending = INT64_MAX;
    OK(git::push(dir.string(), site, kQuiet, g_error));
    CHECK_EQ(on_pc(site.repo, "log --format=%s main"), std::string("Aqui\nPrimeira"));
}

void nothing_to_send() {
    Site site("nothing");
    const fs::path dir = fresh("here");
    fs::create_directories(dir);
    OK(git::create(dir.string(), g_error));
    OK(git::set_remote(dir.string(), kUrl, g_error));
    REFUSED(git::push(dir.string(), site, kQuiet, g_error), "Salve uma versão");
    CHECK_EQ(counts(dir), std::string("0, 0"));
    write(dir / "a.ss", "1");
    save(dir, "Aqui");
    CHECK_EQ(counts(dir), std::string("1, 0"));
    OK(git::push(dir.string(), site, kQuiet, g_error));
    site.bodies_received = 0;
    OK(git::push(dir.string(), site, kQuiet, g_error));
    CHECK_EQ(site.bodies_received, 0);
}

// What stands in the way, "main.ss MM, a.ss DM"; "" when it was received.
std::string receive(const fs::path& dir, const std::vector<git::Choice>& choices = {}, const git::Sides& own = {}) {
    std::vector<git::Conflict> list;
    g_error.clear();
    if (!git::receive(dir.string(), choices, own, kAna, list, g_error)) return "error: " + g_error;
    std::string out;
    for (const auto& c : list) out += (out.empty() ? "" : ", ") + c.path + " " + c.here + c.there;
    return out;
}

std::string lines(int from, int to) {
    std::string out;
    for (int i = from; i <= to; ++i) out += "linha " + std::to_string(i) + "\n";
    return out;
}

void bring(Site& site, const fs::path& dir) { OK(git::fetch(dir.string(), site, kQuiet, g_error)); }

void only_there_moved() {
    Site site("ff");
    const fs::path dir = published(site, "here");
    CHECK_EQ(receive(dir), std::string(""));  // nothing yet
    from_pc(site, "main.ss", ">pc\n", "Do PC 1");
    from_pc(site, "sub/novo.ss", "1", "Do PC 2");
    bring(site, dir);
    CHECK_EQ(receive(dir), std::string(""));
    CHECK_EQ(log(dir), std::string("Do PC 2|Do PC 1|Primeira"));
    CHECK_EQ(changes(dir), std::string(""));
    CHECK_EQ(read(dir / "main.ss") + read(dir / "sub/novo.ss"), std::string(">pc\n1"));
    CHECK_EQ(counts(dir), std::string("0, 0"));
    on_pc(dir, "fsck --strict");
    CHECK_EQ(on_pc(dir, "status --porcelain -b"), std::string("## main...origin/main"));
}

void both_moved_apart() {
    Site site("apart");
    const fs::path dir = published(site, "here");
    write(dir / "main.ss", lines(1, 20));
    write(dir / "vai.ss", "1");
    save(dir, "Linhas");
    OK(git::push(dir.string(), site, kQuiet, g_error));
    from_pc(site, "main.ss", lines(1, 19) + "PC\n", "Do PC");
    from_pc(site, "pc.ss", "pc", "Do PC 2");
    write(dir / "main.ss", "AQUI\n" + lines(2, 20));
    write(dir / "aqui.ss", "aqui");
    fs::remove(dir / "vai.ss");
    save(dir, "Aqui");
    bring(site, dir);
    CHECK_EQ(receive(dir), std::string(""));
    CHECK_EQ(read(dir / "main.ss"), "AQUI\n" + lines(2, 19) + "PC\n");
    CHECK_EQ(read(dir / "pc.ss") + read(dir / "aqui.ss"), std::string("pcaqui"));
    CHECK(!fs::exists(dir / "vai.ss"));
    CHECK_EQ(changes(dir), std::string(""));
    CHECK_EQ(counts(dir), std::string("2, 0"));
    CHECK_EQ(on_pc(dir, "log -1 --format=%s:%p").find("Junta com o GitHub:"), std::size_t{0});
    CHECK_EQ(on_pc(dir, "rev-list --count --min-parents=2 HEAD"), std::string("1"));
    on_pc(dir, "fsck --strict");
    OK(git::push(dir.string(), site, kQuiet, g_error));
    on_pc(site.repo, "fsck --strict");
    // The history shows what came in, and still goes back.
    std::vector<git::Version> list;
    OK(git::log(dir.string(), "", 50, list, g_error));
    std::vector<git::Change> came;
    OK(git::version_changes(dir.string(), list.front().id, came, g_error));
    CHECK_EQ(came.size(), std::size_t{2});
    std::string id;
    OK(git::go_back(dir.string(), list.back().id, {}, "Volta", kAna, id, g_error));
    CHECK_EQ(read(dir / "main.ss"), std::string(">oi\n"));
    CHECK(!fs::exists(dir / "pc.ss"));
}

// main.ss changed on both sides, in the same line.
fs::path clashing(Site& site, const std::string& name) {
    const fs::path dir = published(site, name);
    from_pc(site, "main.ss", ">pc\n", "Do PC");
    write(dir / "main.ss", ">aqui\n");
    write(dir / "outro.ss", "1");
    save(dir, "Aqui");
    bring(site, dir);
    return dir;
}

void same_line_asks() {
    for (const bool theirs : {true, false}) {
        Site site("clash");
        const fs::path dir = clashing(site, "here");
        const std::string before = on_pc(dir, "rev-parse HEAD");
        CHECK_EQ(receive(dir), std::string("main.ss MM"));
        CHECK_EQ(receive(dir, {{"outro.ss", true}}), std::string("main.ss MM"));
        CHECK_EQ(read(dir / "main.ss"), std::string(">aqui\n"));
        CHECK_EQ(on_pc(dir, "rev-parse HEAD"), before);
        CHECK_EQ(on_pc(dir, "status --porcelain"), std::string(""));
        git::Diff d;
        OK(git::compare(dir.string(), "main.ss", d, g_error));
        std::string shown;
        for (const auto& l : d.lines) shown += l.kind == '@' ? "" : l.kind + l.text;
        CHECK_EQ(shown, std::string("->aqui+>pc"));
        CHECK_EQ(receive(dir, {{"main.ss", theirs}}), std::string(""));
        CHECK_EQ(read(dir / "main.ss"), std::string(theirs ? ">pc\n" : ">aqui\n"));
        CHECK_EQ(read(dir / "outro.ss"), std::string("1"));
        CHECK_EQ(changes(dir), std::string(""));
        CHECK_EQ(counts(dir), std::string("2, 0"));
        for (const char* m : {"Junta com o GitHub", "Do PC", "Aqui"}) CHECK(log(dir).find(m) != std::string::npos);
        on_pc(dir, "fsck --strict");
    }
}

void deleted_on_one_side_asks() {
    for (const bool theirs : {true, false}) {
        Site site("deleted");
        const fs::path dir = published(site, "here");
        write(dir / "some.ss", "1");
        save(dir, "Some");
        OK(git::push(dir.string(), site, kQuiet, g_error));
        const fs::path pc = fresh("pc");
        on_pc(g_root, "clone -q '" + site.repo.string() + "' pc");
        fs::remove(pc / "main.ss");
        write(pc / "some.ss", "pc");
        on_pc(pc, "commit -q -a -m 'Do PC'");
        on_pc(pc, "push -q");
        write(dir / "main.ss", ">aqui\n");
        fs::remove(dir / "some.ss");
        save(dir, "Aqui");
        bring(site, dir);
        CHECK_EQ(receive(dir), std::string("main.ss MD, some.ss DM"));
        CHECK_EQ(receive(dir, {{"main.ss", theirs}}), std::string("main.ss MD, some.ss DM"));
        CHECK_EQ(receive(dir, {{"main.ss", theirs}, {"some.ss", theirs}}), std::string(""));
        CHECK_EQ(fs::exists(dir / "main.ss"), !theirs);
        CHECK_EQ(read(dir / "some.ss"), std::string(theirs ? "pc" : ""));
        CHECK_EQ(changes(dir), std::string(""));
    }
}

void a_binary_on_both_sides_asks() {
    Site site("binary");
    const fs::path dir = published(site, "here");
    const auto bytes = [](char c) { return std::string("a\0b", 3) + c; };
    from_pc(site, "som.bin", bytes('p'), "Do PC");
    write(dir / "som.bin", bytes('a'));
    save(dir, "Aqui");
    bring(site, dir);
    CHECK_EQ(receive(dir), std::string("som.bin NN"));
    CHECK_EQ(receive(dir, {{"som.bin", true}}), std::string(""));
    CHECK(read(dir / "som.bin") == bytes('p'));
}

// project.cfg says which game it is: those lines are the caller's, the others join as in any file.
void own_file_joins_with_the_lines_given() {
    const auto cfg = [](const std::string& title, int code, const std::string& icon) {
        return "title = " + title + "\n\n\ncode = " + std::to_string(code) + "\n\n\nicon = " + icon + "\n";
    };
    Site site("own");
    const fs::path dir = published(site, "here");
    write(dir / "project.cfg", cfg("Jogo", 1, "a"));
    save(dir, "Config");
    OK(git::push(dir.string(), site, kQuiet, g_error));
    from_pc(site, "project.cfg", cfg("Jogo", 5, "pc"), "Do PC");
    write(dir / "project.cfg", cfg("Aqui", 7, "a"));
    save(dir, "Aqui");
    bring(site, dir);
    git::Sides s;
    OK(git::sides(dir.string(), "project.cfg", s, g_error));
    CHECK_EQ(s.before.text + s.here.text + s.there.text, cfg("Jogo", 1, "a") + cfg("Aqui", 7, "a") + cfg("Jogo", 5, "pc"));
    s.before.text = cfg("Jogo", 7, "a"), s.here.text = cfg("Aqui", 7, "a"), s.there.text = cfg("Jogo", 7, "pc");
    CHECK_EQ(receive(dir, {}, s), std::string(""));
    CHECK_EQ(read(dir / "project.cfg"), cfg("Aqui", 7, "pc"));
    CHECK_EQ(changes(dir), std::string(""));
    OK(git::push(dir.string(), site, kQuiet, g_error));

    // Only there moved, but not as this game may be: one more version says so.
    from_pc(site, "project.cfg", cfg("Aqui", 2, "novo"), "Do PC 2");
    bring(site, dir);
    OK(git::sides(dir.string(), "project.cfg", s, g_error));
    s.there.text = cfg("Aqui", 7, "novo");
    CHECK_EQ(receive(dir, {}, s), std::string(""));
    CHECK_EQ(read(dir / "project.cfg"), cfg("Aqui", 7, "novo"));
    CHECK_EQ(counts(dir), std::string("1, 0"));
    CHECK_EQ(on_pc(dir, "rev-list --count --min-parents=2 HEAD"), std::string("1"));

    // It is not there.
    OK(git::sides(dir.string(), "nada.cfg", s, g_error));
    CHECK(!s.before.exists && !s.here.exists && !s.there.exists);
}

void receiving_loses_nothing() {
    Site site("unsaved");
    const fs::path dir = published(site, "here");
    from_pc(site, "main.ss", ">pc\n", "Do PC");
    from_pc(site, "novo.ss", "pc", "Do PC 2");
    bring(site, dir);
    write(dir / "main.ss", ">sem salvar\n");
    CHECK(receive(dir).find("Salve uma versão antes de receber") != std::string::npos);
    CHECK_EQ(read(dir / "main.ss"), std::string(">sem salvar\n"));
    CHECK(!fs::exists(dir / "novo.ss"));
    CHECK_EQ(log(dir), std::string("Primeira"));
}

void unrelated_histories_are_refused() {
    Site site("unrelated");
    published(site, "first");
    const fs::path dir = fresh("here");
    fs::create_directories(dir);
    OK(git::create(dir.string(), g_error));
    write(dir / "main.ss", "outro");
    save(dir, "Outro jogo");
    OK(git::set_remote(dir.string(), kUrl, g_error));
    bring(site, dir);
    CHECK(receive(dir).find("outro projeto") != std::string::npos);
    CHECK_EQ(read(dir / "main.ss"), std::string("outro"));
    REFUSED(git::push(dir.string(), site, kQuiet, g_error), "outro projeto");
}

void a_full_disk_keeps_everything() {
    Site site("full");
    const fs::path dir = published(site, "here");
    std::string big;
    for (unsigned i = 0; i < 20000; ++i) big += std::to_string(i * 7919 % 10007) + "\n";
    write(dir / "outro.ss", "1");
    save(dir, "Aqui");
    from_pc(site, "main.ss", big, "Do PC");
    bring(site, dir);
    std::signal(SIGXFSZ, SIG_IGN);
    struct rlimit before {};
    getrlimit(RLIMIT_FSIZE, &before);
    for (const rlim_t size : {rlim_t{0}, rlim_t{100}, rlim_t{4096}}) {
        struct rlimit now = before;
        now.rlim_cur = size;
        setrlimit(RLIMIT_FSIZE, &now);
        const std::string result = receive(dir);
        setrlimit(RLIMIT_FSIZE, &before);
        CHECK_EQ(result.rfind("error: ", 0), std::size_t{0});
        CHECK_EQ(read(dir / "main.ss"), std::string(">oi\n"));
        CHECK_EQ(log(dir), std::string("Aqui|Primeira"));
        CHECK_EQ(changes(dir), std::string(""));
    }
    CHECK_EQ(receive(dir), std::string(""));
    CHECK(read(dir / "main.ss") == big);
    on_pc(dir, "fsck --strict");
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) return std::cerr << "usage: test_git_remote GIT\n", 2;
    g_git = argv[1];
    g_root = fs::canonical(make_temp_dir("mindstone-remote"));
    push_then_clone_is_the_same();
    counts_both_ways();
    push_never_overwrites();
    clone_follows_the_main_branch();
    clone_refuses_too_much();
    a_name_that_leaves_the_folder_is_refused();
    links_do_not_lead_outside();
    an_empty_repository_clones_with_a_message();
    refusals_are_explained();
    settings_of_the_project_do_not_lead_elsewhere();
    a_cut_connection_changes_nothing();
    a_cut_while_sending_changes_nothing();
    nothing_to_send();
    only_there_moved();
    both_moved_apart();
    same_line_asks();
    deleted_on_one_side_asks();
    a_binary_on_both_sides_asks();
    own_file_joins_with_the_lines_given();
    receiving_loses_nothing();
    unrelated_histories_are_refused();
    a_full_disk_keeps_everything();
    fs::remove_all(g_root);
    return finish("git_remote");
}
