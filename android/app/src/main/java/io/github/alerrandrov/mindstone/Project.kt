package io.github.alerrandrov.mindstone

import java.io.File

/**
 * A game: the folder [dir] with its scripts, modules and packages. What the
 * game stores is in [saves], outside the folder, so exporting the project
 * does not carry it. Paths inside the project are relative, with "/".
 */
class Project(val dir: File, val saves: File) {
    val name: String get() = dir.name
    private val config get() = File(dir, CONFIG)

    /** The file at [rel]; "" is the project's folder. */
    fun file(rel: String): File {
        val f = File(dir, rel)
        require(!rel.startsWith("/") && f.normalize().startsWith(dir.normalize())) { "outside the project: $rel" }
        return if (rel.isEmpty()) dir else f
    }

    /** The path of [file] inside the project ("" for its folder), or null if it is elsewhere. */
    fun relative(file: File): String? {
        val base = dir.canonicalFile
        val f = file.canonicalFile
        return if (f.startsWith(base)) f.toRelativeString(base).replace(File.separatorChar, '/') else null
    }

    /**
     * The script that ▶ runs: the one in project.cfg, else main.ss, else the
     * only script in the project's folder. Null when the user must choose.
     */
    fun main(): String? {
        val chosen = configLines().firstNotNullOfOrNull { MAIN_LINE.matchEntire(it)?.groupValues?.get(1) }
        if (chosen != null && runCatching { file(chosen).isFile }.getOrDefault(false)) return chosen
        if (File(dir, DEFAULT_MAIN).isFile) return DEFAULT_MAIN
        return dir.listFiles().orEmpty().filter { it.isFile && isStone(it.name) }.singleOrNull()?.name
    }

    /** Every script that could be the main one. */
    fun mainCandidates(): List<String> =
        ownFiles().filter { isStone(it.name) }.map { it.toRelativeString(dir) }.sorted().toList()

    fun setMain(rel: String) {
        val lines = configLines()
        val line = "main = $rel"
        val at = lines.indexOfFirst { MAIN_LINE.matches(it) }
        val updated = if (at < 0) lines + line else lines.toMutableList().also { it[at] = line }
        config.writeText(updated.joinToString("\n", postfix = "\n"))
    }

    fun fileCount(): Int = ownFiles().count()

    fun lastModified(): Long = ownFiles().maxOfOrNull { it.lastModified() } ?: dir.lastModified()

    private fun configLines() = if (config.isFile) config.readLines() else emptyList()

    /** The project's files, without installed packages and hidden files. */
    private fun ownFiles(): Sequence<File> =
        dir.walkTopDown()
            .onEnter { it == dir || !(it.name.startsWith(".") || (it.parentFile == dir && it.name == PACKAGES)) }
            .filter { it.isFile && !it.name.startsWith(".") }

    companion object {
        const val CONFIG = "project.cfg"
        const val PACKAGES = "packages"
        const val DEFAULT_MAIN = "main.ss"
        private val MAIN_LINE = Regex("\\s*main\\s*=\\s*(.*?)\\s*")
        private val STONE = setOf("ss", "txt", "stone")

        fun isStone(name: String) = name.substringAfterLast('.', "").lowercase() in STONE

        fun isLua(name: String) = name.endsWith(".lua", ignoreCase = true)
    }
}
