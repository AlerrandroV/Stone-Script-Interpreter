package io.github.alerrandrov.mindstone

import android.text.Editable
import android.text.Spanned
import android.text.style.ForegroundColorSpan

/**
 * Colors StoneScript source. It follows the language's line rules: prints
 * (`>`) and commands take raw text with `@expr@` interpolations, `ascii`
 * blocks are raw until `asciiend`, and comments may span lines.
 */
/** Colors the text of an editor; one per language. */
interface Highlighter {
    fun apply(text: Editable)
}

/** Text without colors, such as project.cfg. */
object PlainHighlighter : Highlighter {
    override fun apply(text: Editable) {}
}

class SyntaxHighlighter(private val palette: Palette) : Highlighter {
    data class Palette(
        val keyword: Int,
        val command: Int,
        val string: Int,
        val number: Int,
        val comment: Int,
        val operator: Int,
        val printText: Int,
        val interpolation: Int,
        val color: Int,
        val ascii: Int,
    )

    /** Marker type so only our own spans are removed on each pass. */
    private class Span(color: Int) : ForegroundColorSpan(color)

    override fun apply(text: Editable) {
        for (span in text.getSpans(0, text.length, Span::class.java)) text.removeSpan(span)
        val s = text.toString()
        var inBlockComment = false
        var inAscii = false
        var lineStart = 0
        while (lineStart <= s.length) {
            var lineEnd = s.indexOf('\n', lineStart)
            if (lineEnd < 0) lineEnd = s.length
            val line = s.substring(lineStart, lineEnd)
            val state = colorLine(text, line, lineStart, inBlockComment, inAscii)
            inBlockComment = state.first
            inAscii = state.second
            if (lineEnd == s.length) break
            lineStart = lineEnd + 1
        }
    }

    private fun span(text: Editable, color: Int, start: Int, end: Int) {
        if (end > start) text.setSpan(Span(color), start, end, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
    }

    /** Returns (in block comment, in ascii block) for the next line. */
    private fun colorLine(text: Editable, line: String, base: Int, blockIn: Boolean, asciiIn: Boolean): Pair<Boolean, Boolean> {
        if (asciiIn) {
            return if (line.trim().startsWith("asciiend")) {
                span(text, palette.keyword, base, base + line.length)
                Pair(false, false)
            } else {
                span(text, palette.ascii, base, base + line.length)
                Pair(false, true)
            }
        }
        var i = 0
        var inBlock = blockIn
        if (inBlock) {
            val close = line.indexOf("*/")
            if (close < 0) {
                span(text, palette.comment, base, base + line.length)
                return Pair(true, false)
            }
            span(text, palette.comment, base, base + close + 2)
            i = close + 2
            inBlock = false
        }
        while (i < line.length && (line[i] == ' ' || line[i] == '\t')) i++
        if (i >= line.length) return Pair(false, false)

        val rest = line.substring(i)
        val word = rest.takeWhile { it.isLetterOrDigit() || it == '_' }
        val isCommand = word in COMMANDS && (rest.length == word.length || rest[word.length] == ' ')
        var ascii: Boolean
        if (rest.startsWith(">") || isCommand) {
            val head = if (isCommand) word.length else 1
            span(text, if (isCommand) palette.command else palette.operator, base + i, base + i + head)
            ascii = colorRaw(text, line, base, i + head)
            return Pair(false, ascii)
        }
        if (rest.startsWith(":?")) {
            span(text, palette.operator, base + i, base + i + 2)
            i += 2
        } else if (rest.startsWith("?") || rest.startsWith(":") || rest.startsWith("^")) {
            span(text, palette.operator, base + i, base + i + 1)
            i += 1
        }
        val result = colorExpression(text, line, base, i)
        inBlock = result.first
        ascii = result.second
        return Pair(inBlock, ascii)
    }

    /** Raw text of prints and commands: only @expr@ and comments stand out. */
    private fun colorRaw(text: Editable, line: String, base: Int, from: Int): Boolean {
        var i = from
        var segment = from
        while (i < line.length) {
            if (line.startsWith("//", i)) {
                span(text, palette.printText, base + segment, base + i)
                span(text, palette.comment, base + i, base + line.length)
                return false
            }
            if (line[i] == '@') {
                val close = line.indexOf('@', i + 1)
                if (close > i + 1) {
                    span(text, palette.printText, base + segment, base + i)
                    span(text, palette.interpolation, base + i, base + close + 1)
                    i = close + 1
                    segment = i
                    continue
                }
            }
            i++
        }
        span(text, palette.printText, base + segment, base + line.length)
        return endsWithAscii(line)
    }

    private fun colorExpression(text: Editable, line: String, base: Int, from: Int): Pair<Boolean, Boolean> {
        var i = from
        while (i < line.length) {
            val c = line[i]
            when {
                line.startsWith("//", i) -> {
                    span(text, palette.comment, base + i, base + line.length)
                    return Pair(false, false)
                }
                line.startsWith("/*", i) -> {
                    val close = line.indexOf("*/", i + 2)
                    if (close < 0) {
                        span(text, palette.comment, base + i, base + line.length)
                        return Pair(true, false)
                    }
                    span(text, palette.comment, base + i, base + close + 2)
                    i = close + 2
                }
                c == '"' -> {
                    val close = line.indexOf('"', i + 1)
                    val end = if (close < 0) line.length else close + 1
                    span(text, palette.string, base + i, base + end)
                    i = end
                }
                c == '#' -> {
                    var j = i + 1
                    while (j < line.length && (line[j].isLetterOrDigit() || line[j] == '_')) j++
                    span(text, palette.color, base + i, base + j)
                    i = j
                }
                c.isDigit() -> {
                    var j = i
                    while (j < line.length && (line[j].isDigit() || (line[j] == '.' && j + 1 < line.length && line[j + 1].isDigit()))) j++
                    span(text, palette.number, base + i, base + j)
                    i = j
                }
                c.isLetter() || c == '_' -> {
                    var j = i
                    while (j < line.length && (line[j].isLetterOrDigit() || line[j] == '_')) j++
                    if (line.substring(i, j) in KEYWORDS) span(text, palette.keyword, base + i, base + j)
                    i = j
                }
                else -> i++
            }
        }
        return Pair(false, endsWithAscii(line))
    }

    private fun endsWithAscii(line: String): Boolean {
        val t = line.trimEnd()
        if (!t.endsWith("ascii")) return false
        return t.length == 5 || !(t[t.length - 6].isLetterOrDigit() || t[t.length - 6] == '_')
    }

    companion object {
        val KEYWORDS = setOf(
            "var", "func", "return", "for", "break", "continue", "import", "new",
            "this", "true", "false", "null", "ascii", "asciiend",
        )
        val COMMANDS = setOf("equip", "equipL", "equipR", "loadout", "activate", "brew", "play", "disable", "enable")
    }
}
