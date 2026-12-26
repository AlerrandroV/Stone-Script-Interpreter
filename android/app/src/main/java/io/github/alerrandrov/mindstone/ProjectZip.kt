package io.github.alerrandrov.mindstone

import java.io.File
import java.io.IOException
import java.io.InputStream
import java.io.OutputStream
import java.nio.charset.Charset
import java.util.zip.ZipEntry
import java.util.zip.ZipFile
import java.util.zip.ZipOutputStream

/** Projects as .zip files: one folder with the project's name, and everything in it. */
object ProjectZip {
    const val MAX_FILES = 5_000
    const val MAX_HISTORY_FILES = 50_000
    const val MAX_BYTES = 200L * 1024 * 1024

    /** [history]: also the project's versions, which name who made them. */
    fun export(project: Project, out: OutputStream, history: Boolean = true) = ProjectStore.alone {
        val git = File(project.dir, Versions.GIT)
        ZipOutputStream(out.buffered()).use { zip ->
            zip.putNextEntry(ZipEntry("${project.name}/"))
            zip.closeEntry()
            for (f in contentsOf(project.dir) { it != git || history }) {
                if (f == git && !history) continue
                val path = project.name + "/" + f.toRelativeString(project.dir)
                zip.putNextEntry(ZipEntry(if (f.isDirectory) "$path/" else path).apply { time = f.lastModified() })
                if (f.isFile) f.inputStream().use { it.copyTo(zip) }
                zip.closeEntry()
            }
        }
    }

    /**
     * Makes a new project from a zip, which may come from anywhere: paths
     * that leave the folder and huge contents are refused. The project shows
     * up only when complete.
     */
    fun import(store: ProjectStore, input: InputStream, fileName: String): Project {
        val tmp = File(store.files, TMP)
        deleteTree(tmp)
        try {
            val content = File(tmp, "content").apply { mkdirs() }
            val archive = File(tmp, "archive.zip")
            archive.outputStream().use { copyLimited(input, it, MAX_BYTES) }
            extractAnyNames(archive, content)
            val top = content.listFiles().orEmpty()
            if (top.isEmpty()) throw ProjectException("O zip está vazio")
            // One folder at the top is the project; loose files are, too.
            val only = top.singleOrNull()?.takeIf { it.isDirectory }
            val name = only?.name ?: fileName.removeSuffix(".zip").removeSuffix(".ZIP")
            return store.adopt(only ?: content, Names.sanitizeProject(name)).also { deleteTree(it.saves) }
        } catch (e: IOException) {
            throw ProjectException("Não foi possível ler o zip: ${e.message}")
        } catch (e: IllegalArgumentException) {
            throw ProjectException("Não foi possível ler o zip: ${e.message}")
        } finally {
            deleteTree(tmp)
        }
    }

    /**
     * Names are in UTF-8, or in the old code page of the PC that made the
     * zip: Windows writes accents that way and does not say so.
     */
    private fun extractAnyNames(archive: File, content: File) {
        try {
            return extract(archive, content, Charsets.UTF_8)
        } catch (e: IOException) {
            // Tried again below; a broken zip fails there too.
        } catch (e: IllegalArgumentException) {
        }
        deleteTree(content)
        content.mkdirs()
        val windows = if (Charset.isSupported("IBM850")) Charset.forName("IBM850") else Charsets.ISO_8859_1
        extract(archive, content, windows)
    }

    private fun extract(archive: File, content: File, names: Charset) = ZipFile(archive, names).use { zip ->
        var files = 0
        var historyFiles = 0
        var bytes = 0L
        for (entry in zip.entries()) {
            // PROJECT/.git, or .git if the zip has no folder for the project.
            if (Versions.GIT in entry.name.split('/').take(2)) {
                if (++historyFiles > MAX_HISTORY_FILES) throw ProjectException("O histórico no zip tem mais de $MAX_HISTORY_FILES arquivos")
            } else if (++files > MAX_FILES) {
                throw ProjectException("O zip tem mais de $MAX_FILES arquivos")
            }
            if ('\uFFFD' in entry.name) throw IOException("nome de arquivo ilegível")
            val path = safePath(entry.name) ?: continue
            val target = File(content, path)
            if (entry.isDirectory) {
                if (!target.isDirectory && !target.mkdirs()) throw IOException("caminho repetido: $path")
                continue
            }
            val parent = target.parentFile!!
            if (target.exists() || !(parent.isDirectory || parent.mkdirs())) throw IOException("caminho repetido: $path")
            target.outputStream().use { out ->
                bytes += copyLimited(zip.getInputStream(entry), out, MAX_BYTES - bytes)
            }
        }
    }

    /** The entry's path, or null for what a Mac adds to its zips. */
    private fun safePath(name: String): String? {
        val parts = name.trimEnd('/').split('/')
        if (name.startsWith("/") || '\\' in name || ':' in name || parts.any { it == ".." || it.isEmpty() }) {
            throw ProjectException("O zip tem um caminho que não é permitido: $name")
        }
        if (parts.first() == "__MACOSX" || parts.last() == ".DS_Store") return null
        return parts.filter { it != "." }.joinToString("/")
    }

    /** Counts what really comes out: the sizes written in a zip may lie. */
    private fun copyLimited(input: InputStream, out: OutputStream, limit: Long): Long {
        val buffer = ByteArray(64 * 1024)
        var total = 0L
        while (true) {
            val n = input.read(buffer)
            if (n < 0) return total
            total += n
            if (total > limit) throw ProjectException("O zip passa de ${MAX_BYTES / 1024 / 1024} MB")
            out.write(buffer, 0, n)
        }
    }

    internal const val TMP = "tmp-import"
}
