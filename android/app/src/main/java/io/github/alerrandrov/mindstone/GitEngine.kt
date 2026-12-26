package io.github.alerrandrov.mindstone

/** [kind]: 'N'ew, 'M'odified or 'D'eleted. A [path] that ends with / is a folder with a repository of its own. */
data class GitChange(val kind: Char, val path: String)

/** [time] in seconds since 1970, [offset] the author's time zone in minutes. */
data class GitVersion(val id: String, val author: String, val email: String, val message: String, val time: Long, val offset: Int) {
    val title get() = message.lineSequence().first()
}

/** [kind]: '+' came in, '-' went out, '=' is the same, '@' starts another part. [old] and [new] count from 1, but '@' may start at 0. */
data class GitLine(val kind: Char, val old: Int, val new: Int, val text: String)

/** [binary]: not text, or too large. [cut]: only the first lines. */
data class GitDiff(val binary: Boolean, val cut: Boolean, val lines: List<GitLine>)

/** Where else the project is, and how many versions are only here or only there; [last] is the newest one seen there in [branch]. */
data class GitRemote(val url: String, val toSend: Int, val toReceive: Int, val branch: String, val last: String) {
    /** "ana/jogo"; null if it is not at GitHub, as in a project that came from a PC. */
    val repo get() = GitHubUrl.parse(url)

    /** The address without the name or the password that it may have. */
    val shown get() = url.replace(Regex("//[^/]*@"), "//")
}

/** A file that changed on both sides: 'N'ew, 'M'odified or 'D'eleted on each. */
data class GitConflict(val path: String, val here: Char, val there: Char)

/** A file when the two sides parted, here and there; null where it is not. */
class GitSides(val before: String?, val here: String?, val there: String?)

/**
 * The history of a project's folder (include/stone/git.hpp, through
 * app/src/main/cpp/git_jni.cpp). Slow: off the main thread, and one call at
 * a time ([Versions] sees to it). An error is a [ProjectException]. Games
 * do not have this library, and never touch this class.
 */
object GitEngine {
    init {
        System.loadLibrary("mindstone_git")
    }

    fun create(dir: String) {
        results(nativeCreate(dir))
    }

    fun changes(dir: String): List<GitChange> = changesIn(nativeChanges(dir))

    fun commit(dir: String, paths: List<String>, message: String, name: String, email: String): String =
        results(nativeCommit(dir, paths.toTypedArray(), message, name, email)).first()

    fun log(dir: String, after: String?, limit: Int): List<GitVersion> =
        results(nativeLog(dir, after.orEmpty(), limit)).chunked(6)
            .map { GitVersion(it[0], it[1], it[2], it[3], it[4].toLong(), it[5].toInt()) }

    /** [version] null compares the folder with the last version. */
    fun diff(dir: String, version: String?, path: String): GitDiff {
        return diffIn(nativeDiff(dir, version.orEmpty(), path))
    }

    private fun diffIn(all: Array<String>): GitDiff {
        val r = results(all)
        val lines = r.drop(1).map { it.split(' ', limit = 4) }
            .map { GitLine(it[0].single(), it[1].toInt(), it[2].toInt(), it[3]) }
        return GitDiff(r[0] == "binary", r[0] == "cut", lines)
    }

    fun versionChanges(dir: String, version: String): List<GitChange> = changesIn(nativeVersionChanges(dir, version))

    fun discard(dir: String, path: String) {
        results(nativeDiscard(dir, path))
    }

    /** The text of a file in [version], or in the last one if null; null if it is not there. */
    fun fileAt(dir: String, version: String?, path: String): String? = results(nativeFileAt(dir, version.orEmpty(), path)).firstOrNull()

    /** Makes the files as in [version], but [own] with [text] (null: without it), and saves that as a new version. */
    fun goBack(dir: String, version: String, own: String, text: String?, message: String, name: String, email: String) {
        results(nativeGoBack(dir, version, own, text, message, name, email))
    }

