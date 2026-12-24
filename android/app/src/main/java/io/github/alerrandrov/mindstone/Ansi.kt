package io.github.alerrandrov.mindstone

import android.graphics.Typeface
import android.text.SpannableStringBuilder
import android.text.Spanned
import android.text.style.ForegroundColorSpan
import android.text.style.StyleSpan

/**
 * Turns text with ANSI escape codes into styled text: the 16 colors, bold
 * and dim (SGR 0, 1, 2, 22, 30-37, 39, 90-97). Other escape sequences and
 * control characters are dropped. Keeps its state between calls, so a color
 * can start in one chunk of a stream and end in the next.
 */
class AnsiParser(private val dimColor: Int) {
    private var color: Int? = null
    private var bold = false
    private var dim = false
    private var escape = StringBuilder()
    private var inEscape = false

    fun append(out: SpannableStringBuilder, text: CharSequence) {
        var runStart = out.length
        fun flush() {
            val end = out.length
            if (end > runStart) {
                val c = color ?: if (dim) dimColor else null
                if (c != null) out.setSpan(ForegroundColorSpan(c), runStart, end, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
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
                in 30..37 -> color = PALETTE[code - 30]
                39 -> color = null
                in 90..97 -> color = PALETTE[code - 90 + 8]
            }
        }
    }

    companion object {
        private val PALETTE = intArrayOf(
            0xFF6A737D.toInt(), 0xFFFF6B6B.toInt(), 0xFF7CD992.toInt(), 0xFFFFCB6B.toInt(),
            0xFF82AAFF.toInt(), 0xFFC792EA.toInt(), 0xFF89DDFF.toInt(), 0xFFE6E6F0.toInt(),
            0xFF8A8AA0.toInt(), 0xFFFF8A8A.toInt(), 0xFFA5F0B5.toInt(), 0xFFFFE08A.toInt(),
            0xFFA8C4FF.toInt(), 0xFFDDB4F5.toInt(), 0xFFB0EBFF.toInt(), 0xFFFFFFFF.toInt(),
        )
    }
}
