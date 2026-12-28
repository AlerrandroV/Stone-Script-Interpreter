#include "stone/git.hpp"

#include <git2/sys/config.h>
#include <git2/sys/repository.h>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <set>

#include "git_internal.hpp"

namespace stone::git {
namespace fs = std::filesystem;

namespace internal {

bool fail(std::string& error, const std::string& message) {
    error = message;
    return false;
}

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

// Files ready to take their places wait here: on the same disk, so a rename is enough.
fs::path waiting_room(const std::string& dir) { return local(dir, ".git/mindstone-tmp"); }

// Locks and files left by an app that was closed in the middle go away:
// nobody else uses the repository.
void clean_up(const std::string& dir) {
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
    fs::remove_all(waiting_room(dir), ec);
}

// A PC can tell git not to look at some files (assume-unchanged and
// skip-worktree). Here their changes would be lost, so all of them count.
bool show_hidden(git_repository* repo, std::string& error) {
    Index index;
    if (git_repository_index(index.out(), repo)) return failed(error, "Não foi possível abrir o histórico");
    for (std::size_t i = 0; i < git_index_entrycount(index); ++i) {
        const git_index_entry* e = git_index_get_byindex(index, i);
        if (!(e->flags & GIT_INDEX_ENTRY_VALID) && !(e->flags_extended & GIT_INDEX_ENTRY_SKIP_WORKTREE)) continue;
        const std::string path = e->path;
        git_index_entry seen = *e;
        seen.path = path.c_str();
        seen.flags &= static_cast<std::uint16_t>(~GIT_INDEX_ENTRY_VALID);
        seen.flags_extended &= static_cast<std::uint16_t>(~GIT_INDEX_ENTRY_SKIP_WORKTREE);
        seen.mtime = {};  // so its content is compared
        if (git_index_add(index, &seen)) return failed(error, "Não foi possível abrir o histórico");
    }
    return true;
}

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
    clean_up(dir);
    if (git_repository_open_ext(repo.out(), dir.c_str(), GIT_REPOSITORY_OPEN_NO_SEARCH, nullptr) ||
        git_repository_set_workdir(repo, dir.c_str(), 0)) {
        return failed(error, "Não foi possível abrir o histórico");
    }
    // Above whatever the project's configuration says, and only in memory: no
    // links are made, Android and zips lose the executable bit, and rules come
    // from the project alone. Git for Windows converts line ends by a setting
    // that stays on that PC, so unless told otherwise they do not count.
    Config config;
    if (git_repository_config(config.out(), repo)) return failed(error, "Não foi possível abrir o histórico");
    std::string ours = "[core]\n\tsymlinks = false\n\tfilemode = false\n"
                       "\texcludesfile = /dev/null/none\n\tattributesfile = /dev/null/none\n";
    git_buf set = GIT_BUF_INIT;
    if (git_config_get_string_buf(&set, config, "core.autocrlf")) ours += "\tautocrlf = input\n";
    git_buf_dispose(&set);
    git_config_backend* backend = nullptr;
    if (git_config_backend_from_string(&backend, ours.c_str(), ours.size(), nullptr)) {
        return failed(error, "Não foi possível abrir o histórico");
    }
    if (git_config_add_backend(config, backend, GIT_CONFIG_LEVEL_APP, repo, 0)) {
        backend->free(backend);
        return failed(error, "Não foi possível abrir o histórico");
    }
    int links = 1;
    if (git_repository_set_config(repo, config) || git_config_get_bool(&links, config, "core.symlinks") || links) {
        return failed(error, "Não foi possível abrir o histórico");
    }
    if (!show_hidden(repo, error)) return false;
    // The editor's temporary files.
    git_ignore_add_rule(repo, ".*.tmp\n");
    return true;
}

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

bool may_write(git_repository* repo, std::string& error) {
    if (git_repository_state(repo) != GIT_REPOSITORY_STATE_NONE) {
        return fail(error, "Há uma junção ou outra operação do git pela metade neste projeto; termine-a no PC");
    }
    if (git_repository_head_detached(repo) == 1) {
        return fail(error, "Este histórico está fora de um ramo; no PC, use git switch para voltar a um");
    }
    return true;
}

// Whether the file is what `id` has, whatever its line ends.
bool same(git_repository* repo, const std::string& path, const git_oid& id) {
    git_oid now;
    return !git_repository_hashfile(&now, repo, path.c_str(), GIT_OBJECT_BLOB, nullptr) && git_oid_equal(&now, &id);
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
        // A submodule is not this project's; and the index may know less than the version.
        if (before && (git_tree_entry_type(entry) == GIT_OBJECT_COMMIT || (now && same(repo, path, *git_tree_entry_id(entry))))) {
            continue;
        }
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

std::string reason(const std::error_code& ec) {
    return ec == std::errc::no_space_on_device ? "falta espaço no celular" : ec.message();
}

bool write_file(const fs::path& p, const char* data, std::size_t size, std::error_code& ec) {
    errno = 0;
    std::FILE* f = std::fopen(p.string().c_str(), "wb");
    bool ok = f != nullptr;
    if (f && size && std::fwrite(data, 1, size, f) != size) ok = false;
    int why = errno;
    if (f && std::fclose(f) && ok) ok = false, why = errno;
    if (!ok) ec = std::error_code(why ? why : EIO, std::generic_category());
    return ok;
}

// Streams would add 200 KB to the Android app.
bool read_file(const fs::path& p, std::string& text) {
    std::FILE* f = std::fopen(p.string().c_str(), "rb");
    if (!f) return false;
    char part[4096];
    for (std::size_t n; (n = std::fread(part, 1, sizeof part, f)) > 0;) text.append(part, n);
    const bool ok = !std::ferror(f);
    std::fclose(f);
    return ok;
}

bool safe(const std::string& path) {
    for (std::size_t start = 0, end = 0; end != std::string::npos; start = end + 1) {
        end = path.find('/', start);
        const std::string part = path.substr(start, end - start);
        std::string low = part;
        std::transform(low.begin(), low.end(), low.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (part.empty() || part == "." || part == ".." || low == ".git" || part.find('\\') != std::string::npos) return false;
    }
    return true;
}

std::vector<std::string> parents_of(const std::string& path) {
    std::vector<std::string> out;
    for (std::size_t i = path.find('/'); i != std::string::npos; i = path.find('/', i + 1)) out.push_back(path.substr(0, i));
    return out;
}

// Files to remove and to put in the project's folder. First everything is
// checked and written aside, then all of it takes its place.
class Moves {
public:
    explicit Moves(const std::string& dir) : dir_(dir) {}
    ~Moves() {
        std::error_code ec;
        fs::remove_all(waiting_room(dir_), ec);
    }

    void remove(const std::string& path) { gone_.insert(path); }

    bool put(git_repository* repo, const std::string& path, const git_oid& id, std::string& error) {
        Blob blob;
        git_blob_filter_options options;
        git_blob_filter_options_init(&options, GIT_BLOB_FILTER_OPTIONS_VERSION);
        // Otherwise it leaves `text` empty for a picture or a sound. The
        // filters themselves leave alone what is not text.
        options.flags &= ~static_cast<std::uint32_t>(GIT_BLOB_FILTER_CHECK_FOR_BINARY);
        git_buf text = GIT_BUF_INIT;
        if (git_blob_lookup(blob.out(), repo, &id) || git_blob_filter(&text, blob, path.c_str(), &options)) {
            return failed(error, "Não foi possível ler \"" + path + "\" no histórico");
        }
        const bool ok = put(path, text.ptr, text.size, error);
        git_buf_dispose(&text);
        return ok;
    }

    bool put(const std::string& path, const char* data, std::size_t size, std::string& error) {
        std::error_code ec;
        fs::create_directories(waiting_room(dir_), ec);
        const fs::path aside = waiting_room(dir_) / std::to_string(put_.size());
        if (ec || !write_file(aside, data, size, ec)) return fail(error, "Não foi possível escrever \"" + path + "\": " + reason(ec));
        put_.emplace_back(path, aside);
        return true;
    }

    // Whether something that is not to be removed stands in the way.
    bool check(std::string& error) const {
        const auto blocked = [&](const std::string& by) {
            return fail(error, "\"" + by + "\" está no lugar de outro arquivo e não faz parte de nenhuma versão. Tire-o daí, ou mude o nome dele");
        };
        std::error_code ec;
        for (const auto& [path, aside] : put_) {
            bool through_link = false;
            for (const std::string& up : parents_of(path)) {
                const fs::file_status s = fs::symlink_status(local(dir_, up), ec);
                if (fs::is_symlink(s)) through_link = true;
                if (through_link) break;
                if (fs::exists(s) && !fs::is_directory(s) && !gone_.count(up)) return blocked(up);
            }
            if (through_link || !fs::is_directory(fs::symlink_status(local(dir_, path), ec))) continue;
            for (fs::recursive_directory_iterator it(local(dir_, path), ec), end; !ec && it != end; it.increment(ec)) {
                const std::string inside = it->path().lexically_relative(fs::u8path(dir_)).generic_u8string();
                if (!fs::is_directory(it->symlink_status()) && !gone_.count(inside)) return blocked(inside);
            }
        }
        return true;
    }

    bool finish(std::string& error) {
        std::error_code ec;
        const auto broken = [&](const std::string& path) {
            return fail(error, "Não foi possível mudar \"" + path + "\": " + reason(ec) + ". O que já estava salvo continua no histórico");
        };
        for (const std::string& path : gone_) {
            if (!fs::remove(local(dir_, path), ec) && ec) return broken(path);
            std::vector<std::string> up = parents_of(path);
            for (auto it = up.rbegin(); it != up.rend(); ++it) {
                std::error_code full;
                if (!fs::remove(local(dir_, *it), full)) break;  // git keeps no empty folders
            }
        }
        for (const auto& [path, aside] : put_) {
            std::vector<std::string> all = parents_of(path);
            all.push_back(path);
            // A link in the way goes: through it, something elsewhere would change.
            for (const std::string& p : all) {
                if (fs::is_symlink(fs::symlink_status(local(dir_, p), ec)) && !fs::remove(local(dir_, p), ec)) return broken(p);
            }
            const fs::path to = local(dir_, path);
            if (fs::is_directory(fs::symlink_status(to, ec)) && !remove_empty(to, ec)) return broken(path);
            fs::create_directories(to.parent_path(), ec);
            if (!ec) fs::rename(aside, to, ec);
            if (ec) return broken(path);
        }
        return true;
    }

private:
    static bool remove_empty(const fs::path& folder, std::error_code& ec) {
        std::vector<fs::path> inside;
        for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) inside.push_back(it->path());
        for (const fs::path& p : inside) {
            if (fs::is_directory(fs::symlink_status(p, ec)) && !remove_empty(p, ec)) return false;
        }
        return !ec && fs::remove(folder, ec);
    }

    const std::string dir_;
    std::set<std::string> gone_;
    std::vector<std::pair<std::string, fs::path>> put_;
};

// The version may be from before a .gitignore: what it leaves out now must
// not enter the history then. Notes it in .git/info/exclude.
bool keep_ignoring(const std::string& dir, git_repository* repo, std::string& error) {
    git_status_options options;
    git_status_options_init(&options, GIT_STATUS_OPTIONS_VERSION);
    options.show = GIT_STATUS_SHOW_WORKDIR_ONLY;
    options.flags = GIT_STATUS_OPT_INCLUDE_IGNORED | GIT_STATUS_OPT_INCLUDE_UNTRACKED | GIT_STATUS_OPT_RECURSE_UNTRACKED_DIRS |
                    GIT_STATUS_OPT_EXCLUDE_SUBMODULES;
    StatusList list;
    const std::string what = "Não foi possível guardar a lista de arquivos ignorados";
    if (git_status_list_new(list.out(), repo, &options)) return failed(error, what);
    const fs::path file = local(dir, ".git/info/exclude");
    std::string text;
    if (is_file(file) && !read_file(file, text)) return fail(error, what);
    if (!text.empty() && text.back() != '\n') text += '\n';
    const std::size_t before = text.size();
    for (std::size_t i = 0; i < git_status_list_entrycount(list); ++i) {
        const git_status_entry* e = git_status_byindex(list, i);
        if (!(e->status & GIT_STATUS_IGNORED) || !e->index_to_workdir) continue;
        std::string rule = "/";
        for (const char c : std::string(e->index_to_workdir->new_file.path)) {
            if (static_cast<unsigned char>(c) < ' ') {
                rule += '?';  // a rule is one line
                continue;
            }
            if (std::string("\\*?[ ").find(c) != std::string::npos) rule += '\\';
            rule += c;
        }
        if (("\n" + text).find("\n" + rule + "\n") == std::string::npos) text += rule + "\n";
    }
    if (text.size() == before) return true;
    std::error_code ec;
    fs::create_directories(file.parent_path(), ec);
    const fs::path aside = waiting_room(dir) / "exclude";
    if (!ec) fs::create_directories(waiting_room(dir), ec);
    if (!ec && write_file(aside, text.data(), text.size(), ec)) fs::rename(aside, file, ec);
    return !ec || fail(error, what + ": " + reason(ec));
}

bool blank(const std::string& s) { return s.find_first_not_of(" \t\r\n") == std::string::npos; }

bool unsaved(const std::string& path, const std::string& doing, std::string& error) {
    return fail(error, "\"" + path + "\" mudou e ainda não está em nenhuma versão. Salve uma versão antes de " + doing);
}

// Makes ready what is needed for the files of `now` to be those of `target`, but `except`.
// `rules_change`: a .gitignore is one of them.
bool plan_files(const std::string& dir, git_repository* repo, git_tree* now, git_tree* target, const std::string& except,
                const std::string& doing, Moves& moves, bool& rules_change, std::string& error) {
    // What is different between the last version and that one. Submodules stay.
    struct Step {
        bool had = false, has = false;
        git_oid old_id{}, new_id{};
    };
    std::map<std::string, Step> steps;
    DiffList list;
    if (git_diff_tree_to_tree(list.out(), repo, now, target, nullptr)) return failed(error, "Não foi possível comparar as versões");
    for (std::size_t i = 0; i < git_diff_num_deltas(list); ++i) {
        const git_diff_delta* d = git_diff_get_delta(list, i);
        const auto note = [&](const git_diff_file& f, bool Step::*there, git_oid Step::*blob) {
            if (f.mode == GIT_FILEMODE_UNREADABLE || f.mode == GIT_FILEMODE_COMMIT) return;
            Step& step = steps[f.path];
            step.*there = true;
            step.*blob = f.id;
        };
        note(d->old_file, &Step::had, &Step::old_id);
        note(d->new_file, &Step::has, &Step::new_id);
    }

    for (const auto& [path, step] : steps) {
        if (!safe(path)) return fail(error, "Essa versão tem um caminho que não é permitido: " + path);
        if (fs::u8path(path).filename() == ".gitignore") rules_change = true;
        if (path == except) continue;
        if (is_file(dir, path)) {
            if (step.has && same(repo, path, step.new_id)) continue;
            if (!step.had) continue;  // ignored, or made just now: it stays
            if (!same(repo, path, step.old_id)) return unsaved(path, doing, error);
            if (!step.has) moves.remove(path);
        }
        if (step.has && !moves.put(repo, path, step.new_id, error)) return false;
    }
    return true;
}

// Puts what is ready in its place, and the branch at `version`, which has the files of `made`; null: it stays.
bool land(const std::string& dir, git_repository* repo, Moves& moves, bool rules_change, git_tree* made, const git_oid* version,
          const std::string& note, std::string& error) {
    if (!moves.check(error) || (rules_change && !keep_ignoring(dir, repo, error)) || !moves.finish(error)) return false;
    if (!version) return true;
    Ref branch, moved;
    if (git_repository_head(branch.out(), repo) || git_reference_set_target(moved.out(), branch, version, note.c_str())) {
        return failed(error, "Os arquivos mudaram, mas a versão nova não foi salva");
    }
    // Only makes the next comparison faster, and shows nothing staged on a PC.
    Index index;
    if (!git_repository_index(index.out(), repo) && !git_index_read_tree(index, made)) git_index_write(index);
    return true;
}

bool move_to(const std::string& dir, git_repository* repo, git_tree* now, git_tree* made, const git_oid& version,
             const std::string& note, const std::string& doing, std::string& error) {
    Moves moves(dir);
    bool rules_change = false;
    return plan_files(dir, repo, now, made, "", doing, moves, rules_change, error) &&
           land(dir, repo, moves, rules_change, made, &version, note, error);
}

bool with_own(git_repository* repo, git_tree* tree, const Own& own, git_oid& out) {
    Builder builder;
    git_oid blob;
    if (git_treebuilder_new(builder.out(), repo, tree)) return false;
    if (own.exists) {
        if (git_blob_create_from_buffer(&blob, repo, own.text.data(), own.text.size()) ||
            git_treebuilder_insert(nullptr, builder, own.path.c_str(), &blob, GIT_FILEMODE_BLOB)) {
            return false;
        }
    } else if (git_treebuilder_get(builder, own.path.c_str()) && git_treebuilder_remove(builder, own.path.c_str())) {
        return false;
    }
    return !git_treebuilder_write(&out, builder);
}

bool text_at(git_repository* repo, git_tree* tree, const std::string& path, bool& exists, std::string& text, std::string& error) {
    exists = false;
    text.clear();
    Entry entry;
    Blob blob;
    if (!tree || git_tree_entry_bypath(entry.out(), tree, path.c_str()) || git_tree_entry_type(entry) != GIT_OBJECT_BLOB) return true;
    if (git_blob_lookup(blob.out(), repo, git_tree_entry_id(entry))) {
        return failed(error, "Não foi possível ler \"" + path + "\" no histórico");
    }
    exists = true;
    text.assign(static_cast<const char*>(git_blob_rawcontent(blob)), static_cast<std::size_t>(git_blob_rawsize(blob)));
    return true;
}

git_diff_options one_file(char** path) {
    git_diff_options options;
    git_diff_options_init(&options, GIT_DIFF_OPTIONS_VERSION);
    options.flags = GIT_DIFF_INCLUDE_UNTRACKED | GIT_DIFF_RECURSE_UNTRACKED_DIRS | GIT_DIFF_SHOW_UNTRACKED_CONTENT |
                    GIT_DIFF_DISABLE_PATHSPEC_MATCH | GIT_DIFF_IGNORE_SUBMODULES;
    options.max_size = git_off_t{1024} * 1024;
    options.pathspec = {path, 1};
    return options;
}

// Takes the lines out of a libgit2 diff.
bool read_diff(git_diff* list, Diff& out) {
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
            return add(*static_cast<Diff*>(p), {'@', h->old_start, h->new_start, std::string(h->header, h->header_len)});
        }
        static int line(const git_diff_delta*, const git_diff_hunk*, const git_diff_line* l, void* p) {
            if (l->origin != '+' && l->origin != '-' && l->origin != ' ') return 0;  // about the end of the file
            return add(*static_cast<Diff*>(p),
                       {l->origin, l->old_lineno, l->new_lineno, std::string(l->content, l->content_len)});
        }
    };
    return !git_diff_foreach(list, nullptr, Hooks::binary, Hooks::hunk, Hooks::line, &out) || out.cut;
}

