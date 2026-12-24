package io.github.alerrandrov.mindstone

import android.content.Context
import androidx.annotation.VisibleForTesting
import java.io.File
import java.io.FileNotFoundException
import java.io.IOException

enum class BuildTarget(val extension: String) { APK("apk"), WEB("html") }

/** [file] is relative to the project; [line] is 0 when not known. A warning does not stop the build. */
data class BuildProblem(val file: String, val line: Int, val col: Int, val message: String, val warning: Boolean)

sealed interface BuildOutcome {
    /** [newKey]: this build made the signing key, which has no copy anywhere yet. */
    class Done(val file: File, val warnings: List<BuildProblem>, val newKey: Boolean) : BuildOutcome
    class Failed(val message: String, val problems: List<BuildProblem> = emptyList()) : BuildOutcome

    /** The game was made before with a key that is not here (see [GameBuilder.build]). Nothing was done. */
    data object MissingKey : BuildOutcome
}

/**
 * `mindstone build` inside the app. The app itself, as Android keeps it
 * installed, is the runtime of the games, so nothing is downloaded. Results
 * stay in files/builds, outside the project, one of each kind.
 */
class GameBuilder(context: Context, private val store: ProjectStore) {
    private val app = context.applicationContext

    /**
     * Slow: call it off the main thread. One build at a time, wherever they
     * come from. A project that comes from another phone needs the key of
     * its game: with another one ([newKey]), nobody could update it.
     */
    fun build(project: Project, target: BuildTarget, newKey: Boolean = false): BuildOutcome = synchronized(LOCK) {
        try {
            val info = project.gameInfo()
            val published = target == BuildTarget.APK && info.packageName != null && info.versionCode > 0
            if (published && !newKey && !File(store.files, KEY).isFile) BuildOutcome.MissingKey else make(project, target)
        } catch (e: ProjectException) {
            BuildOutcome.Failed(e.message.orEmpty())
        } catch (e: IOException) {
            BuildOutcome.Failed("Não foi possível gerar o jogo: ${e.message}")
        }
    }

    /** The last result of this kind, if there is one. */
    fun last(project: Project, target: BuildTarget): File? = results(project, target).maxByOrNull { it.lastModified() }

    private fun results(project: Project, target: BuildTarget): List<File> =
        store.builds(project).listFiles().orEmpty().filter { it.isFile && it.extension == target.extension }

    private fun make(project: Project, target: BuildTarget): BuildOutcome {
        val main = project.main() ?: return BuildOutcome.Failed("Escolha antes o arquivo principal do projeto")
        val info = project.gameInfo()
        val code = info.versionCode + 1
        if (target == BuildTarget.APK && code > Project.MAX_VERSION_CODE) {
            return BuildOutcome.Failed("O projeto chegou ao limite de versões do Android")
        }
        val packageName = store.packageFor(project) { GameInstaller.installedCode(app, it) > 0 }
        val key = File(store.files, KEY)
        val hadKey = key.isFile
        val folder = store.builds(project)
        // Made aside: whatever fails, the last result stays whole.
        val aside = File(folder, ".novo")
        deleteTree(aside)
        if (!aside.mkdirs()) throw IOException("a pasta de resultados não pôde ser criada")
        try {
            val title = if (target == BuildTarget.APK) "${info.name}-${info.version}" else info.name
            val made = File(aside, Names.sanitizeFile("$title.${target.extension}"))
            val r = NativeEngine.build(
                script = project.file(main).path, root = project.dir.path, runtime = runtime(target, aside).path,
                output = made.path, name = info.name, packageName = packageName, versionCode = code,
                versionName = info.version, icon = info.icon.takeIf { target == BuildTarget.APK }?.let { project.file(it).path },
                key = key.path, globalPackages = store.globalPackages.path,
            )
            val problems = r[2].lineSequence().filter { it.isNotEmpty() }.map { line ->
                val (file, at, col, warning, message) = line.split('\t', limit = 5)
                BuildProblem(file, at.toInt(), col.toInt(), message, warning == "1")
            }.toList()
            if (r[0] != "0") {
                val errors = problems.filter { !it.warning }
                val why = if (errors.isEmpty()) r[1].trim().lines().last().removePrefix("mindstone build: ")
                else "O jogo tem erros; corrija-os para gerar"
                return BuildOutcome.Failed(why, errors)
            }
            // The identity first: a game out there with a package nobody noted could not be updated.
            if (target == BuildTarget.APK) {
                project.saveGameInfo(project.gameInfo().copy(versionCode = code, packageName = packageName))
                store.packageWasUsed(packageName)
            }
            val final = File(folder, made.name)
            moveFile(made, final)
            results(project, target).filter { it != final }.forEach { it.delete() }
            return BuildOutcome.Done(final, problems, newKey = !hadKey && key.isFile && target == BuildTarget.APK)
        } finally {
            deleteTree(aside)
        }
    }

    private fun runtime(target: BuildTarget, aside: File): File {
        if (target == BuildTarget.APK) return File(app.applicationInfo.sourceDir)
        val page = File(aside, "base")
        try {
            app.assets.open(webRuntime).use { input -> page.outputStream().use { input.copyTo(it) } }
        } catch (e: FileNotFoundException) {
            throw ProjectException("Este mindstone foi feito sem a base das páginas web")
        }
        return page
    }

    companion object {
        /** The signing key of all the games made here, in PEM, as on a PC. */
        const val KEY = "keys/android-key.pem"

        /** In the app's assets, unless it was built without it. Tests change it. */
        @VisibleForTesting
        internal var webRuntime = "mindstone-web.html"
        private val LOCK = Any()

        fun canMakePages(context: Context) = webRuntime in context.assets.list("").orEmpty()
    }
}
