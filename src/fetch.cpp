#include "stone/fetch.hpp"

#include <atomic>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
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

bool safe_url(const std::string& url) {
    if (url.rfind("https://", 0) != 0 || url.size() > 2000) return false;
    for (unsigned char c : url) {
        if (c <= ' ' || c >= 0x7f || c == '"' || c == '\\' || c == '`') return false;
    }
    return true;
}

int run(const std::vector<std::string>& args) {
#ifdef _WIN32
    std::string cmd;
    for (const auto& a : args) cmd += (cmd.empty() ? "" : " ") + ("\"" + a + "\"");
    STARTUPINFOA si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    std::vector<char> line(cmd.begin(), cmd.end());
    line.push_back('\0');
    if (!CreateProcessA(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        return -1;
    }
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return static_cast<int>(code);
#else
    std::vector<char*> argv;
    argv.reserve(args.size() + 1);
    for (const auto& a : args) argv.push_back(const_cast<char*>(a.c_str()));
    argv.push_back(nullptr);
    pid_t pid;
#ifdef __ANDROID__  // posix_spawnp needs Android 9, and Termux builds for Android 7
    pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) {
        execvp(argv[0], argv.data());
        _exit(127);
    }
#else
    if (posix_spawnp(&pid, argv[0], nullptr, nullptr, argv.data(), environ) != 0) return -1;
#endif
    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {
    }
    if (!WIFEXITED(status)) return 1;
    return WEXITSTATUS(status) == 127 ? -1 : WEXITSTATUS(status);  // 127: not found
#endif
}

} // namespace

bool fetch_with_curl(const std::string& url, std::string& body, std::string& error) {
    if (!safe_url(url)) {
        error = "endereço não aceito: " + url;
        return false;
    }
    static std::atomic<int> counter{0};
    std::error_code ec;
#ifdef _WIN32
    unsigned long pid = GetCurrentProcessId();
#else
    long pid = static_cast<long>(getpid());
#endif
    fs::path tmp = fs::temp_directory_path(ec) / ("mindstone-download-" + std::to_string(pid) + "-" +
                                                  std::to_string(counter++));
    int code = run({"curl", "-fsSL", "--proto", "=https", "--max-time", "300", "--max-filesize", "67108864", "-o",
                    tmp.string(), url});
    if (code != 0) {
        fs::remove(tmp, ec);
        if (code < 0) error = "não foi possível rodar o curl; instale-o para baixar pacotes";
        else if (code == 22) error = "o servidor recusou " + url + " (não encontrado?)";
        else if (code == 6 || code == 7) error = "sem conexão com a internet para baixar " + url;
        else error = "o curl falhou (código " + std::to_string(code) + ") ao baixar " + url;
        return false;
    }
    std::ifstream in(tmp, std::ios::binary);
    body.assign(std::istreambuf_iterator<char>(in), {});
    in.close();
    fs::remove(tmp, ec);
    return true;
}

} // namespace stone
