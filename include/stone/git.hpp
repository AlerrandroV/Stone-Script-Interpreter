// The history of a project's folder, in an ordinary git repository inside
// it (FOLDER/.git), on libgit2. For the Android IDE.
//
// Projects come from anywhere, so whatever the repository says, nothing
// outside the folder is read or written, and no program is run. Every
// function returns false, with a message for the user in `error`. The caller
// makes sure that two of them never run at the same time.
#pragma once
#include <cstdint>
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
    int old_line, new_line;  // from 1; -1 on the side that does not have it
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

// Undoes the change in a file; a new one is deleted.
bool discard(const std::string& dir, const std::string& path, std::string& error);

// Makes the files as they were in `version`; the history does not change.
// Files that are in no version stay, so save the changes before.
bool checkout(const std::string& dir, const std::string& version, std::string& error);

}  // namespace stone::git
