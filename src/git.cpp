#include "stone/git.hpp"

#include <git2.h>

#include <algorithm>
#include <filesystem>
#include <map>
#include <memory>

namespace stone::git {
namespace fs = std::filesystem;

namespace {

template <typename T, void (*Free)(T*)>
struct Owned {
    T* p = nullptr;
    Owned() = default;
    Owned(const Owned&) = delete;
    Owned& operator=(const Owned&) = delete;
    ~Owned() { Free(p); }
    T** out() { return &p; }
    operator T*() const { return p; }
};
using Repo = Owned<git_repository, git_repository_free>;
using Index = Owned<git_index, git_index_free>;
using Tree = Owned<git_tree, git_tree_free>;
using Commit = Owned<git_commit, git_commit_free>;
using Ref = Owned<git_reference, git_reference_free>;
using DiffList = Owned<git_diff, git_diff_free>;
using Entry = Owned<git_tree_entry, git_tree_entry_free>;
using Walk = Owned<git_revwalk, git_revwalk_free>;
using Signature = Owned<git_signature, git_signature_free>;
using Config = Owned<git_config, git_config_free>;

bool fail(std::string& error, const std::string& message) {
    error = message;
    return false;
}

// For a libgit2 call that failed.
bool failed(std::string& error, const std::string& what) {
    const git_error* e = git_error_last();
    return fail(error, what + ": " + (e && e->message ? e->message : "erro desconhecido"));
}

void start() {
    static const bool started = [] {
        git_libgit2_init();
        // Only the project's own configuration counts, and its folder is always the app's.
        for (int level = GIT_CONFIG_LEVEL_PROGRAMDATA; level <= GIT_CONFIG_LEVEL_GLOBAL; ++level) {
            git_libgit2_opts(GIT_OPT_SET_SEARCH_PATH, level, "");
        }
        git_libgit2_opts(GIT_OPT_SET_OWNER_VALIDATION, 0);
        return true;
    }();
    (void)started;
}

fs::path local(const std::string& dir, const std::string& path) { return fs::u8path(dir) / fs::u8path(path); }

bool is_file(const fs::path& p) {
    std::error_code ec;
    return fs::is_regular_file(fs::symlink_status(p, ec));
}

// The same for a file of the project, which must not be on the other side of a link.
bool is_file(const std::string& dir, const std::string& path) {
    std::error_code ec;
    for (std::size_t i = path.find('/'); i != std::string::npos; i = path.find('/', i + 1)) {
        if (fs::is_symlink(fs::symlink_status(local(dir, path.substr(0, i)), ec))) return false;
    }
    return is_file(local(dir, path));
}

// Opens the repository in dir/.git. One that sends git elsewhere is refused:
// the project may come from anyone.
bool open(const std::string& dir, Repo& repo, std::string& error) {
    start();
    const fs::path git = local(dir, ".git");
    std::error_code ec;
    const fs::file_status there = fs::symlink_status(git, ec);
    if (!fs::exists(there)) return fail(error, "Este projeto ainda não guarda versões");
    if (!fs::is_directory(there) || fs::exists(fs::symlink_status(git / "commondir", ec)) ||
        fs::exists(fs::symlink_status(git / "objects/info/alternates", ec))) {
        return fail(error, "O histórico deste projeto fica fora da pasta dele e não pode ser usado");
    }
    if (git_repository_open_ext(repo.out(), dir.c_str(), GIT_REPOSITORY_OPEN_NO_SEARCH, nullptr) ||
        git_repository_set_workdir(repo, dir.c_str(), 0)) {
        return failed(error, "Não foi possível abrir o histórico");
    }
    // No links are made, and Android and zips lose the executable bit.
    Config config;
    if (git_repository_config(config.out(), repo)) return failed(error, "Não foi possível abrir o histórico");
    for (const char* key : {"core.symlinks", "core.filemode"}) {
        int value = 1;
        if (git_config_get_bool(&value, config, key) || value) git_config_set_bool(config, key, 0);
    }
    // The editor's temporary files.
    git_ignore_add_rule(repo, ".*.tmp\n");
    return true;
}

// The last version; null when there is none yet.
bool head(git_repository* repo, Commit& out, std::string& error) {
    Ref ref;
    const int rc = git_repository_head(ref.out(), repo);
    if (rc == GIT_EUNBORNBRANCH) return true;
    if (rc || git_reference_peel(reinterpret_cast<git_object**>(out.out()), ref, GIT_OBJECT_COMMIT)) {
        return failed(error, "Não foi possível ler o histórico");
    }
    return true;
}

bool head_tree(git_repository* repo, Tree& out, std::string& error) {
    Commit last;
    if (!head(repo, last, error)) return false;
    if (last && git_commit_tree(out.out(), last)) return failed(error, "Não foi possível ler o histórico");
    return true;
}

// For what writes. A lock left by an app that was closed in the middle is
// removed: nobody else uses the repository.
bool prepare_to_write(const std::string& dir, git_repository* repo, std::string& error) {
    if (git_repository_state(repo) != GIT_REPOSITORY_STATE_NONE) {
        return fail(error, "Há uma junção ou outra operação do git pela metade neste projeto; termine-a no PC");
    }
    if (git_repository_head_detached(repo) == 1) {
        return fail(error, "Este histórico está fora de um ramo; no PC, use git switch para voltar a um");
    }
    const fs::path git = local(dir, ".git");
    std::error_code ec;
    std::vector<fs::path> locks;
    for (fs::directory_iterator it(git, ec), end; !ec && it != end; it.increment(ec)) locks.push_back(it->path());
    for (const char* sub : {"refs", "logs"}) {
        for (fs::recursive_directory_iterator it(git / sub, ec), end; !ec && it != end; it.increment(ec)) {
            locks.push_back(it->path());
        }
        ec.clear();
    }
    for (const fs::path& p : locks) {
        if (p.extension() == ".lock" && is_file(p)) fs::remove(p, ec);
    }
    return true;
}

// How the folder differs from the last version, whatever a PC left staged.
bool folder_changes(const std::string& dir, git_repository* repo, std::map<std::string, char>& out, std::string& error) {
    Tree last;
    if (!head_tree(repo, last, error)) return false;
    git_diff_options options;
    git_diff_options_init(&options, GIT_DIFF_OPTIONS_VERSION);
    options.flags = GIT_DIFF_INCLUDE_UNTRACKED | GIT_DIFF_RECURSE_UNTRACKED_DIRS | GIT_DIFF_UPDATE_INDEX |
                    GIT_DIFF_IGNORE_SUBMODULES;
    DiffList diff;
    if (git_diff_tree_to_workdir_with_index(diff.out(), repo, last, &options)) {
        return failed(error, "Não foi possível comparar os arquivos");
    }
    for (std::size_t i = 0; i < git_diff_num_deltas(diff); ++i) {
        const git_diff_delta* d = git_diff_get_delta(diff, i);
        const std::string path = d->new_file.path ? d->new_file.path : d->old_file.path;
        Entry entry;
        const bool before = last && !git_tree_entry_bypath(entry.out(), last, path.c_str()) &&
                            git_tree_entry_type(entry) != GIT_OBJECT_TREE;
        const bool now = is_file(dir, path);
        std::error_code ec;
        if (before) out[path] = now ? 'M' : 'D';
        else if (now) out[path] = 'N';
        else if (!path.empty() && fs::is_directory(fs::symlink_status(local(dir, path), ec)))
            out[path.back() == '/' ? path : path + "/"] = 'N';
    }
    return true;
}

// The files of a version, and of the one before it (null for the first).
bool version_trees(git_repository* repo, const std::string& version, Tree& before, Tree& after, std::string& error) {
    git_oid id;
    Commit c, parent;
    if (git_oid_fromstr(&id, version.c_str()) || git_commit_lookup(c.out(), repo, &id) || git_commit_tree(after.out(), c) ||
        (git_commit_parentcount(c) > 0 && (git_commit_parent(parent.out(), c, 0) || git_commit_tree(before.out(), parent)))) {
        return failed(error, "Não foi possível ler essa versão");
    }
    return true;
}

// Links standing where a version has a file or folder go away before a
// checkout: libgit2 would write to, or delete, what is on their other side.
bool remove_links(const std::string& dir, git_tree* tree, std::string& error) {
    if (!tree) return true;
    struct Walker {
        static int visit(const char* folder, const git_tree_entry* entry, void* dir) {
            const fs::path p = local(*static_cast<const std::string*>(dir), std::string(folder) + git_tree_entry_name(entry));
            std::error_code ec;
            if (!fs::is_symlink(fs::symlink_status(p, ec))) return 0;
            return fs::remove(p, ec) ? 0 : GIT_EUSER;
        }
    };
    if (git_tree_walk(tree, GIT_TREEWALK_PRE, Walker::visit, const_cast<std::string*>(&dir))) {
        return fail(error, "Não foi possível tirar um atalho (ln -s) que está no lugar de um arquivo");
    }
    return true;
}

bool blank(const std::string& s) { return s.find_first_not_of(" \t\r\n") == std::string::npos; }

}  // namespace

bool create(const std::string& dir, std::string& error) {
    start();
    std::error_code ec;
    if (fs::exists(fs::symlink_status(local(dir, ".git"), ec))) return fail(error, "Este projeto já guarda versões");
    git_repository_init_options options;
    git_repository_init_options_init(&options, GIT_REPOSITORY_INIT_OPTIONS_VERSION);
    options.flags = GIT_REPOSITORY_INIT_NO_REINIT;
    options.initial_head = "main";
    Repo repo;
    if (git_repository_init_ext(repo.out(), dir.c_str(), &options)) {
        failed(error, "Não foi possível começar o histórico");
        fs::remove_all(local(dir, ".git"), ec);  // made just now, and empty
        return false;
    }
    return true;
}

bool changes(const std::string& dir, std::vector<Change>& out, std::string& error) {
    out.clear();
    Repo repo;
    std::map<std::string, char> found;
    if (!open(dir, repo, error) || !folder_changes(dir, repo, found, error)) return false;
    for (const auto& [path, kind] : found) out.push_back({kind, path});
    return true;
}

bool commit(const std::string& dir, const std::vector<std::string>& paths, const std::string& message,
            const Author& author, std::string& id, std::string& error) {
    if (paths.empty()) return fail(error, "Marque ao menos um arquivo");
    if (blank(message)) return fail(error, "Escreva o que você fez");
    Repo repo;
    std::map<std::string, char> found;
    if (!open(dir, repo, error) || !prepare_to_write(dir, repo, error) || !folder_changes(dir, repo, found, error)) return false;
    for (const std::string& path : paths) {
        if (!found.count(path)) return fail(error, "Não há mudança em \"" + path + "\"");
        if (path.back() == '/') {
            return fail(error, "A pasta \"" + path + "\" tem outro repositório git dentro. Desmarque-a, ou apague " +
                                   path + ".git no terminal para guardar os arquivos dela aqui");
        }
    }
    const std::string what = "Não foi possível salvar a versão";
    Signature who;
    if (git_signature_now(who.out(), author.name.c_str(), author.email.c_str())) {
        return fail(error, "Nome ou e-mail não aceito: preencha os dois");
    }
    Commit last;
    Tree before, tree;
    Index index;
    if (!head(repo, last, error) || !head_tree(repo, before, error)) return false;
    if (git_repository_index(index.out(), repo) || (before ? git_index_read_tree(index, before) : git_index_clear(index))) {
        return failed(error, what);
    }
    // What goes away first: a folder may take the place of a file.
    for (const std::string& path : paths) {
        if (found[path] == 'D' && git_index_remove_bypath(index, path.c_str())) return failed(error, what);
    }
    for (const std::string& path : paths) {
        if (found[path] != 'D' && git_index_add_bypath(index, path.c_str())) return failed(error, what);
    }
    git_oid tree_id, commit_id;
    if (git_index_write(index) || git_index_write_tree(&tree_id, index) || git_tree_lookup(tree.out(), repo, &tree_id)) {
        return failed(error, what);
    }
    const git_commit* parents[] = {last};
    if (git_commit_create(&commit_id, repo, "HEAD", who, who, "UTF-8", message.c_str(), tree, last ? 1 : 0, parents)) {
        return failed(error, what);
    }
    id = git_oid_tostr_s(&commit_id);
    return true;
}

bool log(const std::string& dir, const std::string& after, int limit, std::vector<Version>& out, std::string& error) {
    out.clear();
    Repo repo;
    Commit last;
    if (!open(dir, repo, error) || !head(repo, last, error)) return false;
    if (!last) return true;
    const std::string what = "Não foi possível ler o histórico";
    Walk walk;
    if (git_revwalk_new(walk.out(), repo) || git_revwalk_sorting(walk, GIT_SORT_TOPOLOGICAL | GIT_SORT_TIME) ||
        git_revwalk_push(walk, git_commit_id(last))) {
        return failed(error, what);
    }
    bool skipping = !after.empty();
    git_oid oid;
    int rc = 0;
    while (static_cast<int>(out.size()) < limit && !(rc = git_revwalk_next(&oid, walk))) {
        const std::string id = git_oid_tostr_s(&oid);
        if (skipping) {
            skipping = id != after;
            continue;
        }
        Commit c;
        if (git_commit_lookup(c.out(), repo, &oid)) return failed(error, what);
        const git_signature* who = git_commit_author(c);
        std::string message = git_commit_message(c) ? git_commit_message(c) : "";
        while (!message.empty() && message.back() == '\n') message.pop_back();
        out.push_back({id, who->name, who->email, message, who->when.time, who->when.offset});
    }
    if (rc && rc != GIT_ITEROVER) return failed(error, what);
    return true;
}

bool diff(const std::string& dir, const std::string& version, const std::string& path, Diff& out, std::string& error) {
    out = Diff{};
    Repo repo;
    if (!open(dir, repo, error)) return false;
    git_diff_options options;
    git_diff_options_init(&options, GIT_DIFF_OPTIONS_VERSION);
    options.flags = GIT_DIFF_INCLUDE_UNTRACKED | GIT_DIFF_RECURSE_UNTRACKED_DIRS | GIT_DIFF_SHOW_UNTRACKED_CONTENT |
                    GIT_DIFF_DISABLE_PATHSPEC_MATCH | GIT_DIFF_IGNORE_SUBMODULES;
    options.max_size = 1024 * 1024;
    char* only = const_cast<char*>(path.c_str());
    options.pathspec = {&only, 1};
    const std::string what = "Não foi possível comparar os arquivos";
    DiffList list;
    if (version.empty()) {
        // Through a link, it would show a file from elsewhere.
        std::map<std::string, char> found;
        if (!folder_changes(dir, repo, found, error)) return false;
        if (!found.count(path)) return true;
        Tree last;
        if (!head_tree(repo, last, error)) return false;
        if (found[path] == 'D') {
            Tree none;
            if (git_diff_tree_to_tree(list.out(), repo, last, none, &options)) return failed(error, what);
        } else if (git_diff_tree_to_workdir(list.out(), repo, last, &options)) {
            return failed(error, what);
        }
    } else {
        Tree before, after;
        if (!version_trees(repo, version, before, after, error)) return false;
        if (git_diff_tree_to_tree(list.out(), repo, before, after, &options)) return failed(error, what);
    }
    struct Hooks {
        static int binary(const git_diff_delta*, const git_diff_binary*, void* p) {
            static_cast<Diff*>(p)->binary = true;
            return 0;
        }
        static int add(Diff& d, Line line) {
            if (d.lines.size() >= static_cast<std::size_t>(kMaxLines)) {
                d.cut = true;
                return GIT_EUSER;
            }
            while (!line.text.empty() && (line.text.back() == '\n' || line.text.back() == '\r')) line.text.pop_back();
            d.lines.push_back(std::move(line));
            return 0;
        }
        static int hunk(const git_diff_delta*, const git_diff_hunk* h, void* p) {
            return add(*static_cast<Diff*>(p), {'@', -1, -1, std::string(h->header, h->header_len)});
        }
        static int line(const git_diff_delta*, const git_diff_hunk*, const git_diff_line* l, void* p) {
            if (l->origin != '+' && l->origin != '-' && l->origin != ' ') return 0;  // about the end of the file
            return add(*static_cast<Diff*>(p),
                       {l->origin, l->old_lineno, l->new_lineno, std::string(l->content, l->content_len)});
        }
    };
    const int rc = git_diff_foreach(list, nullptr, Hooks::binary, Hooks::hunk, Hooks::line, &out);
    if (rc && !out.cut) return failed(error, what);
    return true;
}

bool version_changes(const std::string& dir, const std::string& version, std::vector<Change>& out, std::string& error) {
    out.clear();
    Repo repo;
    Tree before, after;
    DiffList list;
    if (!open(dir, repo, error) || !version_trees(repo, version, before, after, error)) return false;
    if (git_diff_tree_to_tree(list.out(), repo, before, after, nullptr)) {
        return failed(error, "Não foi possível ler essa versão");
    }
    for (std::size_t i = 0; i < git_diff_num_deltas(list); ++i) {
        const git_diff_delta* d = git_diff_get_delta(list, i);
        const char kind = d->status == GIT_DELTA_ADDED ? 'N' : d->status == GIT_DELTA_DELETED ? 'D' : 'M';
        out.push_back({kind, kind == 'D' ? d->old_file.path : d->new_file.path});
    }
    return true;
}

bool discard(const std::string& dir, const std::string& path, std::string& error) {
    Repo repo;
    std::map<std::string, char> found;
    if (!open(dir, repo, error) || !prepare_to_write(dir, repo, error) || !folder_changes(dir, repo, found, error)) return false;
    const auto change = found.find(path);
    if (change == found.end() || path.back() == '/') return fail(error, "Não há mudança em \"" + path + "\"");
    const std::string what = "Não foi possível desfazer \"" + path + "\"";
    if (change->second == 'N') {
        std::error_code ec;
        if (!fs::remove(local(dir, path), ec)) return fail(error, what + ": " + ec.message());
        return true;
    }
    Tree last;
    if (!head_tree(repo, last, error)) return false;
    std::error_code ec;
    for (std::size_t i = 0; i != std::string::npos;) {
        i = path.find('/', i + 1);
        const fs::path p = local(dir, path.substr(0, i));
        if (fs::is_symlink(fs::symlink_status(p, ec)) && !fs::remove(p, ec)) return fail(error, what + ": " + ec.message());
    }
    char* only = const_cast<char*>(path.c_str());
    git_checkout_options options;
    git_checkout_options_init(&options, GIT_CHECKOUT_OPTIONS_VERSION);
    options.checkout_strategy = GIT_CHECKOUT_FORCE | GIT_CHECKOUT_DISABLE_PATHSPEC_MATCH;
    options.paths = {&only, 1};
    if (git_checkout_tree(repo, reinterpret_cast<git_object*>(last.p), &options)) return failed(error, what);
    return true;
}

bool checkout(const std::string& dir, const std::string& version, std::string& error) {
    Repo repo;
    Tree before, tree, last;
    if (!open(dir, repo, error) || !prepare_to_write(dir, repo, error) ||
        !version_trees(repo, version, before, tree, error) || !head_tree(repo, last, error) ||
        !remove_links(dir, last, error) || !remove_links(dir, tree, error)) {
        return false;
    }
    git_checkout_options options;
    git_checkout_options_init(&options, GIT_CHECKOUT_OPTIONS_VERSION);
    options.checkout_strategy = GIT_CHECKOUT_FORCE;
    if (git_checkout_tree(repo, reinterpret_cast<git_object*>(tree.p), &options)) {
        return failed(error, "Não foi possível voltar para essa versão");
    }
    return true;
}

}  // namespace stone::git
