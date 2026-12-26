package io.github.alerrandrov.mindstone

import java.io.File

/**
 * What a slow work over the network tells while it goes, and how to stop it.
 * [show] is called often, from the thread of the work, with how much is
 * done; the total is 0 while unknown.
 */
class GitProgress(private val show: (Long, Long) -> Unit = { _, _ -> }) {
    private var connection: GitHubConnection? = null

    @Volatile var cancelled = false
        private set

    /** From any thread. The connection is closed too, as it may be waiting for the site. */
    @Synchronized
    fun cancel() {
        cancelled = true
        connection?.cancel()
    }

    /** Called from C++ (see git_jni.cpp); false stops the work. */
    fun update(done: Long, total: Long): Boolean {
        show(done, total)
        return !cancelled
    }

    internal fun <T> use(github: GitHub, work: (GitHubConnection) -> T): T {
        val c = github.connection()
        synchronized(this) {
            connection = c
            if (cancelled) c.cancel()
        }
        try {
            return work(c)
        } finally {
            synchronized(this) { connection = null }
            c.close()
        }
    }
}

/**
 * The projects at GitHub. Like [Versions], slow and one at a time; and
 * nothing here loses a version, on either side.
 */
class Remotes(private val store: ProjectStore, private val github: GitHub) {
    /** Where the project is, as of the last check; null if only here. */
    fun state(p: Project): GitRemote? = alone { if (Versions(store, p).started) GitEngine.remote(p.dir.path) else null }

    /**
     * Whether GitHub has a version that [check] did not see yet. A slow
     * connection makes nothing else wait: the project is only read.
     */
    fun hasNews(p: Project, progress: GitProgress): Boolean {
        val known = state(p) ?: return false
        return progress.use(github) { github.lastVersion(it, known.url, known.branch) } != known.last
    }

    /** Asks GitHub what is new there; nothing in the project changes. */
    fun check(p: Project, progress: GitProgress) = alone { fetch(p, progress) }

    private fun fetch(p: Project, progress: GitProgress) = progress.use(github) { GitEngine.fetch(p.dir.path, it, progress) }

    /** Makes a repository in the person's account and sends everything. If that fails, [send] goes on from there. */
    fun publish(p: Project, name: String, private: Boolean, progress: GitProgress) = alone {
        if (!GitHubUrl.isValidName(name)) throw ProjectException("No nome do repositório, use letras sem acento, números, ponto, - e _")
        if (state(p) != null) throw ProjectException("Este projeto já está ligado a um repositório")
        if (!Versions(store, p).started || GitEngine.log(p.dir.path, null, 1).isEmpty()) {
            throw ProjectException("Salve uma versão antes de publicar")
        }
        GitEngine.setRemote(p.dir.path, GitHubUrl.of(github.createRepo(name, private).fullName))
        push(p, progress)
    }

    /** Sends the versions that are only here. If there are others there, asks to receive before. */
    fun send(p: Project, progress: GitProgress) = alone { push(p, progress) }

    private fun push(p: Project, progress: GitProgress) = progress.use(github) { GitEngine.push(p.dir.path, it, progress) }

    /**
     * Joins what is there with what is here. When that needs a decision,
     * returns the files, and the project stays as it was; call again with a
     * choice for each: true takes the one from GitHub. Those are about what
     * was shown, so GitHub is not asked again. What was not saved becomes a
     * version first.
     */
    fun receive(p: Project, choices: Map<String, Boolean>, progress: GitProgress): List<GitConflict> = alone {
        val dir = p.dir.path
        val versions = Versions(store, p)
        val author = versions.author()
        if (choices.isEmpty()) fetch(p, progress)
        if ((GitEngine.remote(dir)?.toReceive ?: 0) == 0) return@alone emptyList()
        versions.saveUnsaved("Antes de receber")
        val config = Project.agreed(GitEngine.sides(dir, Project.CONFIG))
        GitEngine.receive(dir, choices, Project.CONFIG, config, author.name, author.email)
    }

    /** What changes in a file from here ('-') to there ('+'). */
    fun compare(p: Project, path: String): GitDiff = alone { GitEngine.compare(p.dir.path, path) }

    /** Makes a project of [repo] ("ana/jogo"), which shows up only when complete. */
    fun download(repo: String, progress: GitProgress): Project = alone {
        val tmp = File(store.files, TMP)
        deleteTree(tmp)
        try {
            tmp.mkdirs()
            val content = File(tmp, "content")
            progress.use(github) { GitEngine.clone(content.path, GitHubUrl.of(repo), it, progress) }
            store.adopt(content, Names.sanitizeProject(repo.substringAfter('/'))).also { deleteTree(it.saves) }
        } finally {
            deleteTree(tmp)
        }
    }

    /** The project and the repository go on, each by itself. */
    fun forget(p: Project) = alone { GitEngine.setRemote(p.dir.path, "") }

    private fun <T> alone(work: () -> T): T = ProjectStore.alone(work)

    internal companion object {
        const val TMP = "tmp-clone"
    }
}
