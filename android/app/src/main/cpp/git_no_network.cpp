// libgit2 has ways of its own to reach other repositories: plain sockets and
// folders. Here every request goes through the app (GitHubConnection.kt), so
// the linker puts these in their place (--wrap, in CMakeLists.txt) and drops
// that code: the library cannot connect to anything by itself.
extern "C" {
int __wrap_git_smart_subtransport_http(void*, void*, void*) { return -1; }
int __wrap_git_smart_subtransport_git(void*, void*, void*) { return -1; }
int __wrap_git_transport_local(void*, void*, void*) { return -1; }
}
