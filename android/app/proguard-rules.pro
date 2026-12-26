# JNI looks these methods up by class and method name.
-keep class io.github.alerrandrov.mindstone.NativeEngine { *; }
-keep class io.github.alerrandrov.mindstone.NativeTools { *; }
-keep class io.github.alerrandrov.mindstone.GitEngine { *; }
# The package manager calls fetch() on this class from C++.
-keep class io.github.alerrandrov.mindstone.HttpFetcher { *; }
# git asks for its requests, and tells how they go, from C++.
-keep class io.github.alerrandrov.mindstone.GitHubConnection { *; }
-keep class io.github.alerrandrov.mindstone.GitProgress { *; }