bool tree_diff(git_repository* repo, git_tree* before, git_tree* after, const std::string& path, Diff& out, std::string& error) {
    out = Diff{};
    char* only = const_cast<char*>(path.c_str());
    const git_diff_options options = one_file(&only);
    DiffList list;
    return (!git_diff_tree_to_tree(list.out(), repo, before, after, &options) && read_diff(list, out)) ||
           failed(error, "Não foi possível comparar os arquivos");
}

}  // namespace internal
using namespace internal;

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
    if (!open(dir, repo, error) || !may_write(repo, error) || !folder_changes(dir, repo, found, error)) return false;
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
    if (!version.empty()) {
        Tree before, after;
        return version_trees(repo, version, before, after, error) && tree_diff(repo, before, after, path, out, error);
    }
    char* only = const_cast<char*>(path.c_str());
    const git_diff_options options = one_file(&only);
    const std::string what = "Não foi possível comparar os arquivos";
    DiffList list;
    {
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
    }
    return read_diff(list, out) || failed(error, what);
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
    if (!open(dir, repo, error) || !may_write(repo, error) || !folder_changes(dir, repo, found, error)) return false;
    const auto change = found.find(path);
    if (change == found.end() || path.back() == '/') return fail(error, "Não há mudança em \"" + path + "\"");
    const std::string what = "Não foi possível desfazer \"" + path + "\"";
    if (change->second == 'N') {
        std::error_code ec;
        if (!fs::remove(local(dir, path), ec)) return fail(error, what + ": " + ec.message());
        return true;
    }
    Tree last;
    Entry entry;
    if (!head_tree(repo, last, error)) return false;
    if (git_tree_entry_bypath(entry.out(), last, path.c_str())) return failed(error, what);
    Moves moves(dir);
    return moves.put(repo, path, *git_tree_entry_id(entry), error) && moves.check(error) && moves.finish(error);
}

