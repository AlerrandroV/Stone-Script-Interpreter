package io.github.alerrandrov.mindstone

import android.content.Context
import android.content.Intent
import java.io.File

/** Runs a script of a project, or any script file from the terminal or the console. */
class GameActivity : GameScreen() {
    private var runName: String? = null  // reported to the console when the game ends

    override fun open(storage: String): Long {
        val file = File(intent.getStringExtra(EXTRA_PATH) ?: return 0)
        runName = file.name
        val projects = ProjectStore.open(this)
        val packages = projects.globalPackages.path
        // In a project, imports and saves are the project's; elsewhere, imports come from the file's folder.
        val project = projects.projectOf(file)
            ?: return NativeEngine.create(file.path, file.absoluteFile.parent ?: "/", storage, null, packages)
        val dir = project.dir.path
        // The same spelling of the path as the folder's, which names the saves.
        val script = project.file(project.relative(file)!!).path
        return NativeEngine.create(script, dir, project.saves.path, dir, packages)
    }

    override fun ended(handle: Long) {
        val load = parseDiagnostics(NativeEngine.loadErrors(handle)).joinToString("\n") { "linha ${it.line}: ${it.message}" }
        val heard = sound?.run { soundReport(rate, ahead, total, breaks, fast) }.orEmpty()
        runName?.let { ConsoleSession.gameEnded(it, load, NativeEngine.errors(handle), heard) }
    }

    companion object {
        private const val EXTRA_PATH = "path"

        fun runFile(context: Context, file: File) {
            context.startActivity(Intent(context, GameActivity::class.java).putExtra(EXTRA_PATH, file.absolutePath))
        }
    }
}
