package io.github.alerrandrov.mindstone

import java.text.Normalizer

/** What projects and files may be called. */
object Names {
    private const val MAX = 60
    private val PROJECT = Regex("[\\p{L}\\p{M}\\p{N}_-]([\\p{L}\\p{M}\\p{N} _-]*[\\p{L}\\p{M}\\p{N}_-])?")
    // Files become import names, which take only these characters.
    private val FILE = Regex("[A-Za-z0-9_-][A-Za-z0-9_.-]*")

    fun isValidProject(name: String) = name.length <= MAX && PROJECT.matches(name)

    fun isValidFile(name: String) = name.length <= MAX && FILE.matches(name)

    /** Turns any text into a valid project name. */
    fun sanitizeProject(raw: String): String =
        raw.replace(Regex("[^\\p{L}\\p{M}\\p{N}_-]+"), " ").trim().take(MAX).trim().ifEmpty { "Projeto" }

    /** Turns any file name into a valid one, keeping its extension. */
    fun sanitizeFile(raw: String): String {
        val plain = Normalizer.normalize(raw, Normalizer.Form.NFD).replace(Regex("\\p{M}+"), "")
        val clean = plain.replace(Regex("[^A-Za-z0-9_.-]+"), "_")
        val dot = clean.lastIndexOf('.')
        val ext = if (dot < 0) "" else clean.substring(dot + 1).trim('_', '.').take(10)
        val base = (if (dot < 0) clean else clean.substring(0, dot)).trim('_', '.').ifEmpty { "arquivo" }
        val suffix = if (ext.isEmpty()) "" else ".$ext"
        return base.take(MAX - suffix.length) + suffix
    }
}

/** A problem to show to the user, already in their language. */
class ProjectException(message: String) : Exception(message)
