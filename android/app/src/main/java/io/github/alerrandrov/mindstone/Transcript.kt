package io.github.alerrandrov.mindstone

import android.text.SpannableStringBuilder

/**
 * The text of a console or terminal session, with ANSI colors applied. It
 * outlives the screen showing it, so leaving and coming back keeps the
 * history. Only touched on the main thread.
 */
class Transcript(dimColor: Int = DIM) {
    val text = SpannableStringBuilder()
    private val parser = AnsiParser(dimColor)

    interface Listener {
        fun appended(chunk: CharSequence)
        fun reset()
    }
    var listener: Listener? = null

    fun append(raw: CharSequence) {
        if (raw.isEmpty()) return
        val chunk = SpannableStringBuilder()
        parser.append(chunk, raw)
        text.append(chunk)
        if (text.length > MAX_CHARS) {
            text.delete(0, text.length - MAX_CHARS / 2)
            listener?.reset()
        } else {
            listener?.appended(chunk)
        }
    }

    fun clear() {
        text.clear()
        listener?.reset()
    }

    companion object {
        const val DIM = 0xFF8A8AA0.toInt()
        private const val MAX_CHARS = 200_000
        fun dim(s: String) = "\u001b[2m$s\u001b[0m"
        fun red(s: String) = "\u001b[31m$s\u001b[0m"
        fun green(s: String) = "\u001b[32m$s\u001b[0m"
    }
}
