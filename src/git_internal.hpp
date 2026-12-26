// What git.cpp (the history in the folder) and git_remote.cpp (the history
// elsewhere) share. Needs git2.h.
#pragma once
#include <git2.h>

#include <filesystem>
#include <string>

#include "stone/git.hpp"

namespace stone::git::internal {

template <typename T, void (*Free)(T*)>
struct Owned {
    T* p = nullptr;
    Owned() = default;
    Owned(const Owned&) = delete;
    Owned& operator=(const Owned&) = delete;
    ~Owned() { Free(p); }
    T** out() { return &p; }
    operator T*() const { return p; }
};
using Repo = Owned<git_repository, git_repository_free>;
using Index = Owned<git_index, git_index_free>;
using Tree = Owned<git_tree, git_tree_free>;
using Commit = Owned<git_commit, git_commit_free>;
using Ref = Owned<git_reference, git_reference_free>;
using DiffList = Owned<git_diff, git_diff_free>;
using Entry = Owned<git_tree_entry, git_tree_entry_free>;
using Walk = Owned<git_revwalk, git_revwalk_free>;
using Signature = Owned<git_signature, git_signature_free>;
using Config = Owned<git_config, git_config_free>;
using Blob = Owned<git_blob, git_blob_free>;
using Builder = Owned<git_treebuilder, git_treebuilder_free>;
using StatusList = Owned<git_status_list, git_status_list_free>;

// Notes the message; always false.
bool fail(std::string& error, const std::string& message);

// The same for a libgit2 call that failed.
bool failed(std::string& error, const std::string& what);

std::filesystem::path local(const std::string& dir, const std::string& path);

// Opens the repository in dir/.git. One that sends git elsewhere is refused:
// the project may come from anyone.
bool open(const std::string& dir, Repo& repo, std::string& error);

// The last version; null when there is none yet.
bool head(git_repository* repo, Commit& out, std::string& error);
bool head_tree(git_repository* repo, Tree& out, std::string& error);

// For what writes.
bool may_write(git_repository* repo, std::string& error);

// No name in a version may lead out of the project, or into its history.
bool safe(const std::string& path);

}  // namespace stone::git::internal
