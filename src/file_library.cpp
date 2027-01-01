// The `file` global (SPEC 14.7): the files of one folder, which a script never
// leaves, and the ones that come with the program, which it only reads.
#include <sys/stat.h>

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <system_error>

#include "stone/interpreter.hpp"
#include "stone/natives.hpp"
#include "stone/source.hpp"

namespace stone {

namespace fs = std::filesystem;

namespace {

using Args = std::vector<Value>;

constexpr std::size_t kMaxRead = 16 << 20;  // what a script can hold as a text

struct FileCall {
    Interpreter& in;
    Args& a;
    SourceLoc loc;
    const char* name;

    [[noreturn]] void fail(const std::string& message) const { in.fail(loc, std::string(name) + ": " + message); }
    [[noreturn]] void fail(const char* before, const std::string& path, const char* after) const {
        fail(before + ("'" + path) + "'" + after);
    }
    std::string path(std::size_t i) const {
        std::string p = arg_text(in, a[i]);
        if (!is_script_relative_path(p)) fail("", p, " is not a path inside the script's folder");
        return p;
    }
};

// The folder the script works in; "" if it has none.
std::string work_folder(const Interpreter& in) {
    return in.options().files_dir.empty() ? data_folder(in, "files") : in.options().files_dir;
}

// Whether `path` is `folder` or something in it. Both are real paths.
bool within(const fs::path& path, const fs::path& folder) {
    std::string p = path.generic_string() + "/", f = folder.generic_string();
    if (f.empty() || f.back() != '/') f += '/';
    return p.compare(0, f.size(), f) == 0;
}

// Where `name` is in the work folder; empty if the script has none. Links are
// followed, and may not lead out of it. With `itself`, a link at the end is
// the link, and not what it points to.
fs::path place(const FileCall& c, const std::string& name, bool itself = false) {
    const std::string folder = work_folder(c.in);
    if (folder.empty()) return {};
    std::error_code ec;
    const fs::path base = fs::weakly_canonical(folder, ec), at = base / name;
    if (ec) c.fail("could not open the script's folder");
    const fs::path real = itself ? fs::weakly_canonical(at.parent_path(), ec) / at.filename() : fs::weakly_canonical(at, ec);
    // What is still a link points to nothing, and writing there would make it.
    std::error_code none;
    if (ec || !within(real, base) || (!itself && fs::is_symlink(fs::symlink_status(real, none)))) {
        c.fail("", name, " leads out of the folder");
    }
    return real;
}

fs::path place_to_write(const FileCall& c, const std::string& name) {
    fs::path p = place(c, name);
    if (p.empty()) c.fail("this script has no folder for its files");
    return p;
}

// A file to read: in the work folder, or what comes with the program (in the
// folders import searches, or packed by `mindstone build`), or a download.
struct Found {
    fs::path path;
    const std::string* packed = nullptr;
};

bool find(const FileCall& c, const std::string& name, Found& found) {
    std::error_code ec;
    const auto on_disk = [&](fs::path path) {
        if (!fs::is_regular_file(path, ec)) return false;
        found.path = std::move(path);
        return true;
    };
    if (fs::path own = place(c, name); !own.empty() && on_disk(std::move(own))) return true;
    for (const std::string& dir : c.in.search_dirs()) {
        const std::string path = dir.empty() || dir.back() == '/' ? dir + name : dir + "/" + name;
        if (const auto& files = c.in.options().files) {
            const std::string prefix = Interpreter::kBundlePrefix;
            const auto it = files->find(path.rfind(prefix, 0) == 0 ? path.substr(prefix.size()) : path);
            if (it == files->end()) continue;
            found.packed = &it->second;
            return true;
        }
        if (on_disk(path)) return true;
    }
    // What http.Download brought.
    const std::string folder = data_folder(c.in, "downloads");
    return !folder.empty() && is_data_name(name) && on_disk(folder + "/" + name);
}

std::string read(const FileCall& c, const std::string& name, const Found& found) {
    if (found.packed) return *found.packed;
    std::error_code ec;
    const auto size = fs::file_size(found.path, ec);
    if (!ec && size > kMaxRead) c.fail("", name, " has more than 16 MB");
    std::string bytes(ec ? 0 : static_cast<std::size_t>(size), '\0');
    std::FILE* f = ec ? nullptr : std::fopen(found.path.string().c_str(), "rb");
    const bool ok = f && std::fread(&bytes[0], 1, bytes.size(), f) == bytes.size();
    if (f) std::fclose(f);
    if (!ok) c.fail("could not read ", name, "");
    return bytes;
}

bool is_there(const fs::path& path) {
    std::error_code ec;
    return !path.empty() && fs::exists(fs::symlink_status(path, ec));
}

bool is_folder(const fs::path& path) {
    std::error_code ec;
    return !path.empty() && fs::is_directory(path, ec);
}

Value read_text(const FileCall& c) {
    const std::string name = c.path(0);
    Found found;
    if (!find(c, name, found)) return Value::null();
    std::string text = read(c, name, found);
    // Line ends as in the scripts: a file saved on Windows reads the same.
    text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
    return Value::string(std::move(text));
}

Value file_exists(const FileCall& c) {
    Found found;
    return Value::boolean(find(c, c.path(0), found));
}

Value write(const FileCall& c) {
    const std::string name = c.path(0);
    const fs::path to = place_to_write(c, name);
    if (!write_data_file(to.parent_path().string(), to.filename().string(), arg_text(c.in, c.a[1]))) c.fail("could not write ", name, "");
    return Value::null();
}

Value append(const FileCall& c) {
    const std::string name = c.path(0), text = arg_text(c.in, c.a[1]);
    const fs::path to = place_to_write(c, name);
    std::error_code ec;
    fs::create_directories(to.parent_path(), ec);
    std::FILE* f = std::fopen(to.string().c_str(), "ab");
    bool ok = f && std::fwrite(text.data(), 1, text.size(), f) == text.size();
    if (f && std::fclose(f) != 0) ok = false;
    if (!ok) c.fail("could not write ", name, "");
    return Value::null();
}

// Names in order, folders with a '/' at the end.
Value list(const FileCall& c) {
    std::vector<std::string> names;
    const bool all = c.a.empty() || arg_text(c.in, c.a[0]).empty();
    const fs::path folder = all ? fs::path(work_folder(c.in)) : place(c, c.path(0));
    std::error_code ec;
    if (is_folder(folder)) {
        for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
            const std::string name = it->path().filename().string();
            // A name that no function here takes would be of no use.
            if (is_script_relative_path(name)) names.push_back(is_folder(it->path()) ? name + "/" : name);
        }
    }
    std::sort(names.begin(), names.end());
    auto array = std::make_shared<ArrayObject>();
    for (std::string& name : names) array->items.push_back(Value::string(std::move(name)));
    return Value::object(array);
}

Value folder_exists(const FileCall& c) { return Value::boolean(is_folder(place(c, c.path(0)))); }

Value make_folder(const FileCall& c) {
    const std::string name = c.path(0);
    const fs::path folder = place_to_write(c, name);
    std::error_code ec;
    fs::create_directories(folder, ec);
    if (!is_folder(folder)) c.fail("could not make ", name, "");
    return Value::null();
}

Value copy(const FileCall& c) {
    const std::string name = c.path(0);
    const fs::path to = place(c, c.path(1), true), own = place(c, name);
    if (to.empty() || is_there(to)) return Value::boolean(false);
    std::error_code ec, ignored;
    if (is_folder(own)) {
        if (within(to, own)) return Value::boolean(false);  // it would never end
        fs::create_directories(to.parent_path(), ignored);
        fs::copy(own, to, fs::copy_options::recursive | fs::copy_options::copy_symlinks, ec);
        if (ec) fs::remove_all(to, ignored);  // not half a folder
        return Value::boolean(!ec);
    }
    Found found;
    if (!find(c, name, found)) return Value::boolean(false);
    if (found.packed) return Value::boolean(write_data_file(to.parent_path().string(), to.filename().string(), *found.packed));
    fs::create_directories(to.parent_path(), ignored);
    fs::copy_file(found.path, to, ec);
    if (ec) fs::remove(to, ignored);
    return Value::boolean(!ec);
}

Value move(const FileCall& c) {
    const fs::path from = place(c, c.path(0), true), to = place(c, c.path(1), true);
    if (!is_there(from) || is_there(to) || within(to, from)) return Value::boolean(false);
    std::error_code ec;
    fs::create_directories(to.parent_path(), ec);
    fs::rename(from, to, ec);
    return Value::boolean(!ec);
}

Value remove(const FileCall& c) {
    const fs::path path = place(c, c.path(0), true);
    if (!is_there(path)) return Value::boolean(false);
    std::error_code ec;
    if (c.a.size() > 1 && c.in.truthy(c.a[1])) fs::remove_all(path, ec);
    else fs::remove(path, ec);
    return Value::boolean(!ec);
}

Value size(const FileCall& c) {
    const std::string name = c.path(0);
    Found found;
    if (!find(c, name, found)) c.fail("", name, " not found");
    std::error_code ec;
    const double bytes = static_cast<double>(found.packed ? found.packed->size() : fs::file_size(found.path, ec));
    if (ec) c.fail("could not read ", name, "");
    return number_like(bytes, true);
}

// "2027-01-31 08:05:00": as a text, older comes first.
Value modified(const FileCall& c) {
    const std::string name = c.path(0);
    const fs::path path = place(c, name);
    struct stat info {};
    if (path.empty() || ::stat(path.string().c_str(), &info) != 0) c.fail("", name, " not found");
    const std::tm t = local_time(info.st_mtime);
    char text[32];
    return Value::string(std::string(text, std::strftime(text, sizeof(text), "%Y-%m-%d %H:%M:%S", &t)));
}

Value export_file(const FileCall& c) {
    const std::string name = c.path(0);
    Found found;
    if (!find(c, name, found)) c.fail("", name, " not found");
    return Value::boolean(c.in.host().export_file(name.substr(name.find_last_of('/') + 1), read(c, name, found)));
}

const struct Method {
    const char* name;
    std::size_t least, most;
    Value (*run)(const FileCall& c);
} kMethods[] = {
    {"file.Read", 1, 1, read_text},     {"file.Exists", 1, 1, file_exists},   {"file.Write", 2, 2, write},
    {"file.Append", 2, 2, append},      {"file.List", 0, 1, list},            {"file.IsFolder", 1, 1, folder_exists},
    {"file.MakeFolder", 1, 1, make_folder}, {"file.Copy", 2, 2, copy},        {"file.Move", 2, 2, move},
    {"file.Delete", 1, 2, remove},      {"file.Size", 1, 1, size},            {"file.Modified", 1, 1, modified},
    {"file.Export", 1, 1, export_file},
};

} // namespace

