package io.github.alerrandrov.mindstone

import java.io.File

/** The projects of the app, in files/projects; [files] is the app's private folder. */
class ProjectStore(val files: File) {
    val root = File(files, "projects")
    val globalPackages = File(files, "packages")
    private val savesRoot = File(files, "saves")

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
        File(p.dir, Project.DEFAULT_MAIN).writeText(mainText)
        p.setMain(Project.DEFAULT_MAIN)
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

    fun rename(project: Project, newName: String): Project {
        if (newName == project.name) return project
        checkName(newName)
        if (!newName.equals(project.name, ignoreCase = true) && isTaken(newName)) throw taken(newName)
        val to = at(newName)
        moveFolder(project.dir, to.dir)
        if (project.saves.exists()) {
            to.saves.takeIf { !newName.equals(project.name, ignoreCase = true) }?.deleteRecursively()
            moveFolder(project.saves, to.saves)
        }
        return to
    }

    /** A copy of the files; it starts without what the game has stored. */
    fun duplicate(project: Project): Project {
        val copy = reserve(uniqueName(project.name))
        try {
            project.dir.copyRecursively(copy.dir, overwrite = true)
        } catch (e: Exception) {
            delete(copy)
            throw ProjectException("Não foi possível duplicar: ${e.message}")
        }
        return copy
    }

    fun delete(project: Project) {
        project.dir.deleteRecursively()
        project.saves.deleteRecursively()
    }

    /** An empty project folder, with no leftover saves of an older one. */
    private fun reserve(name: String): Project {
        checkName(name)
        if (isTaken(name)) throw taken(name)
        val p = at(name)
        if (!p.dir.mkdirs()) throw ProjectException("Não foi possível criar a pasta do projeto")
        p.saves.deleteRecursively()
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
}

/** Renames a file or folder, also when only the case of the name changes. The caller checks that [to] is free. */
internal fun moveFile(from: File, to: File) {
    val caseOnly = from.parentFile == to.parentFile && from.name.equals(to.name, ignoreCase = true)
    val ok = if (caseOnly) {
        val step = File(from.parentFile, ".mover-${from.name}")
        from.renameTo(step) && (step.renameTo(to) || !step.renameTo(from))
    } else {
        from.renameTo(to)
    }
    if (!ok || !to.exists()) throw ProjectException("Não foi possível mudar \"${from.name}\" para \"${to.name}\"")
}
