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
using Diff_ = Owned<git_diff, git_diff_free>;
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
    Diff_ diff;
    if (git_diff_tree_to_workdir_with_index(diff.out(), repo, last, &options)) {
        return failed(error, "Não foi possível comparar os arquivos");
    }
    for (std::size_t i = 0; i < git_diff_num_deltas(diff); ++i) {
        const git_diff_delta* d = git_diff_get_delta(diff, i);
        const std::string path = d->new_file.path ? d->new_file.path : d->old_file.path;
        Entry entry;
        const bool before = last && !git_tree_entry_bypath(entry.out(), last, path.c_str());
        const bool now = is_file(local(dir, path));
        std::error_code ec;
        if (before) out[path] = now ? 'M' : 'D';
        else if (now) out[path] = 'N';
        else if (!path.empty() && fs::is_directory(fs::symlink_status(local(dir, path), ec)))
            out[path.back() == '/' ? path : path + "/"] = 'N';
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

}  // namespace stone::git
