// The history of a project elsewhere (see stone/git.hpp): libgit2 does git's
// side of the conversation, and Http makes the requests.
#include <git2/sys/errors.h>
#include <git2/sys/transport.h>

#include <string>
#include <utility>
#include <vector>

#include "git_internal.hpp"

namespace stone::git {
namespace fs = std::filesystem;
using namespace internal;

namespace {

using GitRemote = Owned<git_remote, git_remote_free>;

// One conversation, and what libgit2 cannot tell in its errors.
struct Call {
    Call(Http& h, const Progress& p, std::int64_t most) : http(h), progress(p), limit(most) {}
    Http& http;
    const Progress& progress;
    std::int64_t limit;  // of bytes to receive
    std::int64_t done = 0, total = 0;
    bool cancelled = false, too_large = false;
    std::string error;    // from the connection
    std::string said;     // by the site, besides the answer
    std::string refused;  // why it did not take what was sent

    bool go_on() {
        if (!cancelled && !progress(done, total)) cancelled = true;
        return !cancelled;
    }
};

// What libgit2 calls to make requests. A stream is one request and its
// answer; there is never more than one, so its memory is the connection's.
struct Connection {
    git_smart_subtransport base;
    git_smart_subtransport_stream stream;
    Call* call;
};

int stop(const Call& call) {
    git_error_set_str(GIT_ERROR_NET, call.error.empty() ? "stopped" : call.error.c_str());
    return -1;
}

int stream_read(git_smart_subtransport_stream* s, char* buffer, std::size_t size, std::size_t* read) {
    Call& call = *reinterpret_cast<Connection*>(s->subtransport)->call;
    *read = 0;
    if (!call.go_on()) return stop(call);
    const long n = call.http.read(buffer, size, call.error);
    if (n < 0) return stop(call);
    *read = static_cast<std::size_t>(n);
    return 0;
}

int stream_write(git_smart_subtransport_stream* s, const char* buffer, std::size_t size) {
    Call& call = *reinterpret_cast<Connection*>(s->subtransport)->call;
    return call.go_on() && call.http.write(buffer, size, call.error) ? 0 : stop(call);
}

void stream_free(git_smart_subtransport_stream* s) { reinterpret_cast<Connection*>(s->subtransport)->call->http.close(); }

int connection_action(git_smart_subtransport_stream** out, git_smart_subtransport* t, const char* url, git_smart_service_t service) {
    auto* c = reinterpret_cast<Connection*>(t);
    *out = nullptr;
    const std::string name = service == GIT_SERVICE_UPLOADPACK_LS || service == GIT_SERVICE_UPLOADPACK ? "git-upload-pack"
                                                                                                       : "git-receive-pack";
    const bool ask = service == GIT_SERVICE_UPLOADPACK_LS || service == GIT_SERVICE_RECEIVEPACK_LS;
    if (!c->call->go_on() || !c->call->http.open(url + (ask ? "/info/refs?service=" + name : "/" + name),
                                                 ask ? "" : "application/x-" + name + "-request", c->call->error)) {
        return stop(*c->call);
    }
    c->stream = {t, stream_read, stream_write, stream_free};
    *out = &c->stream;
    return 0;
}

int connection_close(git_smart_subtransport*) { return 0; }

void connection_free(git_smart_subtransport* t) { delete reinterpret_cast<Connection*>(t); }

int make_connection(git_smart_subtransport** out, git_transport*, void* call) {
    auto* c = new Connection{};
    c->base = {connection_action, connection_close, connection_free};
    c->call = static_cast<Call*>(call);
    *out = &c->base;
    return 0;
}

int make_transport(git_transport** out, git_remote* owner, void* call) {
    git_smart_subtransport_definition definition = {make_connection, 1, call};
    return git_transport_smart(out, owner, &definition);
}

int on_said(const char* text, int size, void* call) {
    std::string& said = static_cast<Call*>(call)->said;
    if (said.size() < 10000) said.append(text, static_cast<std::size_t>(size));
    return 0;
}

int on_received(const git_indexer_progress* p, void* payload) {
    Call& call = *static_cast<Call*>(payload);
    call.done = p->received_objects, call.total = p->total_objects;
    if (static_cast<std::int64_t>(p->received_bytes) > call.limit) call.too_large = true;
    return call.too_large || !call.go_on() ? -1 : 0;
}

int on_sent(unsigned current, unsigned total, std::size_t, void* payload) {
    Call& call = *static_cast<Call*>(payload);
    call.done = current, call.total = total;
    return call.go_on() ? 0 : -1;
}

int on_answer(const char*, const char* why, void* call) {
    if (why) static_cast<Call*>(call)->refused = why;
    return 0;
}

git_remote_callbacks callbacks(Call& call) {
    git_remote_callbacks c;
    git_remote_init_callbacks(&c, GIT_REMOTE_CALLBACKS_VERSION);
    c.transport = make_transport;
    c.sideband_progress = on_said;
    c.transfer_progress = on_received;
    c.push_transfer_progress = on_sent;
    c.push_update_reference = on_answer;
    c.payload = &call;
    return c;
}

std::string size_text(std::int64_t bytes) { return std::to_string(bytes >> 20) + " MB"; }

bool call_failed(const Call& call, const std::string& what, std::string& error) {
    if (call.cancelled) return fail(error, "Cancelado");
    if (call.too_large) return fail(error, "O repositório passa de " + size_text(call.limit));
    if (!call.error.empty()) return fail(error, call.error);
    return failed(error, what);
}

const std::string kReceiveFirst = "Há versões novas no GitHub. Receba antes, e depois envie as suas";

// What the site said when it did not take the versions.
std::string explain(const Call& call) {
    const std::string all = call.refused + "\n" + call.said;
    const auto has = [&](const char* text) { return all.find(text) != std::string::npos; };
    if (has("GH007") || has("email privacy")) {
        return "O GitHub recusou porque sua conta protege o e-mail e ele está nas versões. Em github.com/settings/emails, "
               "desmarque \"Block command line pushes that expose my email\", ou use o e-mail anônimo nas próximas versões";
    }
    if (has("GH001")) return "O GitHub recusou: há um arquivo de mais de 100 MB em alguma versão";
    if (has("workflow` scope")) {
        return "O GitHub não deixa um app mudar os arquivos de .github/workflows. Envie essa mudança pelo PC";
    }
    if (has("fetch first") || has("non-fast-forward")) return kReceiveFirst;
    std::string why = call.refused;
    if (why.find("hook declined") != std::string::npos && !call.said.empty()) why += ": " + call.said;
    return "O GitHub recusou o envio: " + why;
}

// The project's branch, even before the first version.
bool branch_name(git_repository* repo, std::string& name, std::string& error) {
    Ref head;
    if (git_reference_lookup(head.out(), repo, "HEAD") || git_reference_type(head) != GIT_REFERENCE_SYMBOLIC) {
        return fail(error, "Este histórico está fora de um ramo; no PC, use git switch para voltar a um");
    }
    name = git_reference_symbolic_target(head);
    const std::string prefix = "refs/heads/";
    if (name.rfind(prefix, 0) != 0) return fail(error, "O ramo deste histórico não pode ser usado: " + name);
    name = name.substr(prefix.size());
    return true;
}

// Where the branch was, there, in the last conversation.
std::string there(const std::string& branch) { return "refs/remotes/origin/" + branch; }

// The file with the project's settings, which every function here writes by itself:
// what `open` adds is only for the memory.
bool settings(const std::string& dir, Config& config, std::string& error) {
    if (git_config_open_ondisk(config.out(), local(dir, ".git/config").string().c_str())) {
        return failed(error, "Não foi possível ler as configurações do histórico");
    }
    return true;
}

bool address(const std::string& dir, std::string& url, std::string& error) {
    Config config;
    if (!settings(dir, config, error)) return false;
    git_buf value = GIT_BUF_INIT;
    url.clear();
    if (!git_config_get_string_buf(&value, config, "remote.origin.url")) url = value.ptr;
    git_buf_dispose(&value);
    return true;
}

// Made for one conversation: neither the other addresses in the project's
// settings, nor what they say to put instead of this one, count.
bool make_remote(git_repository* repo, const std::string& url, GitRemote& out) {
    git_remote_create_options made;
    git_remote_create_options_init(&made, GIT_REMOTE_CREATE_OPTIONS_VERSION);
    made.repository = repo;
    made.flags = GIT_REMOTE_CREATE_SKIP_INSTEADOF | GIT_REMOTE_CREATE_SKIP_DEFAULT_FETCHSPEC;
    return !git_remote_create_with_opts(out.out(), url.c_str(), &made);
}

// A branch of the other place, and whether it is there.
struct There {
    std::string branch;
    bool exists = false;
};

// Brings `to.branch`, or the main one if it is empty, to refs/remotes/origin.
bool bring(git_repository* repo, const std::string& url, There& to, Call& call, std::string& error) {
    const std::string what = "Não foi possível conferir o GitHub";
    git_fetch_options options;
    git_fetch_options_init(&options, GIT_FETCH_OPTIONS_VERSION);
    options.callbacks = callbacks(call);
    options.prune = GIT_FETCH_NO_PRUNE;
    options.update_fetchhead = 0;
    options.download_tags = GIT_REMOTE_DOWNLOAD_TAGS_NONE;
    options.follow_redirects = GIT_REMOTE_REDIRECT_NONE;
    git_remote_connect_options connect;
    git_remote_connect_options_init(&connect, GIT_REMOTE_CONNECT_OPTIONS_VERSION);
    connect.callbacks = options.callbacks;
    connect.follow_redirects = GIT_REMOTE_REDIRECT_NONE;
    GitRemote remote;
    const git_remote_head** heads = nullptr;
    std::size_t count = 0;
    if (!make_remote(repo, url, remote) || git_remote_connect_ext(remote, GIT_DIRECTION_FETCH, &connect) ||
        git_remote_ls(&heads, &count, remote)) {
        return call_failed(call, what, error);
    }
    if (to.branch.empty()) {
        git_buf name = GIT_BUF_INIT;
        const std::string prefix = "refs/heads/";
        if (!git_remote_default_branch(&name, remote) && std::string(name.ptr).rfind(prefix, 0) == 0) {
            to.branch = name.ptr + prefix.size();
        }
        git_buf_dispose(&name);
        if (to.branch.empty()) return true;
    }
    const std::string from = "refs/heads/" + to.branch;
    to.exists = false;
    for (std::size_t i = 0; i < count; ++i) to.exists |= heads[i]->name == from;
    if (!to.exists) {
        git_reference_remove(repo, there(to.branch).c_str());  // gone there, or never sent
            return true;
    }
    std::string spec = "+" + from + ":" + there(to.branch);
    char* specs[] = {spec.data()};
    const git_strarray list = {specs, 1};
    if (git_remote_fetch(remote, &list, &options, "fetch")) return call_failed(call, what, error);
    return true;
}

// The version in a reference; null if there is none.
bool version_at(git_repository* repo, const std::string& name, Commit& out, std::string& error) {
    git_oid id;
    const int rc = git_reference_name_to_id(&id, repo, name.c_str());
    if (rc == GIT_ENOTFOUND) return true;
    if (rc || git_commit_lookup(out.out(), repo, &id)) return failed(error, "Não foi possível ler o histórico");
    return true;
}

bool count(git_repository* repo, const std::string& branch, int& to_send, int& to_receive, std::string& error) {
    Commit here, over;
    to_send = to_receive = 0;
    if (!head(repo, here, error) || !version_at(repo, there(branch), over, error)) return false;
    const auto all = [&](const git_commit* last, int& n) {
        Walk walk;
        git_oid id;
        if (git_revwalk_new(walk.out(), repo) || git_revwalk_push(walk, git_commit_id(last))) return false;
        int rc = 0;
        while (!(rc = git_revwalk_next(&id, walk))) ++n;
        return rc == GIT_ITEROVER;
    };
    std::size_t ahead = 0, behind = 0;
    bool ok = true;
    if (here && over) {
        ok = !git_graph_ahead_behind(&ahead, &behind, repo, git_commit_id(here), git_commit_id(over));
        to_send = static_cast<int>(ahead), to_receive = static_cast<int>(behind);
    } else if (here) {
        ok = all(here, to_send);
    } else if (over) {
        ok = all(over, to_receive);
    }
    return ok || failed(error, "Não foi possível ler o histórico");
}

bool connected(const std::string& dir, std::string& url, std::string& error) {
    if (!address(dir, url, error)) return false;
    return !url.empty() || fail(error, "Este projeto não está ligado ao GitHub");
}

}  // namespace

bool set_remote(const std::string& dir, const std::string& url, std::string& error) {
    Repo repo;
    Config config;
    std::string branch;
    if (!open(dir, repo, error) || !settings(dir, config, error) || !branch_name(repo, branch, error)) return false;
    const std::string what = "Não foi possível guardar o endereço";
    for (const char* key : {"remote.origin.url", "remote.origin.pushurl", "remote.origin.fetch"}) {
        const int rc = git_config_delete_multivar(config, key, ".*");
        if (rc && rc != GIT_ENOTFOUND) return failed(error, what);
    }
    // What is known of the other place goes with it.
    git_reference_remove(repo, there(branch).c_str());
    if (url.empty()) {
        for (const std::string& key : {"branch." + branch + ".remote", "branch." + branch + ".merge"}) {
            git_config_delete_entry(config, key.c_str());
        }
            return true;
    }
    // As git would write them, for a PC.
    if (git_config_set_string(config, "remote.origin.url", url.c_str()) ||
        git_config_set_string(config, "remote.origin.fetch", "+refs/heads/*:refs/remotes/origin/*") ||
        git_config_set_string(config, ("branch." + branch + ".remote").c_str(), "origin") ||
        git_config_set_string(config, ("branch." + branch + ".merge").c_str(), ("refs/heads/" + branch).c_str())) {
        return failed(error, what);
    }
    return true;
}

bool remote(const std::string& dir, Remote& out, std::string& error) {
    out = {};
    Repo repo;
    if (!open(dir, repo, error) || !address(dir, out.url, error)) return false;
    if (out.url.empty() || git_repository_head_detached(repo) == 1) return true;
    Commit last;
    if (!branch_name(repo, out.branch, error) || !version_at(repo, there(out.branch), last, error)) return false;
    if (last) out.last = git_oid_tostr_s(git_commit_id(last));
    return count(repo, out.branch, out.to_send, out.to_receive, error);
}

bool fetch(const std::string& dir, Http& http, const Progress& progress, std::string& error, Limits limits) {
    Repo repo;
    std::string url;
    There to;
    Call call(http, progress, limits.bytes);
    return open(dir, repo, error) && connected(dir, url, error) && branch_name(repo, to.branch, error) &&
           bring(repo, url, to, call, error);
}

namespace {

// What the version has is within the limits, and its names stay in the folder.
bool acceptable(git_repository* repo, git_tree* tree, const Limits& limits, std::string& error) {
    struct Sum {
        git_repository* repo;
        const Limits& limits;
        int files = 0;
        std::int64_t bytes = 0;
        std::string bad;
    } sum{repo, limits, 0, 0, ""};
    const int rc = git_tree_walk(
        tree, GIT_TREEWALK_PRE,
        [](const char* folder, const git_tree_entry* entry, void* payload) {
            Sum& s = *static_cast<Sum*>(payload);
            const std::string path = std::string(folder) + git_tree_entry_name(entry);
            if (!safe(path)) {
                s.bad = path;
                return -1;
            }
            if (git_tree_entry_type(entry) != GIT_OBJECT_BLOB) return 0;
            Blob blob;
            if (git_blob_lookup(blob.out(), s.repo, git_tree_entry_id(entry))) return -1;
            s.bytes += static_cast<std::int64_t>(git_blob_rawsize(blob));
            return ++s.files > s.limits.files || s.bytes > s.limits.bytes ? -1 : 0;
        },
        &sum);
    if (!sum.bad.empty()) return fail(error, "O repositório tem um caminho que não é permitido: " + sum.bad);
    if (sum.files > limits.files) return fail(error, "O repositório tem mais de " + std::to_string(limits.files) + " arquivos");
    if (sum.bytes > limits.bytes) return fail(error, "O repositório passa de " + size_text(limits.bytes));
    return !rc || failed(error, "Não foi possível ler o repositório");
}

// Both histories: here, there (null when nothing came from there) and where they parted.
struct Meeting {
    std::string branch;
    Commit here, there, before;
};

bool meet(git_repository* repo, Meeting& m, std::string& error) {
    if (!branch_name(repo, m.branch, error) || !head(repo, m.here, error) || !version_at(repo, there(m.branch), m.there, error)) {
        return false;
    }
    if (!m.here || !m.there) return true;
    git_oid id;
    const int rc = git_merge_base(&id, repo, git_commit_id(m.here), git_commit_id(m.there));
    if (rc == GIT_ENOTFOUND) {
        return fail(error, "O repositório no GitHub é de outro projeto: as versões dele não têm nada em comum com as daqui");
    }
    return (!rc && !git_commit_lookup(m.before.out(), repo, &id)) || failed(error, "Não foi possível ler o histórico");
}

// The tree of a version, with the file `own` as given.
bool side_tree(git_repository* repo, const git_commit* version, const Own& own, Tree& out) {
    if (own.path.empty()) return !git_commit_tree(out.out(), version);
    Tree whole;
    git_oid id;
    return !git_commit_tree(whole.out(), version) && with_own(repo, whole, own, id) && !git_tree_lookup(out.out(), repo, &id);
}

// Settles what did not join, or lists all of it if `choices` is not enough.
bool settle(git_index* index, const std::vector<Choice>& choices, std::vector<Conflict>& conflicts, std::string& error) {
    struct Clash {
        std::string path;
        bool here, there, before;
        git_index_entry ours, theirs;
    };
    std::vector<Clash> clashes;
    Owned<git_index_conflict_iterator, git_index_conflict_iterator_free> it;
    const std::string what = "Não foi possível juntar as versões";
    if (git_index_conflict_iterator_new(it.out(), index)) return failed(error, what);
    const git_index_entry *before = nullptr, *ours = nullptr, *theirs = nullptr;
    int rc = 0;
    while (!(rc = git_index_conflict_next(&before, &ours, &theirs, it))) {
        const git_index_entry* any = ours ? ours : theirs ? theirs : before;
        clashes.push_back({any->path, ours != nullptr, theirs != nullptr, before != nullptr, ours ? *ours : git_index_entry{},
                           theirs ? *theirs : git_index_entry{}});
    }
    if (rc != GIT_ITEROVER) return failed(error, what);
    const auto chosen = [&](const std::string& path) -> const Choice* {
        for (const Choice& c : choices) {
            if (c.path == path) return &c;
        }
        return nullptr;
    };
    bool all = true;
    for (const Clash& c : clashes) {
        all = all && chosen(c.path);
        const char changed = c.before ? 'M' : 'N';
        conflicts.push_back({c.path, c.here ? changed : 'D', c.there ? changed : 'D'});
    }
    if (!all) return true;
    conflicts.clear();
    for (Clash& c : clashes) {
        const bool theirs_wins = chosen(c.path)->theirs;
        if (git_index_conflict_remove(index, c.path.c_str())) return failed(error, what);
        if (!(theirs_wins ? c.there : c.here)) continue;
        git_index_entry e = theirs_wins ? c.theirs : c.ours;
        e.path = c.path.c_str();
        e.flags = 0;  // no longer one of the sides
        e.flags_extended = 0;
        if (git_index_add(index, &e)) return failed(error, what);
    }
    return true;
}

}  // namespace

bool push(const std::string& dir, Http& http, const Progress& progress, std::string& error) {
    Repo repo;
    std::string url;
    There to;
    Commit last;
    if (!open(dir, repo, error) || !connected(dir, url, error) || !may_write(repo, error) || !branch_name(repo, to.branch, error) ||
        !head(repo, last, error)) {
        return false;
    }
    if (!last) return fail(error, "Salve uma versão antes de enviar");
    Call asking(http, progress, Limits().bytes);
    int to_send = 0, to_receive = 0;
    if (!bring(repo, url, to, asking, error) || !count(repo, to.branch, to_send, to_receive, error)) return false;
    Meeting m;
    if (!meet(repo, m, error)) return false;
    if (to_receive) return fail(error, kReceiveFirst);
    if (!to_send) return true;

    Call call(http, progress, Limits().bytes);
    git_push_options options;
    git_push_options_init(&options, GIT_PUSH_OPTIONS_VERSION);
    options.callbacks = callbacks(call);
    options.follow_redirects = GIT_REMOTE_REDIRECT_NONE;
    // Without a "+", so never over what is there.
    const std::string name = "refs/heads/" + to.branch;
    std::string spec = name + ":" + name;
    char* specs[] = {spec.data()};
    const git_strarray list = {specs, 1};
    GitRemote remote;
    const bool ok = make_remote(repo, url, remote) && !git_remote_push(remote, &list, &options);
    if (!call.refused.empty()) return fail(error, explain(call));
    if (!ok) return call_failed(call, "Não foi possível enviar", error);
    Ref now;
    if (git_reference_create(now.out(), repo, there(to.branch).c_str(), git_commit_id(last), 1, "push")) {
        return failed(error, "As versões foram enviadas, mas não foi possível anotar isso");
    }
    return true;
}

bool sides(const std::string& dir, const std::string& path, Sides& out, std::string& error) {
    out = {};
    Repo repo;
    Meeting m;
    if (!open(dir, repo, error) || !meet(repo, m, error)) return false;
    for (const auto& [version, own] : {std::pair{m.before.p, &out.before}, {m.here.p, &out.here}, {m.there.p, &out.there}}) {
        own->path = path;
        Tree tree;
        if (version && git_commit_tree(tree.out(), version)) return failed(error, "Não foi possível ler o histórico");
        if (!text_at(repo, tree, path, own->exists, own->text, error)) return false;
    }
    return true;
}

bool receive(const std::string& dir, const std::vector<Choice>& choices, const Sides& own, const Author& author,
             std::vector<Conflict>& conflicts, std::string& error) {
    conflicts.clear();
    Repo repo;
    Meeting m;
    if (!open(dir, repo, error) || !may_write(repo, error) || !meet(repo, m, error)) return false;
    if (!m.there) return true;
    if (!m.here) return fail(error, "Salve uma versão antes de receber");
    if (git_oid_equal(git_commit_id(m.before), git_commit_id(m.there))) return true;  // it is all here
    const bool only_there = git_oid_equal(git_commit_id(m.before), git_commit_id(m.here));

    const std::string what = "Não foi possível juntar as versões";
    Tree before, here, there, now, made, received;
    if (!side_tree(repo, m.before, own.before, before) || !side_tree(repo, m.here, own.here, here) ||
        !side_tree(repo, m.there, own.there, there) || git_commit_tree(now.out(), m.here) ||
        git_commit_tree(received.out(), m.there)) {
        return failed(error, what);
    }
    // In memory: the project itself is never in the middle of joining. A
    // renamed file is one that went and one that came, so nothing is guessed.
    git_merge_options options;
    git_merge_options_init(&options, GIT_MERGE_OPTIONS_VERSION);
    options.flags = 0;
    Index index;
    if (git_merge_trees(index.out(), repo, before, here, there, &options)) return failed(error, what);
    if (!settle(index, choices, conflicts, error)) return false;
    if (!conflicts.empty()) return true;
    for (std::size_t i = 0; i < git_index_entrycount(index); ++i) {
        const std::string path = git_index_get_byindex(index, i)->path;
        for (std::size_t end = path.find('/'); end != std::string::npos; end = path.find('/', end + 1)) {
            const std::string folder = path.substr(0, end);
            if (git_index_get_bypath(index, folder.c_str(), 0)) {
                return fail(error, "\"" + folder + "\" é um arquivo de um lado e uma pasta do outro. Mude o nome de um deles antes de receber");
            }
        }
    }
    git_oid tree_id, id = *git_commit_id(m.there);
    if (git_index_write_tree_to(&tree_id, index, repo) || git_tree_lookup(made.out(), repo, &tree_id)) return failed(error, what);
    if (!acceptable(repo, made, Limits(), error)) return false;
    const std::string message = "Junta com o GitHub";
    if (!only_there || !git_oid_equal(&tree_id, git_tree_id(received))) {
        Signature who;
        if (git_signature_now(who.out(), author.name.c_str(), author.email.c_str())) {
            return fail(error, "Nome ou e-mail não aceito: preencha os dois");
        }
        const git_commit* both[] = {m.here, m.there};
        const git_commit* one[] = {m.there};
        if (git_commit_create(&id, repo, nullptr, who, who, "UTF-8", message.c_str(), made, only_there ? 1 : 2,
                              only_there ? one : both)) {
            return failed(error, what);
        }
    }
    return move_to(dir, repo, now, made, id, message, "receber", error);
}

bool compare(const std::string& dir, const std::string& path, Diff& out, std::string& error) {
    out = {};
    Repo repo;
    Meeting m;
    Tree here, there;
    if (!open(dir, repo, error) || !meet(repo, m, error)) return false;
    if ((m.here && git_commit_tree(here.out(), m.here)) || (m.there && git_commit_tree(there.out(), m.there))) {
        return failed(error, "Não foi possível ler o histórico");
    }
    return tree_diff(repo, here, there, path, out, error);
}

bool clone(const std::string& dir, const std::string& url, Http& http, const Progress& progress, std::string& error,
           Limits limits) {
    std::error_code ec;
    const fs::path folder = fs::u8path(dir);
    if (fs::exists(fs::symlink_status(folder, ec))) return fail(error, "A pasta do projeto já existe");
    fs::create_directories(folder, ec);
    if (ec) return fail(error, "Não foi possível criar a pasta do projeto: " + ec.message());
    const bool ok = [&] {
        There from;
        Call call(http, progress, limits.bytes);
        {
            Repo repo;
            if (!create(dir, error) || !open(dir, repo, error) || !bring(repo, url, from, call, error)) return false;
            if (!from.exists) return fail(error, "Esse repositório está vazio: ainda não há nada para baixar");
            Commit last;
            Tree tree;
            Ref branch, head;
            const std::string name = "refs/heads/" + from.branch;
            if (!version_at(repo, there(from.branch), last, error)) return false;
            if (git_commit_tree(tree.out(), last)) return failed(error, "Não foi possível ler o repositório");
            if (!acceptable(repo, tree, limits, error)) return false;
            if (git_reference_symbolic_create(head.out(), repo, "HEAD", name.c_str(), 1, "clone")) {
                return failed(error, "Não foi possível guardar o histórico");
            }
            git_checkout_options options;
            git_checkout_options_init(&options, GIT_CHECKOUT_OPTIONS_VERSION);
            options.checkout_strategy = GIT_CHECKOUT_FORCE;
            if (git_checkout_tree(repo, reinterpret_cast<git_object*>(tree.p), &options) ||
                git_reference_create(branch.out(), repo, name.c_str(), git_commit_id(last), 1, "clone")) {
                return failed(error, "Não foi possível escrever os arquivos do projeto");
            }
        }
        // Forgets what was fetched, and it is the same as what is here.
        Repo repo;
        Ref now;
        Commit last;
        if (!set_remote(dir, url, error) || !open(dir, repo, error) || !head(repo, last, error)) return false;
        return !git_reference_create(now.out(), repo, there(from.branch).c_str(), git_commit_id(last), 1, "clone") ||
               failed(error, "Não foi possível guardar o histórico");
    }();
    if (!ok) fs::remove_all(folder, ec);
    return ok;
}

}  // namespace stone::git
