package io.github.alerrandrov.mindstone

import java.io.File

/**
 * Versions before projects kept loose scripts in files/scripts and named
 * what they stored by the script's full path, in files/storage. The scripts
 * become one project, so their imports still work, and their saves follow.
 * Nothing is deleted or overwritten, and running again finishes what an
 * earlier run did not.
 */
object LegacyMigration {
    const val PROJECT = "Meus scripts"

    fun run(files: File, packageName: String) {
        val store = ProjectStore(files)
        val scripts = File(files, "scripts")
        val hasScripts = contentsOf(scripts).any { it.isFile }
        val project = if (hasScripts) store.adopt(scripts, PROJECT) else store.get(PROJECT)
        if (project != null) moveSaves(File(files, "storage"), project, packageName)
    }

    private fun moveSaves(storage: File, project: Project, packageName: String) {
        // The app's folder is /data/user/N/PACKAGE, also called /data/data/PACKAGE.
        val old = Regex("_data_(data|user_\\d+)_" + Regex.escape(packageName) + "_files_scripts_(.+)")
        for (f in storage.listFiles().orEmpty()) {
            val name = old.matchEntire(f.name)?.groupValues?.get(2) ?: continue
            val target = File(project.saves, name)
            if (target.exists()) continue
            project.saves.mkdirs()
            f.renameTo(target)
        }
    }
}
