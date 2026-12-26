package io.github.alerrandrov.mindstone

import android.content.Context
import android.util.Log
import java.io.ByteArrayOutputStream
import java.io.File
import java.io.IOException
import java.io.InputStream
import java.util.concurrent.TimeUnit
import java.util.concurrent.locks.ReentrantLock
import kotlin.concurrent.withLock

/** The projects of the app, in files/projects; [files] is the app's private folder. */
class ProjectStore(val files: File) {
    val root = File(files, "projects")
    val globalPackages = File(files, "packages")
    private val savesRoot = File(files, "saves")

    /** Where the games made from a project stay. */
    fun builds(project: Project) = File(files, "builds/${project.name}")

    fun list(): List<Project> =
        folders().map { at(it.name) }.map { it to it.lastModified() }.sortedByDescending { it.second }.map { it.first }

    fun get(name: String): Project? = folders().find { it.name == name }?.let { at(name) }

    fun projectOf(file: File): Project? {
        val base = root.canonicalFile
        val f = file.canonicalFile
        if (f == base || !f.startsWith(base)) return null
        return get(f.relativeTo(base).invariantSeparatorsPath.substringBefore('/'))
    }

    /** A project with [mainText] in main.ss. */
    fun create(name: String, mainText: String): Project {
        val p = reserve(name)
        try {
            File(p.dir, Project.DEFAULT_MAIN).writeText(mainText)
            p.setMain(Project.DEFAULT_MAIN)
        } catch (e: Exception) {
            delete(p)
            throw if (e is IOException) ProjectException("Não foi possível criar o projeto: ${e.message}") else e
        }
        return p
    }

    /** [base], or "base 2", "base 3"… if taken. Names that differ only in case are the same. */
    fun uniqueName(base: String): String {
        if (!isTaken(base)) return base
        var n = 2
        while (true) {
            val suffix = " $n"
            val name = base.take(60 - suffix.length).trimEnd() + suffix
            if (!isTaken(name)) return name
            n++
        }
    }

    /** A new project of an example, numbered if there is one already: it may have the user's changes. */
    fun createExample(context: Context, name: String): Project =
        create(uniqueName(name), context.assets.open("examples/${name.lowercase()}.ss").use { it.readBytes().decodeToString() })

    fun rename(project: Project, newName: String): Project {
        if (newName == project.name) return project
        checkName(newName)
        if (!newName.equals(project.name, ignoreCase = true) && isTaken(newName)) throw taken(newName)
        val to = at(newName)
        // The screen is waiting for this one, so not for long.
        if (!WORK.tryLock(1, TimeUnit.SECONDS)) {
            throw ProjectException("Um jogo está sendo gerado ou uma versão está sendo mudada. Espere terminar e tente de novo")
        }
        try {
            moveFolder(project.dir, to.dir)
            for ((old, new) in listOf(project.saves to to.saves, builds(project) to builds(to))) {
                if (!old.exists()) continue
                if (!newName.equals(project.name, ignoreCase = true)) deleteTree(new)
                moveFolder(old, new)
            }
        } finally {
            WORK.unlock()
        }
        return to
    }

    /** A copy of the files; it starts without what the game has stored. */
    fun duplicate(project: Project): Project = alone {
        val copy = reserve(uniqueName(project.name))
        try {
            copyContents(project.dir, copy.dir)
            copy.forgetIdentity()
        } catch (e: Exception) {
            delete(copy)
            throw ProjectException("Não foi possível duplicar: ${e.message}")
        }
        copy
    }

    fun delete(project: Project): Unit = alone {
        deleteTree(project.dir)
        deleteTree(project.saves)
        deleteTree(builds(project))
    }

    fun projectsWithPackage(name: String): List<Project> = list().filter { it.gameInfo().packageName == name }

    private val usedPackages = File(files, "keys/usados")

    /** A game with this package was made here; its project may be deleted, but not the game. */
    fun packageWasUsed(name: String) {
        if (usedPackages.isFile && name in usedPackages.readLines()) return
        usedPackages.parentFile!!.mkdirs()
        usedPackages.appendText(name + "\n")
    }

    /**
     * The project's Android package, or a new one that no other game has, or
     * the new game would replace it: here, made before, or [installed].
     */
    fun packageFor(project: Project, installed: (String) -> Boolean = { false }): String {
        val info = project.gameInfo()
        info.packageName?.let { return it }
        val base = Names.defaultPackage(info.name)
        val taken = list().mapNotNull { it.gameInfo().packageName }.toSet() +
            (if (usedPackages.isFile) usedPackages.readLines() else emptyList())
        return generateSequence(1) { it + 1 }.map { if (it == 1) base else "${base}_$it" }
            .first { it !in taken && !installed(it) }
    }

