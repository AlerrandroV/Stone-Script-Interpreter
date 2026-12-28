#include "stone/storage.hpp"

#include <filesystem>
#include <fstream>
#include <sstream>

namespace stone {

namespace {

// One entry per line: <type>\t<key>\t<value>, with \\, \t and \n escaped.
std::string escape(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '\\') out += "\\\\";
        else if (c == '\t') out += "\\t";
        else if (c == '\n') out += "\\n";
        else out += c;
    }
    return out;
}

std::string unescape(const std::string& s) {
    std::string out;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) {
            char n = s[++i];
            out += n == 't' ? '\t' : n == 'n' ? '\n' : n;
        } else {
            out += s[i];
        }
    }
    return out;
}

} // namespace

std::string Storage::file_for(const std::string& module) const {
    std::string name;
    for (char c : module) {
        bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' ||
                  c == '.';
        name += ok ? c : '_';
    }
    return (std::filesystem::path(dir_) / (name + ".txt")).string();
}

std::map<std::string, Value>& Storage::table(const std::string& module) {
    auto it = tables_.find(module);
    if (it != tables_.end()) return it->second;
    auto& t = tables_[module];
    if (dir_.empty()) return t;
    std::ifstream in(file_for(module));
    std::string line;
    while (std::getline(in, line)) {
        std::size_t a = line.find('\t');
        std::size_t b = a == std::string::npos ? a : line.find('\t', a + 1);
        if (b == std::string::npos) continue;
        std::string type = line.substr(0, a);
        std::string key = unescape(line.substr(a + 1, b - a - 1));
        std::string val = unescape(line.substr(b + 1));
        try {
            if (type == "null") t[key] = Value::null();
            else if (type == "bool") t[key] = Value::boolean(val == "true");
            else if (type == "int") t[key] = Value::integer(std::stoi(val));
            else if (type == "float") t[key] = Value::number(std::stod(val));
            else if (type == "string") t[key] = Value::string(val);
        } catch (const std::exception&) {  // NOLINT(bugprone-empty-catch)
            // Skip corrupt entries rather than failing the whole script.
        }
    }
    return t;
}

void Storage::save(const std::string& module) {
    if (dir_.empty()) return;
    std::error_code ec;
    std::filesystem::create_directories(dir_, ec);
    std::ostringstream out;
    for (const auto& [key, v] : table(module)) {
        std::string type, text;
        if (v.is_null()) type = "null";
        else if (v.is_bool()) type = "bool", text = v.as_bool() ? "true" : "false";
        else if (v.is_int()) type = "int", text = std::to_string(v.as_int());
        else if (v.is_float()) {
            std::ostringstream num;
            num.precision(17);
            num << v.as_float();
            type = "float", text = num.str();
        } else if (v.is_string()) type = "string", text = v.as_string();
        else continue;
        out << type << '\t' << escape(key) << '\t' << escape(text) << '\n';
    }
    // Write to a temporary file first so a crash cannot leave half a file.
    std::string path = file_for(module);
    std::string tmp = path + ".tmp";
    {
        std::ofstream f(tmp, std::ios::trunc);
        f << out.str();
    }
    std::filesystem::rename(tmp, path, ec);
}

bool Storage::has(const std::string& module, const std::string& key) { return table(module).count(key) > 0; }

Value Storage::get(const std::string& module, const std::string& key, const Value& fallback) {
    auto& t = table(module);
    auto it = t.find(key);
    return it == t.end() ? fallback : it->second;
}

void Storage::set(const std::string& module, const std::string& key, const Value& value) {
    table(module)[key] = value;
    save(module);
}

void Storage::erase(const std::string& module, const std::string& key) {
    table(module).erase(key);
    save(module);
}

} // namespace stone
