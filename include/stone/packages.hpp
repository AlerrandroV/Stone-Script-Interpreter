#pragma once
#include <functional>
#include <map>
#include <ostream>
#include <string>
#include <vector>

// The package manager: an index (a text file, normally in a GitHub
// repository) lists packages and their versions; each version is a set of
// files or a ZIP, pinned by SHA-256. Packages go into a project's packages/
// folder, where `import nome` finds packages/nome/main.ss.
//
// Downloading is left to the host (curl on the PC, HttpURLConnection on
// Android) through a Fetch callback. Local paths and file:// URLs are read
// directly, which keeps the tests offline.
namespace stone::pkg {

extern const char kDefaultIndex[];
extern const char kProjectFile[];  // "packages.cfg": what the project needs

struct FileRef {
    std::string path;  // where it goes inside the package folder
    std::string url;
    std::string sha256;
};

struct Release {
    std::string name, version, description, license, author, homepage;
    std::vector<std::string> depends;  // "nome" or "nome@versão"
    std::vector<FileRef> files;        // either files...
    std::string archive, archive_sha256, archive_path;  // ...or a ZIP (optionally only one folder of it)
    int line = 0;
};

struct Index {
    std::string url;  // relative URLs in it are relative to this
    std::vector<Release> releases;
    // The newest release of `name`, or the given version; nullptr if none.
    const Release* find(const std::string& name, const std::string& version = "") const;
    std::vector<const Release*> versions(const std::string& name) const;  // oldest first
};

bool parse_index(const std::string& text, const std::string& url, Index& out, std::string& error);

bool valid_name(const std::string& name);
bool valid_version(const std::string& version);
// Numeric comparison, part by part: 1.10.0 > 1.9.2; "1.0.0-beta" < "1.0.0".
int compare_versions(const std::string& a, const std::string& b);
// "nome@versão" -> name and version ("" for the newest).
bool parse_spec(const std::string& spec, std::string& name, std::string& version);
// A URL found in `base` (an index or a file in it), made absolute.
std::string resolve_url(const std::string& base, const std::string& ref);

struct Installed {
    std::string name, version;
    std::vector<std::string> depends;
};

using Fetch = std::function<bool(const std::string& url, std::string& body, std::string& error)>;

struct Options {
    std::string project_dir;  // packages.cfg goes here, packages in project_dir/packages
    std::string packages_dir; // overrides project_dir/packages (global installs)
    bool record = true;       // keep packages.cfg up to date
    std::string index_url = kDefaultIndex;
    Fetch fetch;
};

// `mindstone pkg ...`: the arguments after "pkg". Returns the exit status.
int run_command(const std::vector<std::string>& args, const Options& options, std::ostream& out,
                std::ostream& err);

class Manager {
public:
    explicit Manager(Options options);

    bool load_index(std::ostream& err);
    const Index& index() const { return index_; }

    std::map<std::string, Installed> installed() const;
    // Installs the packages and what they depend on. Already installed ones
    // are kept unless another version is asked for or `upgrade` is set.
    bool install(const std::vector<std::string>& specs, bool upgrade, std::ostream& out, std::ostream& err);
    bool remove(const std::vector<std::string>& names, std::ostream& out, std::ostream& err);
    // What packages.cfg asks for ("nome@versão" per line).
    std::vector<std::string> project_specs() const;

    std::string packages_dir() const;

private:
    Options opt_;
    Index index_;
    bool index_loaded_ = false;

    bool get(const std::string& url, std::string& body, std::string& error) const;
    bool install_release(const Release& r, std::ostream& out, std::ostream& err);
    void record(const std::map<std::string, std::string>& add, const std::vector<std::string>& drop) const;
};

} // namespace stone::pkg