    // --- the same history at GitHub ---

    /** "" forgets it. */
    fun setRemote(dir: String, url: String) {
        results(nativeSetRemote(dir, url))
    }

    fun remote(dir: String): GitRemote? =
        results(nativeRemote(dir)).let { r -> GitRemote(r[0], r[1].toInt(), r[2].toInt(), r[3], r[4]) }.takeIf { it.url.isNotEmpty() }

    fun fetch(dir: String, connection: GitHubConnection, progress: GitProgress) {
        results(nativeFetch(dir, connection, progress))
    }

    fun push(dir: String, connection: GitHubConnection, progress: GitProgress) {
        results(nativePush(dir, connection, progress))
    }

    /** [dir] must not exist. */
    fun clone(dir: String, url: String, connection: GitHubConnection, progress: GitProgress) {
        results(nativeClone(dir, url, connection, progress))
    }

    fun sides(dir: String, path: String): GitSides =
        results(nativeSides(dir, path)).map { if (it.startsWith("1")) it.substring(1) else null }.let { GitSides(it[0], it[1], it[2]) }

    /** Joins what [fetch] brought, with [texts] as what [own] has on each side; what needs a choice comes back. */
    fun receive(dir: String, choices: Map<String, Boolean>, own: String, texts: GitSides, name: String, email: String): List<GitConflict> {
        val (theirs, ours) = choices.keys.partition { choices.getValue(it) }
        return results(nativeReceive(dir, ours.toTypedArray(), theirs.toTypedArray(), own, texts.before, texts.here, texts.there, name, email))
            .map { GitConflict(it.substring(2), it[0], it[1]) }
    }

    fun compare(dir: String, path: String): GitDiff = diffIn(nativeCompare(dir, path))

    private fun changesIn(r: Array<String>) = results(r).map { GitChange(it[0], it.substring(1)) }

    private fun results(r: Array<String>): List<String> {
        if (r[0].isNotEmpty()) throw ProjectException(r[0])
        return r.drop(1)
    }

    @JvmStatic private external fun nativeCreate(dir: String): Array<String>
    @JvmStatic private external fun nativeChanges(dir: String): Array<String>
    @JvmStatic private external fun nativeCommit(dir: String, paths: Array<String>, message: String, name: String,
                                                 email: String): Array<String>
    @JvmStatic private external fun nativeLog(dir: String, after: String, limit: Int): Array<String>
    @JvmStatic private external fun nativeDiff(dir: String, version: String, path: String): Array<String>
    @JvmStatic private external fun nativeVersionChanges(dir: String, version: String): Array<String>
    @JvmStatic private external fun nativeDiscard(dir: String, path: String): Array<String>
    @JvmStatic private external fun nativeFileAt(dir: String, version: String, path: String): Array<String>
    @JvmStatic private external fun nativeGoBack(dir: String, version: String, own: String, text: String?, message: String,
                                                 name: String, email: String): Array<String>
    @JvmStatic private external fun nativeSetRemote(dir: String, url: String): Array<String>
    @JvmStatic private external fun nativeRemote(dir: String): Array<String>
    @JvmStatic private external fun nativeFetch(dir: String, connection: GitHubConnection, progress: GitProgress): Array<String>
    @JvmStatic private external fun nativePush(dir: String, connection: GitHubConnection, progress: GitProgress): Array<String>
    @JvmStatic private external fun nativeClone(dir: String, url: String, connection: GitHubConnection,
                                                progress: GitProgress): Array<String>
    @JvmStatic private external fun nativeSides(dir: String, path: String): Array<String>
    @JvmStatic private external fun nativeReceive(dir: String, ours: Array<String>, theirs: Array<String>, own: String, before: String?,
                                                  here: String?, there: String?, name: String, email: String): Array<String>
    @JvmStatic private external fun nativeCompare(dir: String, path: String): Array<String>
}
