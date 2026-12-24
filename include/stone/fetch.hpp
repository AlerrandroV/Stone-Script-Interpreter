#pragma once
#include <string>

namespace stone {

// Downloads an https:// URL with the system's curl (Linux, macOS and
// Windows 10+ have it). No shell is involved.
bool fetch_with_curl(const std::string& url, std::string& body, std::string& error);

} // namespace stone
