package io.github.alerrandrov.mindstone

import android.content.Context
import java.io.File

/** A script that runs without a screen, for the terminal: once, or until the answers of `http` have come. */
class TextProgram(private val context: Context, private val script: File, private val args: List<String>, private val folder: File?) {
    @Volatile private var stopped = false

    fun stop() {
        stopped = true
    }

    /** Slow. Returns what it printed and its errors, for the terminal. */
    fun run(): String {
        val handle = GameActivity.load(context, script, File(context.filesDir, "storage").path, args, folder, text = true)
        val network = GameNetwork(handle)
        val out = StringBuilder()
        try {
            val wrong = parseDiagnostics(NativeEngine.loadErrors(handle))
            if (wrong.isNotEmpty()) return wrong.joinToString("") { Transcript.red("${script.name}:${it.line}:${it.col}: ${it.message}") + "\n" }
            while (!stopped) {
                NativeEngine.step(handle)
                network.update()
                out.append(NativeEngine.takeText(handle))
                if (NativeEngine.quitRequested(handle) || NativeEngine.httpIdle(handle)) break
                Thread.sleep(1000L / NativeEngine.configInt(handle, NativeEngine.CFG_FPS).coerceIn(1, 240))
            }
            NativeEngine.errors(handle).trimEnd().let { if (it.isNotEmpty()) out.append(Transcript.red(it) + "\n") }
        } finally {
            network.close()
            NativeEngine.destroy(handle)
        }
        return out.toString()
    }
}
