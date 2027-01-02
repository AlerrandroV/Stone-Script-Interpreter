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
        return load(this, file, storage, intent.getStringArrayListExtra(EXTRA_ARGS).orEmpty(), intent.getStringExtra(EXTRA_FOLDER)?.let(::File))
    }

    override fun ended(handle: Long) {
        val load = parseDiagnostics(NativeEngine.loadErrors(handle)).joinToString("\n") { "linha ${it.line}: ${it.message}" }
        val heard = sound?.run { soundReport(rate, ahead, total, breaks, fast) }.orEmpty()
        runName?.let { ConsoleSession.gameEnded(it, load, NativeEngine.errors(handle), heard) }
    }

    companion object {
        private const val EXTRA_PATH = "path"

        private const val EXTRA_ARGS = "args"
        private const val EXTRA_FOLDER = "folder"

        /** [args] is the script's `sys.args`; [folder] is where `file` works, null for the script's own. */
        fun runFile(context: Context, file: File, args: List<String> = emptyList(), folder: File? = null) {
            context.startActivity(
                Intent(context, GameActivity::class.java)
                    .putExtra(EXTRA_PATH, file.absolutePath)
                    .putStringArrayListExtra(EXTRA_ARGS, ArrayList(args))
                    .putExtra(EXTRA_FOLDER, folder?.absolutePath),
            )
        }

        /** Loads a script; [storage] has the saves of the ones that are not in a project. Returns the engine's handle. */
        fun load(context: Context, file: File, storage: String, args: List<String>, folder: File?, text: TextScreen? = null): Long {
            val projects = ProjectStore.open(context)
            val packages = projects.globalPackages.path
            val words = args.toTypedArray()
            // In a project, imports and saves are the project's; elsewhere, imports come from the file's folder.
            val project = projects.projectOf(file)
                ?: return NativeEngine.create(file.path, file.absoluteFile.parent ?: "/", storage, null, packages, words, folder?.path, text)
            val dir = project.dir.path
            // The same spelling of the path as the folder's, which names the saves.
            val script = project.file(project.relative(file)!!).path
            return NativeEngine.create(script, dir, project.saves.path, dir, packages, words, folder?.path, text)
        }
    }
}
