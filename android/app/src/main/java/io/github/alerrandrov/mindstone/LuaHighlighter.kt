package io.github.alerrandrov.mindstone

import android.text.Editable
import android.text.Spanned
import android.text.style.ForegroundColorSpan

/**
 * Colors Lua source: keywords, strings (also [[long]] ones), numbers,
 * comments (-- and --[[ ]]) and the `stone` global that reaches StoneScript.
 */
class LuaHighlighter(private val palette: SyntaxHighlighter.Palette) : Highlighter {
    private class Span(color: Int) : ForegroundColorSpan(color)

    override fun apply(text: Editable) {
        for (span in text.getSpans(0, text.length, Span::class.java)) text.removeSpan(span)
        val s = text.toString()
        var i = 0
        while (i < s.length) {
            val c = s[i]
            when {
                c == '-' && s.startsWith("--", i) -> {
                    val level = longBracket(s, i + 2)
                    val end = if (level >= 0) closeLong(s, i + 2, level) else lineEnd(s, i)
                    span(text, palette.comment, i, end)
                    i = end
                }
                c == '[' && longBracket(s, i) >= 0 -> {
                    val end = closeLong(s, i, longBracket(s, i))
                    span(text, palette.string, i, end)
                    i = end
                }
                c == '"' || c == '\'' -> {
                    var j = i + 1
                    while (j < s.length && s[j] != c && s[j] != '\n') j += if (s[j] == '\\') 2 else 1
                    val end = minOf(s.length, j + 1)
                    span(text, palette.string, i, end)
                    i = end
                }
                c.isDigit() || (c == '.' && i + 1 < s.length && s[i + 1].isDigit()) -> {
                    var j = i + 1
                    while (j < s.length && (s[j].isLetterOrDigit() || s[j] == '.' ||
                            ((s[j] == '-' || s[j] == '+') && (s[j - 1] == 'e' || s[j - 1] == 'E' || s[j - 1] == 'p')))) j++
                    span(text, palette.number, i, j)
                    i = j
                }
                c.isLetter() || c == '_' -> {
                    var j = i + 1
                    while (j < s.length && (s[j].isLetterOrDigit() || s[j] == '_')) j++
                    val word = s.substring(i, j)
                    val prevDot = i > 0 && s[i - 1] == '.' && !(i > 1 && s[i - 2] == '.')
                    when {
                        word in KEYWORDS -> span(text, palette.keyword, i, j)
                        !prevDot && word in GLOBALS -> span(text, palette.command, i, j)
                    }
                    i = j
                }
                c in OPERATORS -> {
                    span(text, palette.operator, i, i + 1)
                    i++
                }
                else -> i++
            }
        }
    }

    private fun span(text: Editable, color: Int, start: Int, end: Int) {
        if (end > start) text.setSpan(Span(color), start, end, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
    }

    private fun lineEnd(s: String, from: Int): Int = s.indexOf('\n', from).let { if (it < 0) s.length else it }

    /** At "[", "[=", "[==[" ...: the number of '=', or -1 if it is not a long bracket. */
    private fun longBracket(s: String, at: Int): Int {
        if (at >= s.length || s[at] != '[') return -1
        var j = at + 1
        while (j < s.length && s[j] == '=') j++
        return if (j < s.length && s[j] == '[') j - at - 1 else -1
    }

    private fun closeLong(s: String, at: Int, level: Int): Int {
        val close = "]" + "=".repeat(level) + "]"
        val end = s.indexOf(close, at + level + 2)
        return if (end < 0) s.length else end + close.length
    }

    companion object {
        private val KEYWORDS = setOf(
            "and", "break", "do", "else", "elseif", "end", "false", "for", "function", "goto", "if", "in",
            "local", "nil", "not", "or", "repeat", "return", "then", "true", "until", "while",
        )
        private val GLOBALS = setOf(
            "stone", "print", "require", "pairs", "ipairs", "type", "tostring", "tonumber", "error", "pcall",
            "setmetatable", "getmetatable", "select", "next", "string", "table", "math", "utf8", "os", "io",
            "coroutine",
        )
        private const val OPERATORS = "+-*/%^#&~|<>=(){}[];:,."
    }
}
