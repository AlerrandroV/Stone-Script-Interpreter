#pragma once
#include <map>
#include <string>
#include <unordered_map>

#include "stone/value.hpp"

namespace stone {

// Permanent key/value storage (the `storage` namespace). Each module has its
// own key space and its own file, so imported scripts cannot clobber each
// other's keys. Only null, bool, int, float and string can be stored.
class Storage {
public:
    explicit Storage(std::string dir) : dir_(std::move(dir)) {}

    bool has(const std::string& module, const std::string& key);
    Value get(const std::string& module, const std::string& key, const Value& fallback);
    void set(const std::string& module, const std::string& key, const Value& value);
    void erase(const std::string& module, const std::string& key);
    std::map<std::string, Value>& table(const std::string& module);  // loads on first use

private:
    std::string dir_;  // empty: memory only
    std::unordered_map<std::string, std::map<std::string, Value>> tables_;

    std::string file_for(const std::string& module) const;
    void save(const std::string& module);
};

} // namespace stone