    /** A project whose main script is this file, which may come from anywhere. */
    fun importScript(fileName: String, input: InputStream): Project {
        val limit = 1_048_576
        val bytes = input.buffered().use { source ->
            val out = ByteArrayOutputStream()
            val buffer = ByteArray(64 * 1024)
            while (out.size() <= limit) {
                val n = source.read(buffer)
                if (n < 0) break
                out.write(buffer, 0, n)
            }
            out.toByteArray()
        }
        val ext = fileName.substringAfterLast('.', "")
        val text = bytes.decodeToString()
        if (Project.isLua(fileName) || bytes.size > limit || !text.encodeToByteArray().contentEquals(bytes) || '\u0000' in text) {
            throw ProjectException("\"$fileName\" não é um script StoneScript nem um projeto em .zip")
        }
        return create(uniqueName(Names.sanitizeProject(fileName.removeSuffix(".$ext"))), text)
    }

    /** Makes a project of a folder that is elsewhere in the app, moving it; numbers the name if taken. */
    internal fun adopt(folder: File, name: String): Project {
        val p = at(uniqueName(name))
        moveFolder(folder, p.dir)
        return p
    }

    /** An empty project folder, with nothing left over from an older one. */
    private fun reserve(name: String): Project {
        checkName(name)
        if (isTaken(name)) throw taken(name)
        val p = at(name)
        if (!p.dir.mkdirs()) throw ProjectException("Não foi possível criar a pasta do projeto")
        deleteTree(p.saves)
        deleteTree(builds(p))
        return p
    }

    private fun at(name: String) = Project(File(root, name), File(savesRoot, name))

    private fun folders() = root.listFiles().orEmpty().filter { it.isDirectory && !it.name.startsWith(".") }

    private fun isTaken(name: String) = folders().any { it.name.equals(name, ignoreCase = true) }

    private fun checkName(name: String) {
        if (!Names.isValidProject(name)) {
            throw ProjectException("Use letras, números, espaço, - e _ (até 60 caracteres)")
        }
    }

    private fun taken(name: String) = ProjectException("Já existe um projeto chamado \"$name\"")

    private fun moveFolder(from: File, to: File) {
        to.parentFile!!.mkdirs()
        moveFile(from, to)
    }

    companion object {
        /** Held by what uses a whole project: builds, versions, copies. */
        private val WORK = ReentrantLock()

        /** Runs [work] when nothing else is using whole projects. It may wait: not for the main thread. */
        internal fun <T> alone(work: () -> T): T = WORK.withLock(work)

        private const val EXAMPLES_FLAG = "examples_installed_v1"
        private var ready = false

        /**
         * The app's projects. The first call brings what older versions left
         * (see [LegacyMigration]) or, in a new installation, the examples.
         */
        @Synchronized
        fun open(context: Context): ProjectStore {
            val app = context.applicationContext
            val store = ProjectStore(app.filesDir)
            if (ready) return store
            val prefs = app.getSharedPreferences("mindstone", Context.MODE_PRIVATE)
            val isNew = !prefs.getBoolean(EXAMPLES_FLAG, false) && !File(app.filesDir, "scripts").exists()
            deleteTree(File(app.filesDir, ProjectZip.TMP))
            deleteTree(File(app.filesDir, Remotes.TMP))
            try {
                LegacyMigration.run(app.filesDir, app.packageName)
                if (isNew) installExamples(app, store)
                prefs.edit().putBoolean(EXAMPLES_FLAG, true).apply()
                ready = true
            } catch (e: Exception) {
                Log.e("mindstone", "could not prepare the projects; will try again", e)
            }
            return store
        }

        private fun installExamples(context: Context, store: ProjectStore) {
            for (name in examples(context)) if (!store.isTaken(name)) store.createExample(context, name)
        }

        /** The names of the examples that come with this version of the app. */
        fun examples(context: Context): List<String> = context.assets.list("examples").orEmpty().sorted()
            .map { it.substringBeforeLast('.').replaceFirstChar { c -> c.uppercase() } }

        /** Makes [open] look again at what is on disk, as in a new process. */
        @Synchronized
        internal fun reset() {
            ready = false
        }
    }
}
