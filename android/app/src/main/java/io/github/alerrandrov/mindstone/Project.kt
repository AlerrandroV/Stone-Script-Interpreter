package io.github.alerrandrov.mindstone

import java.io.File
import java.io.IOException
import java.io.InputStream
import java.nio.ByteBuffer
import java.nio.charset.CharacterCodingException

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
        val chosen = setting("main")
        if (chosen != null && runCatching { file(chosen).isFile }.getOrDefault(false)) return chosen
        if (File(dir, DEFAULT_MAIN).isFile) return DEFAULT_MAIN
        return dir.listFiles().orEmpty().filter { it.isFile && isStone(it.name) }.singleOrNull()?.name
    }

    /** Every script that could be the main one. */
    fun mainCandidates(): List<String> =
        ownFiles().filter { isStone(it.name) }.map { it.toRelativeString(dir) }.sorted().toList()

    fun setMain(rel: String) = configure("main" to rel)

    fun gameInfo() = GameInfo(
        name = setting("name")?.takeIf { it.isNotEmpty() } ?: name,
        version = setting("version")?.takeIf { Names.isValidVersion(it) } ?: "1.0",
        versionCode = versionCodeIn(configLines()),
        packageName = packageIn(configLines()),
        icon = setting("icon")?.takeIf { it.isNotEmpty() && runCatching { file(it).isFile }.getOrDefault(false) },
    )

    fun saveGameInfo(info: GameInfo) {
        if (info.name.isBlank() || info.name.length > 60 || info.name.any { it.isISOControl() }) {
            throw ProjectException("O nome do jogo precisa ter de 1 a 60 caracteres")
        }
        if (!Names.isValidVersion(info.version)) {
            throw ProjectException("Na versão, use letras sem acento, números, ponto, - e _ (até 20), como 1.0")
        }
        configure(
            // A name that was not chosen follows the project's.
            "name" to info.name.trim().takeIf { it != name },
            "version" to info.version,
            "version_code" to info.versionCode.takeIf { it > 0 }?.toString(),
            "package" to info.packageName,
            "icon" to info.icon,
        )
    }

    /** What makes the game the same app for Android; a copy of the project is another game. */
    internal fun forgetIdentity() = configure("package" to null, "version_code" to null, *saveNames().keys.map { SAVE + it to null }.toTypedArray())

    /**
     * project.cfg as [text], from another version, but still of this game:
     * Android must take it as the next version of the same app. Null is no file.
     */
    internal fun withIdentity(text: String?): String? {
        if (!config.isFile) return text
        val now = gameInfo()
        return identified(text, now.packageName, now.versionCode)
    }

    internal fun replaceConfig(text: String?) {
        if (text != null) put(config, text)
        else if (config.exists() && !config.delete()) throw ProjectException("Não foi possível apagar ${config.name}")
    }

    private fun setting(key: String): String? = settingIn(configLines(), key)

    /** Changes lines of project.cfg, or removes them (null); the others stay as they are. */
    private fun configure(vararg settings: Pair<String, String?>) {
        val before = configLines()
        val lines = changed(before, *settings)
        if (lines != before) put(config, lines.joinToString("\n", postfix = "\n"))
    }

    fun fileCount(): Int = ownFiles().count()

    fun lastModified(): Long = ownFiles().maxOfOrNull { it.lastModified() } ?: dir.lastModified()

    /** What the editor makes of a file. */
    enum class Kind { STONE, LUA, TEXT, OTHER }

    /** OTHER is what the editor does not open: over 1 MB, or not text in UTF-8. */
    fun kind(rel: String): Kind {
        val f = file(rel)
        if (f.length() > MAX_TEXT || !isUtf8(f)) return Kind.OTHER
        return if (isLua(f.name)) Kind.LUA else if (isStone(f.name)) Kind.STONE else Kind.TEXT
    }

    data class Node(val rel: String, val name: String, val isDir: Boolean, val children: List<Node>)

    /** The files and folders, folders first; hidden files are left out. */
    fun tree(): List<Node> = nodes(dir, "")

    private fun nodes(folder: File, prefix: String): List<Node> =
        folder.listFiles().orEmpty().filter { !it.name.startsWith(".") && !it.isLink() }
            .sortedWith(compareBy({ !it.isDirectory }, { it.name.lowercase() }, { it.name }))
            .map { f ->
                val rel = prefix + f.name
                Node(rel, f.name, f.isDirectory, if (f.isDirectory) nodes(f, "$rel/") else emptyList())
            }

    /** Installed packages: reinstalling them would undo any change. */
    fun isReadOnly(rel: String) = rel == PACKAGES || rel.startsWith("$PACKAGES/")

    fun read(rel: String): String = file(rel).readText()

    /** Replaces a file's text through a temporary file, so a failure never leaves half of it. */
    fun write(rel: String, text: String) {
        checkWritable(rel)
        val target = file(rel)
        if (!target.isFile) throw ProjectException("O arquivo \"$rel\" não existe mais")
        put(target, text)
    }

    fun createFile(rel: String, text: String): String {
        val f = newPlace(rel)
        put(f, text)
        return rel
    }

    fun createFolder(rel: String): String {
        if (!newPlace(rel).mkdir()) throw ProjectException("Não foi possível criar a pasta \"$rel\"")
        return rel
    }

    /** Changes the name of a file or folder; returns its new path. */
    fun rename(rel: String, newName: String): String {
        if (newName == rel.substringAfterLast('/')) return rel
        checkName(newName)
        return relocate(rel, join(parentOf(rel), newName))
    }

    /** Moves a file or folder into [targetDir] ("" is the project's folder); returns its new path. */
    fun move(rel: String, targetDir: String): String {
        if (targetDir == rel || targetDir.startsWith("$rel/")) {
            throw ProjectException("Uma pasta não pode ir para dentro dela mesma")
        }
        val to = join(targetDir, rel.substringAfterLast('/'))
        return if (to == rel) rel else relocate(rel, to)
    }

    /** [name], or name_2.ext, name_3.ext… if the folder has it already. */
    fun freeName(folder: String, name: String): String {
        val dot = name.lastIndexOf('.')
        val base = if (dot > 0) name.substring(0, dot) else name
        val ext = if (dot > 0) name.substring(dot) else ""
        var free = name
        var n = 2
        while (sibling(folder, free) != null) free = "${base}_${n++}$ext"
        return free
    }

    /** Copies what another app gave into [folder]; returns the new file's path. */
    fun importFile(folder: String, name: String, input: InputStream): String {
        val rel = join(folder, freeName(folder, Names.sanitizeFile(name)))
        put(newPlace(rel)) { tmp -> tmp.outputStream().use { input.copyTo(it) } }
        return rel
    }

    /** The folders where files can go, besides the project's own (""). */
    fun folders(): List<String> {
        fun of(nodes: List<Node>): List<String> =
            nodes.filter { it.isDir && !isReadOnly(it.rel) }.flatMap { listOf(it.rel) + of(it.children) }
        return of(tree())
    }

    /** Copies a file beside it, as name_2.ext; returns the copy's path. */
    fun duplicate(rel: String): String {
        checkWritable(rel)
        val to = join(parentOf(rel), freeName(parentOf(rel), rel.substringAfterLast('/')))
        val target = newPlace(to)
        failing("Não foi possível duplicar \"$rel\"") { file(rel).copyTo(target) }
        return to
    }

    fun delete(rel: String) {
        checkWritable(rel)
        if (rel.isEmpty()) throw ProjectException("A pasta do projeto não pode ser apagada aqui")
        val f = file(rel)
        val scripts = filesUnder(rel)
        if (!deleteTree(f)) throw ProjectException("Não foi possível apagar \"$rel\"")
        scripts.forEach { saveOf(it).delete() }
        configure(*scripts.map { SAVE + it to null }.toTypedArray())
    }

    private fun relocate(from: String, to: String): String {
        checkWritable(from)
        val target = newPlace(to, replacing = from)
        val wasMain = main()
        val icon = gameInfo().icon
        val scripts = filesUnder(from)
        val names = saveNames()
        moveFile(file(from), target)
        for (old in scripts) {
            val save = saveOf(old)
            if (save.isFile) save.renameTo(saveOf(to + old.removePrefix(from)))
        }
        if (wasMain != null && wasMain in scripts) setMain(to + wasMain.removePrefix(from))
        if (icon != null && icon in scripts) configure("icon" to to + icon.removePrefix(from))
        val notes = mutableListOf<Pair<String, String?>>()
        for (old in scripts.filter { isStone(it) }) {
            val now = to + old.removePrefix(from)
            val name = names[old] ?: if (old in names.values) "$old~" else old
            notes += SAVE + old to null
            notes += SAVE + now to name.takeIf { it != now }
        }
        configure(*notes.toTypedArray())
        return to
    }

    /**
     * The storage names of scripts that were renamed: a game that is already
     * on someone's phone must find its data after the update. The build
     * takes them along (Interpreter::kSavesFile).
     */
    private fun saveNames(): Map<String, String> =
        configLines().filter { it.startsWith(SAVE) && " = " in it }
            .associate { it.removePrefix(SAVE).substringBefore(" = ") to it.substringAfter(" = ") }

    /** Checks that a file or folder can be made at [rel]; [replacing] is the item that is moving there. */
    private fun newPlace(rel: String, replacing: String? = null): File {
        val name = rel.substringAfterLast('/')
        val parent = parentOf(rel)
        val parts = rel.split('/')
        if (".." in parts) throw ProjectException("O caminho sai da pasta do projeto")
        if ("." in parts || "" in parts) throw ProjectException("Escreva só o nome, ou pasta/nome")
        if (replacing == null || replacing.substringAfterLast('/') != name) checkName(name)
        checkWritable(rel)
        if (!file(parent).isDirectory) throw ProjectException("A pasta \"$parent\" não existe")
        val there = sibling(parent, name)
        if (there != null && join(parent, there) != replacing) throw ProjectException("Já existe \"$there\" nessa pasta")
        return file(rel)
    }

    /** An item of the folder with this name, whatever the case. */
    private fun sibling(parent: String, name: String): String? =
        file(parent).list().orEmpty().find { it.equals(name, ignoreCase = true) }

    private fun filesUnder(rel: String): List<String> =
        file(rel).let { f -> if (f.isDirectory && !f.isLink()) contentsOf(f) else sequenceOf(f) }
            .filter { it.isFile }.map { it.toRelativeString(dir) }.toList()

    /** Where the engine keeps what a script stores: Storage::file_for, in C++. */
    private fun saveOf(rel: String): File {
        val name = rel.toByteArray().joinToString("") { b ->
            val c = b.toInt().toChar()
            if (c in 'a'..'z' || c in 'A'..'Z' || c in '0'..'9' || c == '-' || c == '.') c.toString() else "_"
        }
        return File(saves, "$name.txt")
    }

    private fun checkName(name: String) {
        if (!Names.isValidFile(name)) {
            throw ProjectException("Use letras sem acento, números, ponto, - e _ (até 60 caracteres)")
        }
    }

    private fun checkWritable(rel: String) {
        if (isReadOnly(rel)) throw ProjectException("Os pacotes instalados são só para leitura; use mindstone pkg no terminal")
    }

    private fun put(target: File, text: String) = put(target) { it.writeText(text) }

    private fun put(target: File, write: (File) -> Unit) = failing("Não foi possível salvar \"${target.name}\"") {
        val tmp = File(target.parentFile, ".${target.name}.tmp")
        try {
            write(tmp)
            if (!tmp.renameTo(target)) throw IOException("a pasta não aceitou o arquivo")
        } finally {
            tmp.delete()
        }
    }

    private fun <T> failing(message: String, work: () -> T): T = try {
        work()
    } catch (e: IOException) {
        throw ProjectException("$message: ${e.message}")
    }

    private fun parentOf(rel: String) = rel.substringBeforeLast('/', "")

    private fun join(folder: String, name: String) = if (folder.isEmpty()) name else "$folder/$name"

    private fun isUtf8(f: File): Boolean = try {
        val text = Charsets.UTF_8.newDecoder().decode(ByteBuffer.wrap(f.readBytes()))
        text.indexOf('\u0000') < 0
    } catch (e: CharacterCodingException) {
        false
    }

    private fun configLines() = if (config.isFile) config.readLines() else emptyList()

    /** The project's files, without installed packages and hidden files. */
    private fun ownFiles(): Sequence<File> =
        contentsOf(dir) { !it.name.startsWith(".") && it != File(dir, PACKAGES) }
            .filter { it.isFile && !it.name.startsWith(".") }

    companion object {
        const val CONFIG = "project.cfg"
        const val PACKAGES = "packages"
        const val DEFAULT_MAIN = "main.ss"
        private const val MAX_TEXT = 1_048_576L
        private const val SAVE = "save."
        const val MAX_VERSION_CODE = 2_100_000_000  // Android's limit
        private val STONE = setOf("ss", "txt", "stone")

        /**
         * project.cfg on the two sides of a history, both of the same game
         * for Android: the package of this phone, where it may be
         * installed, and a number that no version of it is past.
         */
        internal fun agreed(sides: GitSides): GitSides {
            val all = listOf(sides.before, sides.here, sides.there)
            val lines = all.map { it?.reader()?.readLines().orEmpty() }
            val name = packageIn(lines[1]) ?: packageIn(lines[2])
            val code = lines.maxOf { versionCodeIn(it) }
            val (before, here, there) = all.map { text -> text?.let { identified(it, name, code) } }
            // Deleted there, it still says which game this is.
            return GitSides(before, here, there ?: if (before != null && here != null) identified(null, name, code) else null)
        }

        private fun identified(text: String?, packageName: String?, versionCode: Int): String? {
            val before = text?.reader()?.readLines().orEmpty()
            val lines = changed(before, "package" to packageName, "version_code" to versionCode.takeIf { it > 0 }?.toString())
            return if (lines == before) text else lines.joinToString("\n", postfix = "\n")
        }

        private fun packageIn(lines: List<String>) = settingIn(lines, "package")?.takeIf { Names.isValidPackage(it) }

        private fun versionCodeIn(lines: List<String>) =
            settingIn(lines, "version_code")?.toIntOrNull()?.takeIf { it in 0..MAX_VERSION_CODE } ?: 0

        private fun settingIn(lines: List<String>, key: String): String? =
            lines.firstNotNullOfOrNull { settingLine(key).matchEntire(it)?.groupValues?.get(1) }

        private fun changed(before: List<String>, vararg settings: Pair<String, String?>): List<String> {
            val lines = before.toMutableList()
            for ((key, value) in settings) {
                val at = lines.indexOfFirst { settingLine(key).matches(it) }
                when {
                    value == null -> if (at >= 0) lines.removeAt(at)
                    at >= 0 -> lines[at] = "$key = $value"
                    else -> lines.add("$key = $value")
                }
            }
            return lines
        }

        private fun settingLine(key: String) = Regex("\\s*${Regex.escape(key)}\\s*=\\s*(.*?)\\s*")

        fun isStone(name: String) = name.substringAfterLast('.', "").lowercase() in STONE

        fun isLua(name: String) = name.endsWith(".lua", ignoreCase = true)
    }
}
