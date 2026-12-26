package io.github.alerrandrov.mindstone

import java.io.File

/** Who signs the versions: one person for all the projects, noted outside them. */
data class GitAuthor(val name: String, val email: String) {
    val isValid: Boolean
        get() = name.isNotBlank() && EMAIL.matches(email) && name.none { it == '<' || it == '>' || it.isISOControl() }

    fun save(files: File) = File(files, FILE).writeText("$name\n$email\n")

    companion object {
        private const val FILE = "git-autor"
        private val EMAIL = Regex("[^\\s<>@]+@[^\\s<>@]+")

        /** Null until the first version. */
        fun load(files: File): GitAuthor? {
            val lines = File(files, FILE).takeIf { it.isFile }?.readLines().orEmpty()
            return if (lines.size < 2) null else GitAuthor(lines[0], lines[1]).takeIf { it.isValid }
        }
    }
}

/**
 * The versions of a project: git (see [GitEngine]) with the rules of the
 * app. Everything here is slow, so off the main thread, and waits for a
 * build or another change of versions to finish.
 */
class Versions(private val store: ProjectStore, val project: Project) {
    private val dir get() = project.dir.path

    val started: Boolean get() = File(project.dir, GIT).let { it.exists() || it.isLink() }

    fun start() = alone { GitEngine.create(dir) }

    fun changes(): List<GitChange> = alone { GitEngine.changes(dir) }

    /** Makes a version of the changes in [paths]; returns its id. */
    fun save(paths: List<String>, message: String): String = alone {
        val author = author()
        GitEngine.commit(dir, paths, message.trim(), author.name, author.email)
    }

    internal fun author() =
        GitAuthor.load(store.files) ?: throw ProjectException("Informe antes seu nome e e-mail, na tela Versões")

    /** The newest versions, or those before [after]. */
    fun history(after: String? = null): List<GitVersion> = alone { GitEngine.log(dir, after, PAGE) }

    fun diff(version: String?, path: String): GitDiff = alone { GitEngine.diff(dir, version, path) }

    fun changesOf(version: String): List<GitChange> = alone { GitEngine.versionChanges(dir, version) }

    /** Undoes the change in a file; a new one is deleted. */
    fun discard(path: String) = alone {
        if (path == Project.CONFIG) project.replaceConfig(project.withIdentity(GitEngine.fileAt(dir, null, path)))
        else GitEngine.discard(dir, path)
    }

    /**
     * Makes the files as they were in [version]. That is a new version, and
     * so is what was not saved yet: nothing is lost.
     */
    fun goBack(version: GitVersion) {
        alone {
            val author = author()
            saveUnsaved("Antes de voltar")
            val config = project.withIdentity(GitEngine.fileAt(dir, version.id, Project.CONFIG))
            GitEngine.goBack(dir, version.id, Project.CONFIG, config, "Volta para: ${version.title}", author.name, author.email)
        }
    }

    /** Before the files change by themselves. A folder with its own repository cannot be in a version, and stays as it is. */
    internal fun saveUnsaved(message: String) {
        val paths = changes().map { it.path }.filter { !it.endsWith("/") }
        if (paths.isNotEmpty()) save(paths, message)
    }

    private fun <T> alone(work: () -> T): T = ProjectStore.alone(work)

    companion object {
        const val GIT = ".git"
        const val PAGE = 50
    }
}
