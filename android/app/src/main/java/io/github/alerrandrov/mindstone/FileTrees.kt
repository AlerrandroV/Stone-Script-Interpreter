package io.github.alerrandrov.mindstone

import java.io.File

// File trees that may hold links: the terminal has `ln -s`. A link is never
// followed, so a project cannot reach into another one or into itself.

/** Whether this is a symbolic link (java.nio.file needs Android 8). */
internal fun File.isLink(): Boolean {
    val here = File(absoluteFile.parentFile!!.canonicalFile, name)
    return here.canonicalFile != here.absoluteFile
}

/** The files and folders inside [dir], parents first, without links. */
internal fun contentsOf(dir: File, enter: (File) -> Boolean = { true }): Sequence<File> = sequence {
    for (f in dir.listFiles().orEmpty().sortedBy { it.name }) {
        if (f.isLink()) continue
        yield(f)
        if (f.isDirectory && enter(f)) yieldAll(contentsOf(f, enter))
    }
}

/** Deletes a file or folder; of a link, only the link. */
internal fun deleteTree(f: File): Boolean {
    if (f.isDirectory && !f.isLink()) f.listFiles().orEmpty().forEach { deleteTree(it) }
    return f.delete() || !(f.exists() || f.isLink())
}

/** Copies what is inside [from] into the folder [to]. */
internal fun copyContents(from: File, to: File) {
    for (f in contentsOf(from)) {
        val target = File(to, f.toRelativeString(from))
        if (f.isDirectory) target.mkdirs() else f.copyTo(target, overwrite = true)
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
