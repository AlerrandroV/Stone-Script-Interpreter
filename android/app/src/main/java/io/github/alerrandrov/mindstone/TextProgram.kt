package io.github.alerrandrov.mindstone

import android.content.Context
import android.os.SystemClock
import java.io.File
import java.util.concurrent.BlockingQueue

/**
 * A script that runs without a screen, for the terminal: once, or until the
 * answers of `http` have come. What it prints goes to [show], from the
 * thread of [run].
 */
class TextProgram(
    private val context: Context,
    private val script: File,
    private val args: List<String>,
    private val folder: File?,
    private val typed: BlockingQueue<Typed>,
    private val show: (String) -> Unit,
) : TextScreen {
    /** A line for the script, now or when it asks; null if no more will come. */
    class Typed(val line: String?)

    @Volatile private var stopped = false
    private var ended = false
    private val waiting = StringBuilder()  // printed and not shown yet
    private var shownAt = 0L

    fun stop() {
        stopped = true
        typed.add(Typed(null))  // wakes up [ask]
    }

    /** Many lines at once are shown together, or the screen would fall behind. */
    override fun print(text: String) {
        waiting.append(text)
        if (SystemClock.uptimeMillis() - shownAt > 100) flush()
    }

    override fun ask(question: String): String? {
        waiting.append(question)
        flush()
        if (stopped || ended) return null
        val line = typed.take().line
        if (line == null) ended = true
        return if (stopped) null else line
    }

    private fun flush() {
        if (waiting.isNotEmpty() && !stopped) show(waiting.toString())
        waiting.setLength(0)
        shownAt = SystemClock.uptimeMillis()
    }

    /** Slow. Returns its errors, for the terminal. */
    fun run(): String {
        val handle = GameActivity.load(context, script, File(context.filesDir, "storage").path, args, folder, this)
        val network = GameNetwork(handle)
        try {
            val wrong = parseDiagnostics(NativeEngine.loadErrors(handle))
            if (wrong.isNotEmpty()) return wrong.joinToString("") { Transcript.red("${script.name}:${it.line}:${it.col}: ${it.message}") + "\n" }
            while (!stopped) {
                NativeEngine.step(handle)
                network.update()
                flush()
                if (NativeEngine.quitRequested(handle) || NativeEngine.httpIdle(handle)) break
                Thread.sleep(1000L / NativeEngine.configInt(handle, NativeEngine.CFG_FPS).coerceIn(1, 240))
            }
            return NativeEngine.errors(handle).trimEnd().let { if (it.isEmpty()) "" else Transcript.red(it) + "\n" }
        } finally {
            network.close()
            NativeEngine.destroy(handle)
        }
    }
}
