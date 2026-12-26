package io.github.alerrandrov.mindstone

import android.os.Handler
import android.os.Looper
import android.os.SystemClock
import kotlin.concurrent.thread

/**
 * The change of versions in progress. Like [Builds], it belongs to the
 * process: turning the phone or touching twice does not do it again. For
 * the main thread only.
 */
object VersionWork {
    /** What is being done over the network. */
    enum class Online { SEND, RECEIVE, DOWNLOAD }

    /** What a work over the network did. */
    sealed interface Done {
        data object Sent : Done
        data class Received(val news: Boolean) : Done

        /** The person has to choose for these; nothing changed. */
        class Choices(val files: List<GitConflict>) : Done
        class Downloaded(val project: Project) : Done
    }

    /**
     * How it ended; [problem] is null if all went well, or if the person
     * stopped it: then there is no [done] either. [project] is null for a
     * download. [saved]: it was to save a version.
     */
    class Outcome(val project: String?, val saved: Boolean, val problem: String?, val done: Done?)

    private val main = Handler(Looper.getMainLooper())
    private var outcome: Outcome? = null
    private var progress: GitProgress? = null

    var running = false
        private set

    /** Null when the work is not over the network. */
    var online: Online? = null
        private set

    /** How much is done, from 0 to 100; null while unknown. */
    var percent: Int? = null
        private set

    /** The screen in front, told when the work ends. */
    var onChange: (() -> Unit)? = null

    /** The same, told while the work goes over the network. */
    var onProgress: (() -> Unit)? = null

    /** Does nothing while other work is running. */
    fun start(project: Project, saves: Boolean = false, work: () -> Unit) = begin(project, saves, null) { work(); null }

    /** The same, for work that takes long and can be stopped with [cancel]. */
    fun startOnline(project: Project?, what: Online, work: (GitProgress) -> Done) {
        var last = 0L
        val progress = GitProgress { done, total ->
            // Told at each piece that arrives: the screen does not need as many.
            val now = SystemClock.uptimeMillis()
            if (now - last >= 200) {
                last = now
                main.post {
                    percent = if (total > 0) (done * 100 / total).toInt().coerceIn(0, 100) else null
                    onProgress?.invoke()
                }
            }
        }
        begin(project, false, what, progress) { work(progress) }
    }

    private fun begin(project: Project?, saves: Boolean, what: Online?, progress: GitProgress? = null, work: () -> Done?) {
        if (running) return
        running = true
        online = what
        percent = null
        this.progress = progress
        outcome = null
        thread(name = "mindstone-versions") {
            var done: Done? = null
            val problem = try {
                done = work()
                null
            } catch (e: Exception) {
                if (progress?.cancelled == true) null else e.message ?: e.toString()
            }
            main.post {
                running = false
                online = null
                this.progress = null
                outcome = Outcome(project?.name, saves, problem, done)
                onChange?.invoke()
            }
        }
    }

    fun cancel() {
        val now = progress ?: return
        // Closing a connection is work for the network, which Android keeps out of the main thread.
        thread(name = "mindstone-cancel") { now.cancel() }
    }

    /** How the last work ended, told once. Without [saves], the end of a save is left for the screen that asked for it. */
    fun takeOutcome(project: Project?, saves: Boolean = true): Outcome? =
        outcome?.takeIf { it.project == project?.name && (saves || !it.saved) }?.also { outcome = null }
}