bool file_at(const std::string& dir, const std::string& version, const std::string& path, bool& exists, std::string& text,
             std::string& error) {
    exists = false;
    text.clear();
    Repo repo;
    Tree before, tree;
    if (!open(dir, repo, error)) return false;
    if (!(version.empty() ? head_tree(repo, tree, error) : version_trees(repo, version, before, tree, error))) return false;
    return text_at(repo, tree, path, exists, text, error);
}

bool go_back(const std::string& dir, const std::string& version, const Own& own, const std::string& message,
             const Author& author, std::string& id, std::string& error) {
    id.clear();
    const std::string what = "Não foi possível voltar para essa versão", doing = "voltar";
    Repo repo;
    Commit last;
    Tree before, target, now, made;
    if (!open(dir, repo, error) || !may_write(repo, error) || !version_trees(repo, version, before, target, error) ||
        !head(repo, last, error) || !head_tree(repo, now, error)) {
        return false;
    }
    Signature who;
    if (git_signature_now(who.out(), author.name.c_str(), author.email.c_str())) {
        return fail(error, "Nome ou e-mail não aceito: preencha os dois");
    }

    Moves moves(dir);
    bool rules_change = false;
    if (!plan_files(dir, repo, now, target, own.path, doing, moves, rules_change, error)) return false;

    // The new version: that one, with the file that has its own text.
    git_oid tree_id = *git_tree_id(target);
    if (!own.path.empty()) {
        Entry entry;
        const bool had = !git_tree_entry_bypath(entry.out(), now, own.path.c_str());
        const bool there = is_file(dir, own.path);
        if (there && had && !same(repo, own.path, *git_tree_entry_id(entry))) return unsaved(own.path, doing, error);
        if (!there || had) {
            if (own.exists && !moves.put(own.path, own.text.data(), own.text.size(), error)) return false;
            if (!own.exists && there) moves.remove(own.path);
            if (!with_own(repo, target, own, tree_id)) return failed(error, what);
        }
    }
    const bool different = !git_oid_equal(&tree_id, git_tree_id(now));
    git_oid commit_id;
    const git_commit* parents[] = {last};
    if (git_tree_lookup(made.out(), repo, &tree_id) ||
        (different && git_commit_create(&commit_id, repo, nullptr, who, who, "UTF-8", message.c_str(), made, 1, parents))) {
        return failed(error, what);
    }

    if (!land(dir, repo, moves, rules_change, made, different ? &commit_id : nullptr, message, error)) return false;
    if (different) id = git_oid_tostr_s(&commit_id);
    return true;
}

}  // namespace stone::git
