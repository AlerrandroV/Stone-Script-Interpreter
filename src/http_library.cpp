// `http` (SPEC 14.6): what scripts see. The host does the talking.
#include <algorithm>

#include "stone/http.hpp"
#include "stone/interpreter.hpp"
#include "stone/json.hpp"
#include "stone/natives.hpp"
#include "stone/runtime.hpp"

namespace stone {

namespace {

using Args = std::vector<Value>;

// One request, and then its answer.
struct RequestObject : HostObject {
    HttpClient& client;
    std::shared_ptr<HttpClient> keep;
    int id = 0;
    bool done = false, parsed = false;
    HttpResponse answer;
    Value json;
    std::string folder, file;  // http.Download

    explicit RequestObject(const std::shared_ptr<HttpClient>& c) : HostObject("request"), client(*c), keep(c) {
        method("Header", [this](Interpreter& in, Args& a, SourceLoc loc) {
            check_arity(in, a, 1, 1, "request.Header", loc);
            const std::string name = to_lower_ascii(in.to_text(a[0]));
            std::string text;
            bool found = false;
            for (const auto& [n, v] : answer.headers) {
                if (to_lower_ascii(n) != name) continue;
                text += (found ? ", " : "") + v;
                found = true;
            }
            return found ? Value::string(text) : Value::null();
        });
        method("Json", [this](Interpreter& in, Args& a, SourceLoc loc) {
            check_arity(in, a, 0, 0, "request.Json", loc);
            if (done && !parsed && answer.error.empty()) {
                std::string why;
                json = json_parse(answer.body, why);
                if (!why.empty()) answer.error = "a resposta não é JSON: " + why;
            }
            parsed = done;
            return json;
        });
        method("Cancel", [this](Interpreter& in, Args& a, SourceLoc loc) {
            check_arity(in, a, 0, 0, "request.Cancel", loc);
            if (!done) {
                client.cancel(id);
                answer.error = "cancelado";
                done = true;
            }
            return Value::null();
        });
    }

    bool get_member(Interpreter& in, const std::string& name, Value& out, SourceLoc loc) override {
        const std::string n = to_lower_ascii(name);
        if (n == "done") out = Value::boolean(done);
        else if (n == "ok") out = Value::boolean(done && answer.error.empty() && answer.status >= 200 && answer.status < 300);
        else if (n == "status") out = Value::integer(answer.status);
        else if (n == "text") out = Value::string(answer.body);
        else if (n == "error") out = Value::string(answer.error);
        else return HostObject::get_member(in, name, out, loc);
        return true;
    }

    void finish(HttpResponse response) {
        answer = std::move(response);
        done = true;
        if (file.empty() || !answer.error.empty() || answer.status < 200 || answer.status > 299) return;
        if (folder.empty()) answer.error = "este jogo não tem pasta de dados";
        else if (!write_data_file(folder, file, answer.body)) answer.error = "não foi possível gravar " + file;
        std::string().swap(answer.body);
    }
};

} // namespace

class HttpLibrary {
public:
    Runtime& rt;
    std::shared_ptr<HttpClient> client;
    std::map<int, std::shared_ptr<RequestObject>> flying;

