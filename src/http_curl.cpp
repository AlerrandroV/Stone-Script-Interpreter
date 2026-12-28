#include "stone/http_curl.hpp"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <thread>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#ifndef __ANDROID__
#include <spawn.h>
extern char** environ;
#endif
#endif

namespace fs = std::filesystem;

namespace stone {

namespace {

// `program -q -K -`: no settings of the user, and ours from its input.
class Process {
public:
    // Pipes are made and inherited one process at a time: another one holding
    // an end of ours would keep it open.
    static std::mutex& starting() {
        static std::mutex m;
        return m;
    }

#ifdef _WIN32
    bool start(const std::string& program, const std::string& input) {
        SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
        HANDLE in = nullptr, write = nullptr, out = nullptr;
        PROCESS_INFORMATION pi{};
        BOOL ok = FALSE;
        {
            const std::lock_guard<std::mutex> lock(starting());
            if (!CreatePipe(&in, &write, &sa, 0)) return false;
            if (!CreatePipe(&read_, &out, &sa, 0)) {
                CloseHandle(in);
                CloseHandle(write);
                return false;
            }
            SetHandleInformation(write, HANDLE_FLAG_INHERIT, 0);
            SetHandleInformation(read_, HANDLE_FLAG_INHERIT, 0);
            HANDLE none = CreateFileA("NUL", GENERIC_WRITE, FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);
            STARTUPINFOA si{};
            si.cb = sizeof si;
            si.dwFlags = STARTF_USESTDHANDLES;
            si.hStdInput = in;
            si.hStdOutput = out;
            si.hStdError = none;
            std::string line = "\"" + program + "\" -q -K -";
            ok = CreateProcessA(nullptr, line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
            CloseHandle(in);
            CloseHandle(out);
            if (none != INVALID_HANDLE_VALUE) CloseHandle(none);
        }
        if (ok) {
            CloseHandle(pi.hThread);
            process_ = pi.hProcess;
            DWORD done = 0;
            for (std::size_t at = 0; at < input.size(); at += done) {
                if (!WriteFile(write, input.data() + at, static_cast<DWORD>(input.size() - at), &done, nullptr) || done == 0) break;
            }
        }
        CloseHandle(write);
        return ok;
    }

    // More than 0: bytes read. 0: nothing yet. Less: the end.
    long read(char* buffer, std::size_t size) {
        DWORD there = 0, got = 0;
        if (!PeekNamedPipe(read_, nullptr, 0, nullptr, &there, nullptr)) return -1;
        if (there == 0) {
            Sleep(10);
            return 0;
        }
        return ReadFile(read_, buffer, static_cast<DWORD>(size), &got, nullptr) && got > 0 ? static_cast<long>(got) : -1;
    }

    void kill() { TerminateProcess(process_, 1); }

    int wait() {
        DWORD code = 1;
        WaitForSingleObject(process_, INFINITE);
        GetExitCodeProcess(process_, &code);
        return static_cast<int>(code);
    }

    ~Process() {
        if (read_) CloseHandle(read_);
        if (process_) CloseHandle(process_);
    }

private:
    HANDLE read_ = nullptr, process_ = nullptr;
#else
    bool start(const std::string& program, const std::string& input) {
        // Writing to a curl that has ended is an error here, not a signal.
        sigset_t pipe_signal;
        sigemptyset(&pipe_signal);
        sigaddset(&pipe_signal, SIGPIPE);
        pthread_sigmask(SIG_BLOCK, &pipe_signal, nullptr);

        int in[2], out[2];
        bool ok;
        {
            const std::lock_guard<std::mutex> lock(starting());
            if (pipe(in) != 0) return false;
            if (pipe(out) != 0) {
                close(in[0]);
                close(in[1]);
                return false;
            }
            for (const int fd : {in[0], in[1], out[0], out[1]}) fcntl(fd, F_SETFD, FD_CLOEXEC);
            char* argv[] = {const_cast<char*>(program.c_str()), const_cast<char*>("-q"), const_cast<char*>("-K"), const_cast<char*>("-"), nullptr};
#ifdef __ANDROID__  // posix_spawnp needs Android 9, and Termux builds for Android 7
            pid_ = fork();
            if (pid_ == 0) {
                const int none = open("/dev/null", O_WRONLY);
                dup2(in[0], 0);
                dup2(out[1], 1);
                dup2(none, 2);
                execvp(argv[0], argv);
                _exit(127);
            }
            ok = pid_ > 0;
#else
            posix_spawn_file_actions_t files;
            posix_spawn_file_actions_init(&files);
            posix_spawn_file_actions_adddup2(&files, in[0], 0);
            posix_spawn_file_actions_adddup2(&files, out[1], 1);
            posix_spawn_file_actions_addopen(&files, 2, "/dev/null", O_WRONLY, 0);
            ok = posix_spawnp(&pid_, argv[0], &files, nullptr, argv, environ) == 0;
            posix_spawn_file_actions_destroy(&files);
#endif
            close(in[0]);
            close(out[1]);
        }
        read_ = out[0];
        for (std::size_t at = 0; ok && at < input.size();) {
            const ssize_t n = write(in[1], input.data() + at, input.size() - at);
            if (n > 0) at += static_cast<std::size_t>(n);
            else if (errno != EINTR) break;
        }
        close(in[1]);
        return ok;
    }

    long read(char* buffer, std::size_t size) {
        pollfd p{read_, POLLIN, 0};
        if (poll(&p, 1, 50) <= 0) return 0;
        const ssize_t n = ::read(read_, buffer, size);
        return n > 0 ? static_cast<long>(n) : n < 0 && errno == EINTR ? 0 : -1;
    }

    void kill() { ::kill(pid_, SIGKILL); }

    int wait() {
        int status = 0;
        while (waitpid(pid_, &status, 0) < 0 && errno == EINTR) {
        }
        return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
    }

    ~Process() {
        if (read_ >= 0) close(read_);
    }

private:
    int read_ = -1;
    pid_t pid_ = 0;
#endif
};

// A folder only this user can open, gone at the end.
struct Folder {
    fs::path path;
    bool ok = false;

