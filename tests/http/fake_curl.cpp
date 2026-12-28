// Stands in for curl in test_http_curl: what it does depends on the path.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <iterator>
#include <string>
#include <thread>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

int main(int argc, char** argv) {
#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    std::string args;
    for (int i = 1; i < argc; ++i) args += std::string(argv[i]) + " ";
    const std::string config((std::istreambuf_iterator<char>(std::cin)), {});
    const auto value = [&](const std::string& name) {
        const std::size_t at = config.find("\n" + name + " = \"");
        if (at == std::string::npos) return std::string();
        const std::size_t from = at + name.size() + 5;
        return config.substr(from, config.find("\"\n", from) - from);
    };
    const std::string url = value("url");
    const auto asks = [&](const char* path) { return url.find(path) != std::string::npos; };
    if (std::FILE* f = std::fopen(value("dump-header").c_str(), "wb")) {
        std::fputs("HTTP/1.1 302 Found\r\nLocation: /b\r\nX-Old: 1\r\n\r\nHTTP/2 201 \r\nX-New: a: b\r\nEmpty:\r\n\r\n", f);
        std::fclose(f);
    }
    if (asks("/code")) return std::atoi(url.c_str() + url.find("/code") + 5);
    if (asks("/hang")) {
        std::fputs("part", stdout);
        std::fflush(stdout);
        std::this_thread::sleep_for(std::chrono::seconds(20));
        return 0;
    }
    if (asks("/big")) {
        const std::string part(1 << 20, 'x');
        for (int i = 0; i < 17; ++i) {
            if (std::fwrite(part.data(), 1, part.size(), stdout) != part.size()) return 23;
        }
        return 0;
    }
    std::string sent;
    if (std::FILE* f = std::fopen(value("data-binary").substr(value("data-binary").empty() ? 0 : 1).c_str(), "rb")) {
        for (int c; (c = std::fgetc(f)) != EOF;) sent += static_cast<char>(c);
        std::fclose(f);
    }
    const std::string out = args + "\n" + config + "\nBODY " + sent + '\0' + "\r\n.";
    std::fwrite(out.data(), 1, out.size(), stdout);
}
