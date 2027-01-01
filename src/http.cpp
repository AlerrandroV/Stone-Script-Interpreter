#include "stone/http.hpp"

#include <algorithm>
#include <atomic>

namespace stone {

namespace {

bool remove_id(std::vector<int>& ids, int id) {
    const auto it = std::find(ids.begin(), ids.end(), id);
    if (it == ids.end()) return false;
    ids.erase(it);
    return true;
}

} // namespace

int HttpClient::send(HttpRequest request) {
    static std::atomic<int> last{0};
    const std::lock_guard<std::mutex> lock(mutex_);
    const int id = request.id = ++last;
    waiting_.push_back(std::move(request));
    return id;
}

void HttpClient::cancel(int id) {
    const std::lock_guard<std::mutex> lock(mutex_);
    if (remove_id(out_, id)) cancelled_.push_back(id);
    for (std::size_t i = 0; i < waiting_.size(); ++i) {
        if (waiting_[i].id != id) continue;
        waiting_.erase(waiting_.begin() + static_cast<std::ptrdiff_t>(i));
        break;
    }
    answers_.erase(id);
}

std::map<int, HttpResponse> HttpClient::answers() {
    const std::lock_guard<std::mutex> lock(mutex_);
    return std::exchange(answers_, {});
}

bool HttpClient::idle() {
    const std::lock_guard<std::mutex> lock(mutex_);
    return waiting_.empty() && out_.empty() && answers_.empty();
}

bool HttpClient::take(HttpRequest& request) {
    const std::lock_guard<std::mutex> lock(mutex_);
    if (waiting_.empty() || out_.size() >= kMaxOut) return false;
    request = std::move(waiting_.front());
    waiting_.pop_front();
    out_.push_back(request.id);
    return true;
}

std::vector<int> HttpClient::take_cancelled() {
    const std::lock_guard<std::mutex> lock(mutex_);
    return std::exchange(cancelled_, {});
}

void HttpClient::finish(int id, HttpResponse response) {
    if (response.body.size() > kMaxBody) response.error = "a resposta passa de 16 MB";
    if (!response.error.empty()) response = {0, {}, "", std::move(response.error)};
    const std::lock_guard<std::mutex> lock(mutex_);
    if (remove_id(out_, id)) answers_[id] = std::move(response);
}

bool http_url_ok(const std::string& url) {
    static const char kScheme[] = "https://";
    if (url.size() > 2000 || url.size() < 9) return false;
    for (std::size_t i = 0; i < 8; ++i) {
        const char c = url[i];
        if ((c >= 'A' && c <= 'Z' ? c + 32 : c) != kScheme[i]) return false;
    }
    for (const char c : url) {
        if (c <= ' ' || c > '~' || c == '"' || c == '\\' || c == '`' || c == '<' || c == '>') return false;
    }
    const std::string host = url.substr(8, url.find_first_of("/?#", 8) - 8);
    return !host.empty() && host[0] != ':' && host.find('@') == std::string::npos;
}

} // namespace stone
