#pragma once
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace stone {

class Runtime;

using Headers = std::vector<std::pair<std::string, std::string>>;

struct HttpRequest {
    int id = 0;  // never repeats, not even in another game
    std::string method, url;
    Headers headers;
    std::string body;
};

struct HttpResponse {
    int status = 0;
    Headers headers;
    std::string body, error;  // with an error, the rest does not count
};

// What the scripts ask for and what the host answers (SPEC 14.6). After each
// frame the host takes the requests to start and the ones to stop; the answers
// may come from any thread, and reach the script when the next frame starts.
class HttpClient {
public:
    static constexpr std::size_t kMaxOut = 8;
    static constexpr std::size_t kMaxBody = 16 << 20;
    static constexpr int kSeconds = 30, kMaxRedirects = 5;

    // The script's side.
    int send(HttpRequest request);
    void cancel(int id);
    std::map<int, HttpResponse> answers();
    bool idle();  // nothing asked that the script has not heard about

    // The host's side.
    bool take(HttpRequest& request);    // false: nothing to start now
    std::vector<int> take_cancelled();  // taken, and not wanted any more
    void finish(int id, HttpResponse response);

private:
    std::mutex mutex_;
    std::deque<HttpRequest> waiting_;
    std::vector<int> out_, cancelled_;
    std::map<int, HttpResponse> answers_;
};

// Whether scripts may use this address: https, with a host and without a user
// name, spaces, quotes or accents.
bool http_url_ok(const std::string& url);

// The `http` global (src/http_library.cpp).
class HttpLibrary;
std::shared_ptr<HttpLibrary> register_http(Runtime& rt, const std::shared_ptr<HttpClient>& client);
void deliver_http(HttpLibrary& library);  // before each frame

} // namespace stone
