package io.github.alerrandrov.mindstone

import android.content.Context
import android.graphics.Typeface
import android.text.SpannableStringBuilder
import android.text.Spanned
import android.text.TextPaint
import android.text.style.CharacterStyle
import android.text.style.StyleSpan
import android.text.style.UpdateAppearance

/**
 * One of the terminal's colors, looked up when drawing: text that is already
 * there follows a change between light and dark.
 */
class TermColor(private val index: Int) : CharacterStyle(), UpdateAppearance {
    override fun updateDrawState(paint: TextPaint) {
        palette?.let { paint.color = it[index] }
    }

    companion object {
        const val DIM = 16
        private var palette: IntArray? = null
        private val IDS = intArrayOf(
            R.color.term_black, R.color.term_red, R.color.term_green, R.color.term_yellow,
            R.color.term_blue, R.color.term_magenta, R.color.term_cyan, R.color.term_white,
            R.color.term_bright_black, R.color.term_bright_red, R.color.term_bright_green, R.color.term_bright_yellow,
            R.color.term_bright_blue, R.color.term_bright_magenta, R.color.term_bright_cyan, R.color.term_bright_white,
            R.color.term_dim,
        )

        /** Takes the colors of the screen's theme. */
        fun load(context: Context) {
            palette = IntArray(IDS.size) { context.color(IDS[it]) }
        }
    }
}

/**
 * Turns text with ANSI escape codes into styled text: the 16 colors, bold
 * and dim (SGR 0, 1, 2, 22, 30-37, 39, 90-97). Other escape sequences and
 * control characters are dropped. Keeps its state between calls, so a color
 * can start in one chunk of a stream and end in the next.
 */
class AnsiParser {
    private var color: Int? = null  // an index of TermColor
    private var bold = false
    private var dim = false
    private var escape = StringBuilder()
    private var inEscape = false

    fun append(out: SpannableStringBuilder, text: CharSequence) {
        var runStart = out.length
        fun flush() {
            val end = out.length
            if (end > runStart) {
                val c = color ?: if (dim) TermColor.DIM else null
                if (c != null) out.setSpan(TermColor(c), runStart, end, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
                if (bold) out.setSpan(StyleSpan(Typeface.BOLD), runStart, end, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
            }
            runStart = end
        }
        for (ch in text) {
            if (inEscape) {
                escape.append(ch)
                if (escape.length == 1 && ch != '[') {
                    inEscape = false  // ESC followed by something else: drop both
                } else if (escape.length > 1 && ch in '@'..'~') {
                    inEscape = false
                    if (ch == 'm') {
                        flush()
                        applySgr(escape.substring(1, escape.length - 1))
                    }
                } else if (escape.length > 32) {
                    inEscape = false
                }
                continue
            }
            when {
                ch == '\u001b' -> {
                    inEscape = true
                    escape = StringBuilder()
                }
                ch == '\n' || ch == '\t' || ch >= ' ' -> out.append(ch)
                else -> {}  // \r, bell and other control characters
            }
        }
        flush()
    }

    private fun applySgr(params: String) {
        val codes = if (params.isEmpty()) listOf(0) else params.split(';').map { it.toIntOrNull() ?: 0 }
        for (code in codes) {
            when (code) {
                0 -> { color = null; bold = false; dim = false }
                1 -> bold = true
                2 -> dim = true
                22 -> { bold = false; dim = false }
                in 30..37 -> color = code - 30
                39 -> color = null
                in 90..97 -> color = code - 90 + 8
            }
        }
    }
}
