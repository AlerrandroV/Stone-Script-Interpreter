package io.github.alerrandrov.mindstone

import android.os.Handler
import android.os.Looper
import kotlin.concurrent.thread

/**
 * The change of versions in progress. Like [Builds], it belongs to the
 * process: turning the phone or touching twice does not do it again. For
 * the main thread only.
 */
object VersionWork {
    /** How it ended; [problem] is null if all went well. [saved]: it was to save a version. */
    class Outcome(val project: String, val saved: Boolean, val problem: String?)

    private val main = Handler(Looper.getMainLooper())
    private var outcome: Outcome? = null

    var running = false
        private set

    /** The screen in front, told when the work ends. */
    var onChange: (() -> Unit)? = null

    /** Does nothing while other work is running. */
    fun start(project: Project, saves: Boolean = false, work: () -> Unit) {
        if (running) return
        running = true
        outcome = null
        thread(name = "mindstone-versions") {
            val problem = try {
                work()
                null
            } catch (e: Exception) {
                e.message ?: e.toString()
            }
            main.post {
                running = false
                outcome = Outcome(project.name, saves, problem)
                onChange?.invoke()
            }
        }
    }

    /** How the last work ended, told once. Without [saves], the end of a save is left for the screen that asked for it. */
    fun takeOutcome(project: Project, saves: Boolean = true): Outcome? =
        outcome?.takeIf { it.project == project.name && (saves || !it.saved) }?.also { outcome = null }
}
