// The history of a project's folder, in an ordinary git repository inside
// it (FOLDER/.git), on libgit2. For the Android IDE.
//
// Projects come from anywhere, so whatever the repository says, nothing
// outside the folder is read or written, and no program is run. Every
// function returns false, with a message for the user in `error`. The caller
// makes sure that two of them never run at the same time.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace stone::git {

struct Change {
    char kind;         // 'N'ew, 'M'odified or 'D'eleted
    std::string path;  // ends with '/' when it is a folder with a repository of its own
};

struct Version {
    std::string id, author, email, message;
    std::int64_t time;  // seconds since 1970
    int offset;         // the author's time zone, in minutes
};

struct Author {
    std::string name, email;
};

// Starts the history, on the branch "main", without any version.
bool create(const std::string& dir, std::string& error);

// What is different from the last version, by path.
bool changes(const std::string& dir, std::vector<Change>& out, std::string& error);

// Makes a version with the changes in `paths`; the others stay as changes.
bool commit(const std::string& dir, const std::vector<std::string>& paths, const std::string& message,
            const Author& author, std::string& id, std::string& error);

// The versions, newest first: those older than `after`, or from the last one if it is empty.
bool log(const std::string& dir, const std::string& after, int limit, std::vector<Version>& out, std::string& error);

struct Line {
    char kind;               // '+' came in, '-' went out, ' ' is the same, '@' starts another part of the file
    int old_line, new_line;  // from 1; -1 on the side that does not have it. '@': where the part starts, 0 in an empty file
    std::string text;
};

struct Diff {
    bool binary = false;  // not text, or over 1 MB: no lines
    bool cut = false;     // only the first kMaxLines lines
    std::vector<Line> lines;
};
constexpr int kMaxLines = 5000;

// What changed in a file: in the folder since the last version, or in `version` since the one before it.
bool diff(const std::string& dir, const std::string& version, const std::string& path, Diff& out, std::string& error);

// The files that `version` changed.
bool version_changes(const std::string& dir, const std::string& version, std::vector<Change>& out, std::string& error);

// A file as the last version, or `version`, has it; false in `exists` if it does not.
bool file_at(const std::string& dir, const std::string& version, const std::string& path, bool& exists, std::string& text,
             std::string& error);

// Undoes the change in a file; a new one is deleted.
bool discard(const std::string& dir, const std::string& path, std::string& error);

// A file that does not go back with the others: it gets this text, or goes away.
struct Own {
    std::string path;  // empty when there is none
    bool exists = false;
    std::string text;
};

// Makes the files as they were in `version`, and a new version of that, with
// `message`; its id is empty when nothing is different from the last one.
// Nothing is lost: a change that is not in a version yet refuses it (save
// before), and files that are in no version, ignored ones too, stay as they
// are and out of the new version. Until everything is ready to be put in
// its place, nothing in the folder changes.
bool go_back(const std::string& dir, const std::string& version, const Own& own, const std::string& message,
             const Author& author, std::string& id, std::string& error);

// The same history elsewhere: a repository at GitHub, reached by HTTPS. The
// app makes the requests, with the access to the account: this side only says
// which, and never sees the access. All of them are to addresses that start
// with the one given to set_remote or clone.
class Http {
public:
    virtual ~Http() = default;
    // Starts a request, one at a time: a GET if `type` is empty, or a POST of
    // that content type, whose body comes in pieces by write. False, with a
    // message for the user, if it failed.
    virtual bool open(const std::string& url, const std::string& type, std::string& error) = 0;
    virtual bool write(const char* data, std::size_t size, std::string& error) = 0;
    // How many bytes of the answer were read; 0 at its end, -1 if it failed.
    virtual long read(char* data, std::size_t size, std::string& error) = 0;
    virtual void close() = 0;
};

// Called often while the network is in use, with how much is done; `total` is 0 while unknown. False stops it.
using Progress = std::function<bool(std::int64_t done, std::int64_t total)>;

struct Remote {
    std::string url;  // empty when the project is in no other place
    int to_send = 0, to_receive = 0;  // versions, as of the last fetch or push
    std::string branch, last;         // the branch, and the last version there as of then; empty if none
};

// The most that a project from elsewhere may have, as in a zip.
struct Limits {
    int files = 5000;
    std::int64_t bytes = 200 << 20;
};

// The address of the project's repository, https://github.com/OWNER/NAME; "" forgets it.
bool set_remote(const std::string& dir, const std::string& url, std::string& error);
bool remote(const std::string& dir, Remote& out, std::string& error);

// Brings the versions that are there, without changing the project's.
bool fetch(const std::string& dir, Http& http, const Progress& progress, std::string& error, Limits limits = {});

// Sends the versions that are not there yet; refuses if there are others there to receive first.
bool push(const std::string& dir, Http& http, const Progress& progress, std::string& error);

// A file that changed on both sides, in ways that do not join: 'M'odified, 'D'eleted or 'N'ew on each.
struct Conflict {
    std::string path;
    char here, there;
};
struct Choice {
    std::string path;
    bool theirs;
};

// A file as it was when the two histories parted, as it is here and as it is there.
struct Sides {
    Own before, here, there;
};
bool sides(const std::string& dir, const std::string& path, Sides& out, std::string& error);

// Joins the versions brought by fetch with the project's, as a new version
// if both have something new. When files changed in ways that do not join
// and `choices` does not have all of them, they are left in `conflicts` and
// nothing changes. `own`, if it has a path, is what to take for that file on
// each side, instead of what is there. Nothing is lost, as in go_back.
bool receive(const std::string& dir, const std::vector<Choice>& choices, const Sides& own, const Author& author,
             std::vector<Conflict>& conflicts, std::string& error);

// What changes in a file from here to there.
bool compare(const std::string& dir, const std::string& path, Diff& out, std::string& error);

// Makes the folder `dir`, which must not exist, with the files and the history of the main branch.
bool clone(const std::string& dir, const std::string& url, Http& http, const Progress& progress, std::string& error,
           Limits limits = {});

}  // namespace stone::git