    Folder() {
        std::error_code ec;
        const fs::path base = fs::temp_directory_path(ec);
        if (ec) return;
#ifdef _WIN32
        static std::atomic<int> count{0};
        path = base / ("mindstone-http-" + std::to_string(GetCurrentProcessId()) + "-" + std::to_string(count++));
        ok = fs::create_directory(path, ec) && !ec;
#else
        std::string name = (base / "mindstone-http-XXXXXX").string();
        ok = mkdtemp(name.data()) != nullptr;
        path = name;
#endif
    }
    ~Folder() {
        std::error_code ec;
        if (ok) fs::remove_all(path, ec);
    }
};

std::string quoted(const std::string& s) {
    std::string out = "\"";
    for (const char c : s) {
        if (c == '"' || c == '\\') out += '\\';
        out += c;
    }
    return out + "\"\n";
}

std::string read_file(const fs::path& path) {
    std::string out;
    if (std::FILE* f = std::fopen(path.string().c_str(), "rb")) {
        char part[4096];
        for (std::size_t n; (n = std::fread(part, 1, sizeof part, f)) > 0;) out.append(part, n);
        std::fclose(f);
    }
    return out;
}

// What curl received, one block for each answer on the way (redirects,
// proxies): only the last one counts.
void parse_headers(const std::string& text, HttpResponse& r) {
    for (std::size_t at = 0; at < text.size();) {
        std::size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at);
        at = end + 1;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (line.rfind("HTTP/", 0) == 0) {
            r.headers.clear();
            const std::size_t space = line.find(' ');
            r.status = space == std::string::npos ? 0 : std::atoi(line.c_str() + space);
            continue;
        }
        const std::size_t colon = line.find(':');
        if (colon == std::string::npos) continue;
        const std::size_t value = line.find_first_not_of(' ', colon + 1);
        r.headers.emplace_back(line.substr(0, colon), value == std::string::npos ? "" : line.substr(value));
    }
}

const char* reason(int code) {
    switch (code) {
        case 1: return "o site mandou para um endereço que não é https";
        case 6: return "endereço não encontrado: confira a internet e o nome do site";
        case 7: return "sem conexão com o site";
        case 28: return "o site demorou mais de 30 segundos";
        case 35: case 51: case 58: case 60: return "a conexão segura com o site falhou";
        case 47: return "o site redireciona demais";
        case 127: return "o programa curl não foi encontrado: instale-o para usar a rede";
        default: return "a conexão caiu";
    }
}

HttpResponse fail(const std::string& why) { return {0, {}, "", why}; }

HttpResponse talk(const std::string& program, const HttpRequest& q, const std::atomic<bool>& stop) {
    const Folder folder;
    if (!folder.ok) return fail("não foi possível criar uma pasta temporária");
    const std::string headers = (folder.path / "headers").generic_string(), body = (folder.path / "body").generic_string();
    std::string config = "silent\nlocation\ngloboff\nproto = \"=https\"\nproto-redir = \"=https\"\nuser-agent = \"mindstone\"\nheader = \"Expect:\"\n";
    config += "max-redirs = " + std::to_string(HttpClient::kMaxRedirects) + "\nmax-time = " + std::to_string(HttpClient::kSeconds) + "\n";
    config += "url = " + quoted(q.url) + "dump-header = " + quoted(headers);
    // curl takes "Name:" as "do not send it", and "Name;" as an empty one.
    for (const auto& [name, value] : q.headers) config += "header = " + quoted(value.empty() ? name + ";" : name + ": " + value);
    const bool sends = !q.body.empty() || q.method == "POST" || q.method == "PUT" || q.method == "PATCH";
    if (sends) {
        std::FILE* f = std::fopen(body.c_str(), "wb");
        bool ok = f && std::fwrite(q.body.data(), 1, q.body.size(), f) == q.body.size();
        if (f && std::fclose(f) != 0) ok = false;
        if (!ok) return fail("não foi possível gravar na pasta temporária");
        config += "data-binary = " + quoted("@" + body);
    }
    if (q.method == "HEAD") config += "head\n";
    else if (q.method != "GET" && q.method != "POST") config += "request = " + quoted(q.method);

    Process curl;
    if (!curl.start(program, config)) return fail(reason(127));
    HttpResponse r;
    std::vector<char> part(1 << 16);
    for (long n; (n = curl.read(part.data(), part.size())) >= 0;) {
        r.body.append(part.data(), static_cast<std::size_t>(n));
        if (!stop && r.body.size() <= HttpClient::kMaxBody) continue;
        curl.kill();
        curl.wait();
        r.headers.clear();
        return r;  // too big, or nobody waits for it: the client knows what to say
    }
    const int code = curl.wait();
    if (code != 0) return fail(reason(code));
    parse_headers(read_file(headers), r);
    if (q.method == "HEAD") r.body.clear();  // curl shows the headers
    return r;
}

} // namespace

struct CurlTransport::Job {
    int id;
    std::atomic<bool> stop{false}, done{false};
    std::thread thread;
};

CurlTransport::CurlTransport(std::shared_ptr<HttpClient> client, std::string program)
    : client_(std::move(client)), program_(std::move(program)) {}

CurlTransport::~CurlTransport() {
    for (const auto& job : jobs_) job->stop = true;
    for (const auto& job : jobs_) job->thread.join();
}

void CurlTransport::serve() {
    for (const int id : client_->take_cancelled()) {
        for (const auto& job : jobs_) {
            if (job->id == id) job->stop = true;
        }
    }
    for (std::size_t i = jobs_.size(); i-- > 0;) {
        if (!jobs_[i]->done) continue;
        jobs_[i]->thread.join();
        jobs_.erase(jobs_.begin() + static_cast<std::ptrdiff_t>(i));
    }
    HttpRequest q;
    while (client_->take(q)) {
        jobs_.push_back(std::make_unique<Job>());
        Job* job = jobs_.back().get();
        job->id = q.id;
        job->thread = std::thread([job, q = std::move(q), client = client_, program = program_] {
            client->finish(q.id, talk(program, q, job->stop));
            job->done = true;
        });
    }
}

} // namespace stone