    // An answer goes to its request even if the script dropped it: a
    // download is still wanted.
    void deliver() {
        for (auto& [id, answer] : client->answers()) {
            const auto it = flying.find(id);
            if (it == flying.end()) continue;
            if (!it->second->done) it->second->finish(std::move(answer));
            if (!it->second->file.empty()) ++rt.downloads;
            flying.erase(it);
        }
        for (auto it = flying.begin(); it != flying.end();) {
            if (!it->second->done && !rt.network()) it->second->finish({0, {}, "", "não há rede aqui"});
            if (it->second->done) it = flying.erase(it);
            else ++it;
        }
    }
};

void deliver_http(HttpLibrary& library) { library.deliver(); }

namespace {

bool is_token(const std::string& s) {
    for (const char c : s) {
        if (c <= ' ' || c > '~' || std::string("\"(),/:;<=>?@[\\]{}").find(c) != std::string::npos) return false;
    }
    return !s.empty();
}

// A list of names and values in turns, or an object with them.
Headers read_headers(Interpreter& in, const Value& v, const std::string& fn, SourceLoc loc) {
    Headers out;
    std::vector<std::pair<std::string, Value>> members;
    if (v.is_null()) return out;
    const auto* list = v.is_object() ? dynamic_cast<const ArrayObject*>(v.as_object().get()) : nullptr;
    if (list ? list->items.size() % 2 != 0 : !v.is_object() || !v.as_object()->members(in, members)) {
        in.fail(loc, fn + ": headers are a list of names and values, as [\"Accept\", \"text/plain\"]");
    }
    for (std::size_t i = 0; list && i < list->items.size(); i += 2) members.emplace_back(in.to_text(list->items[i]), list->items[i + 1]);
    for (const auto& [name, value] : members) {
        const std::string text = in.to_text(value), low = to_lower_ascii(name);
        bool good = is_token(name);
        for (const char* own : {"host", "content-length", "transfer-encoding", "connection"}) good = good && low != own;
        if (!good) in.fail(loc, fn + ": the header '" + name + "' cannot be sent");
        for (const char c : text) {
            if (c < ' ' || c > '~') in.fail(loc, fn + ": the header '" + name + "' has a line break or an accent");
        }
        out.emplace_back(name, text);
    }
    return out;
}

} // namespace

std::shared_ptr<HttpLibrary> register_http(Runtime& rt, const std::shared_ptr<HttpClient>& client) {
    auto lib = std::make_shared<HttpLibrary>(HttpLibrary{rt, client, {}});
    // The global lives as long as the runtime, which owns the library.
    HttpLibrary* l = lib.get();

    struct Http : HostObject {
        Runtime& rt;
        explicit Http(Runtime& r) : HostObject("http"), rt(r) {}
        bool get_member(Interpreter& in, const std::string& name, Value& out, SourceLoc loc) override {
            if (to_lower_ascii(name) != "available") return HostObject::get_member(in, name, out, loc);
            out = Value::boolean(rt.network());
            return true;
        }
    };
    auto http = std::make_shared<Http>(rt);

    // Where each argument of a call is; 0 where there is none.
    struct Shape {
        const char *name, *method;
        std::size_t least, url, body, headers, file;
    };
    static const Shape kShapes[] = {
        {"Get", "GET", 1, 0, 0, 1, 0},
        {"Post", "POST", 2, 0, 1, 2, 0},
        {"Request", "", 2, 1, 2, 3, 0},
        {"Download", "GET", 2, 0, 0, 2, 1},
    };
    for (const Shape& s : kShapes) {
        http->method(s.name, [l, &s](Interpreter& in, Args& a, SourceLoc loc) {
            const std::string fn = std::string("http.") + s.name;
            check_arity(in, a, s.least, s.headers + 1, fn.c_str(), loc);
            HttpRequest q;
            q.method = s.method;
            if (q.method.empty()) {
                q.method = in.to_text(a[0]);
                for (char& c : q.method) c = c >= 'a' && c <= 'z' ? static_cast<char>(c - 32) : c;
                bool known = false;
                for (const char* m : {"GET", "HEAD", "POST", "PUT", "PATCH", "DELETE"}) known = known || q.method == m;
                if (!known) in.fail(loc, fn + ": unknown method '" + q.method + "'");
            }
            q.url = in.to_text(a[s.url]);
            if (!http_url_ok(q.url)) {
                in.fail(loc, fn + ": the address must start with https:// and have no spaces, quotes or accents (see http.Encode)");
            }
            if (a.size() > s.headers) q.headers = read_headers(in, a[s.headers], fn, loc);
            if (s.body && a.size() > s.body && !a[s.body].is_null()) {
                if (q.method == "GET" || q.method == "HEAD") in.fail(loc, fn + ": " + q.method + " has no body");
                const Value& body = a[s.body];
                std::string error;
                if (body.is_string()) q.body = body.as_string();
                else if (!json_text(in, body, q.body, error)) in.fail(loc, fn + ": " + error);
                bool typed = false;
                for (const auto& h : q.headers) typed = typed || to_lower_ascii(h.first) == "content-type";
                if (!typed) q.headers.emplace_back("Content-Type", body.is_string() ? "text/plain; charset=utf-8" : "application/json");
            }
            auto request = std::make_shared<RequestObject>(l->client);
            if (s.file) {
                request->file = in.to_text(a[s.file]);
                if (!is_data_name(request->file)) in.fail(loc, fn + " expects a plain file name, got '" + request->file + "'");
                request->folder = data_folder(in, "downloads");
            }
            if (l->rt.network()) request->id = l->client->send(std::move(q));
            else request->id = -1 - static_cast<int>(l->flying.size());
            l->flying[request->id] = request;
            return Value::object(request);
        });
    }
    http->method("Encode", [](Interpreter& in, Args& a, SourceLoc loc) {
        check_arity(in, a, 1, 1, "http.Encode", loc);
        std::string out;
        for (const char c : in.to_text(a[0])) {
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') {
                out += c;
                continue;
            }
            const char* hex = "0123456789ABCDEF";
            const auto byte = static_cast<unsigned char>(c);
            ((out += '%') += hex[byte >> 4]) += hex[byte & 15];
        }
        return Value::string(out);
    });
    rt.interpreter().set_global("http", Value::object(http));
    return lib;
}

} // namespace stone
