#pragma once
#include <memory>
#include <string>
#include <vector>

#include "stone/http.hpp"

namespace stone {

// The network of Windows, macOS and Linux: each request runs the system's
// curl, which has its certificates and proxy settings, and a thread reads it.
// The address, the headers and the body are never on curl's command line,
// where other programs would see them.
class CurlTransport {
public:
    explicit CurlTransport(std::shared_ptr<HttpClient> client, std::string program = "curl");
    ~CurlTransport();  // stops what is running and waits for it
    CurlTransport(const CurlTransport&) = delete;
    CurlTransport& operator=(const CurlTransport&) = delete;

    void serve();  // after each frame
    bool busy() const { return !jobs_.empty(); }

private:
    struct Job;
    std::shared_ptr<HttpClient> client_;
    std::string program_;
    std::vector<std::unique_ptr<Job>> jobs_;
};

} // namespace stone
