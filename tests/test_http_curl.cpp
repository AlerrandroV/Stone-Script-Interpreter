// The network of the computers, with a program in curl's place.
#include <chrono>
#include <filesystem>
#include <string>
#include <thread>

#include "check.hpp"
#include "stone/http_curl.hpp"

using namespace stone;
using Clock = std::chrono::steady_clock;

namespace {

double seconds(Clock::time_point since) { return std::chrono::duration<double>(Clock::now() - since).count(); }

std::map<int, HttpResponse> wait_for(CurlTransport& net, HttpClient& client, std::size_t count) {
    std::map<int, HttpResponse> all;
    for (const auto start = Clock::now(); all.size() < count && seconds(start) < 30;) {
        net.serve();
        for (auto& [id, r] : client.answers()) all[id] = std::move(r);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    CHECK_EQ(all.size(), count);
    return all;
}

HttpResponse ask(const std::string& program, HttpRequest q) {
    const auto client = std::make_shared<HttpClient>();
    CurlTransport net(client, program);
    const int id = client->send(std::move(q));
    return wait_for(net, *client, 1)[id];
}

HttpRequest get(const std::string& path) { return {0, "GET", "https://a.example" + path, {}, ""}; }
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

int folders_left() {
    int n = 0;
    for (const auto& entry : std::filesystem::directory_iterator(std::filesystem::temp_directory_path())) {
        n += entry.path().filename().string().rfind("mindstone-http-", 0) == 0;
    }
    return n;
}

}  // namespace

int main(int, char** argv) {
    const std::string fake = argv[1];
    const int before = folders_left();

    HttpResponse r = ask(fake, {0, "PUT", "https://a.example/x?a={1}", {{"X-Key", "a\"b\\c"}, {"Empty", ""}}, std::string("um\r\n\0dois", 9)});
    CHECK_EQ(r.error, "");
    CHECK_EQ(r.status, 201);
    CHECK(r.headers == (Headers{{"X-New", "a: b"}, {"Empty", ""}}));
    CHECK(r.body.rfind("-q -K - \n", 0) == 0);  // nothing else on the command line
    for (const char* line : {"\nurl = \"https://a.example/x?a={1}\"\n", "\nheader = \"X-Key: a\\\"b\\\\c\"\n", "\nheader = \"Empty;\"\n",
                             "\nrequest = \"PUT\"\n", "\nproto = \"=https\"\n", "\nproto-redir = \"=https\"\n", "\nmax-redirs = 5\n",
                             "\nmax-time = 30\n", "\nuser-agent = \"mindstone\"\n", "\ngloboff\n", "\nlocation\n"}) {
        CHECK(has(r.body, line));
    }
    CHECK(has(r.body, std::string("\nBODY um\r\n\0dois\0\r\n.", 19)));  // byte by byte, both ways
    r = ask(fake, get("/"));
    CHECK(!has(r.body, "data-binary") && !has(r.body, "request =") && !has(r.body, "\nhead\n"));
    r = ask(fake, {0, "POST", "https://a.example/", {}, ""});
    CHECK(has(r.body, "data-binary") && !has(r.body, "request ="));
    r = ask(fake, {0, "HEAD", "https://a.example/", {}, ""});
    CHECK_EQ(r.status, 201);
    CHECK_EQ(r.body, "");

    CHECK(has(ask(fake, get("/code6")).error, "não encontrado"));
    CHECK(has(ask(fake, get("/code1")).error, "https"));
    CHECK(has(ask(fake, get("/code28")).error, "30 segundos"));
    CHECK_EQ(ask(fake, get("/code99")).error, "a conexão caiu");
    CHECK(has(ask(fake, get("/big")).error, "16 MB"));
    CHECK(has(ask("mindstone-no-such-program", get("/")).error, "curl"));

    {   // many at once, and none holds another one's pipes
        const auto client = std::make_shared<HttpClient>();
        CurlTransport net(client, fake);
        for (int i = 0; i < 20; ++i) client->send(get("/" + std::to_string(i)));
        for (const auto& [id, answer] : wait_for(net, *client, 20)) CHECK_EQ(answer.status, 201);
    }
    {   // stopped by the script, and by the end of the game
        const auto client = std::make_shared<HttpClient>();
        auto net = std::make_unique<CurlTransport>(client, fake);
        const int id = client->send(get("/hang"));
        client->send(get("/hang"));
        net->serve();
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        auto start = Clock::now();
        client->cancel(id);
        net->serve();
        net.reset();
        CHECK(seconds(start) < 2);
        CHECK(!client->answers().count(id));
    }
    CHECK_EQ(folders_left(), before);
    return finish("http_curl");
}
