package io.github.alerrandrov.mindstone

import android.content.Context
import android.os.Handler
import android.os.Looper
import kotlin.concurrent.thread

/**
 * The build in progress and how the last ones ended. They belong to the
 * process, not to a screen: a build goes on when the user turns the phone,
 * changes the theme or leaves. For the main thread only.
 */
object Builds {
    private val main = Handler(Looper.getMainLooper())
    private val outcomes = HashMap<Pair<String, BuildTarget>, BuildOutcome>()

    var running = false
        private set

    /** The screen in front, told when a build ends. */
    var onChange: (() -> Unit)? = null

    fun outcome(project: String, target: BuildTarget): BuildOutcome? = outcomes[project to target]

    fun start(context: Context, project: Project, target: BuildTarget, newKey: Boolean = false) {
        if (running) return
        running = true
        outcomes.remove(project.name to target)
        val app = context.applicationContext
        thread(name = "mindstone-build") {
            val outcome = try {
                GameBuilder(app, ProjectStore.open(app)).build(project, target, newKey)
            } catch (e: Exception) {
                BuildOutcome.Failed(app.getString(R.string.build_failed, e.message.orEmpty()))
            } catch (e: OutOfMemoryError) {
                BuildOutcome.Failed(app.getString(R.string.build_no_memory))
            }
            main.post {
                running = false
                if (project.dir.isDirectory) outcomes[project.name to target] = outcome
                onChange?.invoke()
            }
        }
    }

    /** The project was renamed or deleted. */
    fun forget(project: String) {
        for (target in BuildTarget.entries) outcomes.remove(project to target)
    }
}