std::tm local_time(std::time_t t) {
    std::tm out{};
#ifdef _WIN32
    localtime_s(&out, &t);
#else
    localtime_r(&t, &out);
#endif
    return out;
}

// Paths that stay in their folder on every system: Windows drops the dots and
// spaces that end a name, and a control character may end it earlier.
bool is_script_relative_path(const std::string& path) {
    if (path.empty() || path.front() == '/' || path.find_first_of("\\:") != std::string::npos) return false;
    if (std::any_of(path.begin(), path.end(), [](char c) { return static_cast<unsigned char>(c) < 32; })) return false;
    for (std::size_t at = 0, end = 0; end != std::string::npos; at = end + 1) {
        end = path.find('/', at);
        if (path.substr(at, end - at).find_first_not_of(". ") == std::string::npos) return false;
    }
    return true;
}

void register_file(Interpreter& in) {
    auto f = std::make_shared<HostObject>("file");
    for (const Method& m : kMethods) {
        f->method(m.name + 5, [&m](Interpreter& in, Args& a, SourceLoc loc) {
            check_arity(in, a, m.least, m.most, m.name, loc);
            const FileCall c{in, a, loc, m.name};
            try {
                return m.run(c);
            } catch (const std::system_error& e) {  // on Windows, a name that is not UTF-8
                c.fail(e.what());
            }
        });
    }
    in.set_global("file", Value::object(f));
}

} // namespace stone
