package io.github.alerrandrov.mindstone

import android.content.Context
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Typeface
import android.os.Handler
import android.os.Looper
import android.text.Editable
import android.text.InputType
import android.text.TextWatcher
import android.text.style.ForegroundColorSpan
import android.util.TypedValue
import android.view.Gravity
import android.view.KeyEvent
import android.view.inputmethod.EditorInfo
import androidx.appcompat.widget.AppCompatEditText
import kotlin.math.max
import kotlin.math.min

/**
 * Source editor: line numbers, syntax colors, auto-indent and undo/redo.
 * Lines never wrap, so a source line is always one screen line.
 */
class CodeEditor(context: Context) : AppCompatEditText(context) {
    var errorLines: Set<Int> = emptySet()
        set(value) {
            field = value
            invalidate()
        }
    var onContentChanged: (() -> Unit)? = null
    var onCursorMoved: ((line: Int, col: Int) -> Unit)? = null

    private val palette =
        SyntaxHighlighter.Palette(
            keyword = context.color(R.color.syn_keyword),
            command = context.color(R.color.syn_command),
            string = context.color(R.color.syn_string),
            number = context.color(R.color.syn_number),
            comment = context.color(R.color.syn_comment),
            operator = context.color(R.color.syn_operator),
            printText = context.color(R.color.syn_print),
            interpolation = context.color(R.color.syn_interp),
            color = context.color(R.color.syn_color),
            ascii = context.color(R.color.syn_ascii),
        )
    private var highlighter: Highlighter = SyntaxHighlighter(palette)

    /** What the text is: colors and indentation. */
    var language = Project.Kind.STONE
        set(value) {
            if (field == value) return
            field = value
            highlighter = when (value) {
                Project.Kind.STONE -> SyntaxHighlighter(palette)
                Project.Kind.LUA -> LuaHighlighter(palette)
                else -> PlainHighlighter
            }
            // Each highlighter only takes back its own colors.
            editableText.apply {
                getSpans(0, length, ForegroundColorSpan::class.java).forEach { removeSpan(it) }
            }
            highlightNow()
        }

    /** Shows the text, which can still be selected and copied. */
    var readOnly = false
        set(value) {
            if (field == value) return
            field = value
            if (value) {
                keyListener = null
                setTextIsSelectable(true)
            }
        }

    /** Where the cursor is, from 1. */
    val cursorLine get() = 1 + editableText.subSequence(0, max(0, selectionStart)).count { it == '\n' }
    val cursorCol get() = max(0, selectionStart).let { it - editableText.lastIndexOf('\n', it - 1) }
    private val gutterText = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        typeface = Typeface.MONOSPACE
        textAlign = Paint.Align.RIGHT
    }
    private val gutterBg = Paint().apply { color = context.themeColor(com.google.android.material.R.attr.colorSurfaceContainerLow) }
    private val numberColor = context.themeColor(com.google.android.material.R.attr.colorOnSurfaceVariant)
    private val errorColor = context.themeColor(androidx.appcompat.R.attr.colorError)
    private var gutterWidth = 0f
    private var gutterDigits = 0

    private data class Snapshot(val text: String, val cursor: Int)
    private val history = ArrayList<Snapshot>()
    private var historyIndex = -1
    private var restoring = false
    private var pendingIndentAt = -1

    private val mainHandler = Handler(Looper.getMainLooper())
    private val highlightTask = Runnable { highlightNow() }
    private val snapshotTask = Runnable { commitSnapshot() }

    private val watcher = object : TextWatcher {
        override fun beforeTextChanged(s: CharSequence, start: Int, count: Int, after: Int) {}

        override fun onTextChanged(s: CharSequence, start: Int, before: Int, count: Int) {
            if (restoring) return
            if (count == 1 && before == 0 && start < s.length && s[start] == '\n') pendingIndentAt = start + 1
        }

        override fun afterTextChanged(s: Editable) {
            if (restoring) return
            val at = pendingIndentAt
            if (at >= 0) {
                pendingIndentAt = -1
                val indent = indentAfter(s, at - 1)
                if (indent.isNotEmpty() && at <= s.length) {
                    restoring = true
                    s.insert(at, indent)
                    restoring = false
                }
            }
            updateGutter()
            mainHandler.removeCallbacks(highlightTask)
            mainHandler.postDelayed(highlightTask, 120)
            mainHandler.removeCallbacks(snapshotTask)
            mainHandler.postDelayed(snapshotTask, 600)
            onContentChanged?.invoke()
        }
    }

    init {
        typeface = Typeface.MONOSPACE
        setTextSize(TypedValue.COMPLEX_UNIT_SP, 14f)
        gravity = Gravity.TOP or Gravity.START
        inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_MULTI_LINE or
            InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS
        imeOptions = EditorInfo.IME_FLAG_NO_EXTRACT_UI
        setHorizontallyScrolling(true)
        isHorizontalScrollBarEnabled = true
        isVerticalScrollBarEnabled = true
        background = null
        setTextColor(context.themeColor(com.google.android.material.R.attr.colorOnSurface))
        setHighlightColor(context.color(R.color.selection))
        gutterText.textSize = textSize * 0.85f
        setPadding(0, context.dp(8), context.dp(12), context.dp(48))
        addTextChangedListener(watcher)
        updateGutter()
    }

    /** Replaces the whole text and starts a fresh undo history. */
    fun load(content: String) {
        restoring = true
        setText(content)
        restoring = false
        history.clear()
        history.add(Snapshot(content, 0))
        historyIndex = 0
        updateGutter()
        highlightNow()
    }

    fun undo(): Boolean {
        if (readOnly) return false
        commitSnapshot()
        if (historyIndex <= 0) return false
        historyIndex--
        restore(history[historyIndex])
        return true
    }

    fun redo(): Boolean {
        if (readOnly) return false
        commitSnapshot()
        if (historyIndex >= history.size - 1) return false
        historyIndex++
        restore(history[historyIndex])
        return true
    }

    /** Inserts at the cursor, replacing the selection (symbol bar). */
    fun insertAtCursor(value: String) {
        if (readOnly) return
        commitSnapshot()
        val a = max(selectionStart, 0)
        val b = max(selectionEnd, 0)
        editableText.replace(min(a, b), max(a, b), value)
    }

    /** Moves the cursor to a diagnostic position ([byteCol] counts UTF-8 bytes). */
    fun goTo(line: Int, byteCol: Int) {
        val l = layout ?: run {
            post { if (layout != null) goTo(line, byteCol) }  // just opened, not measured yet
            return
        }
        val index = (line - 1).coerceIn(0, max(0, l.lineCount - 1))
        val start = l.getLineStart(index)
        val end = l.getLineEnd(index).let { if (it > start && editableText.getOrNull(it - 1) == '\n') it - 1 else it }
        val offset = (start + byteColumnToIndex(editableText.subSequence(start, end), byteCol)).coerceAtMost(end)
        requestFocus()
        setSelection(offset)
        bringPointIntoView(offset)
    }

    private fun restore(s: Snapshot) {
        restoring = true
        setText(s.text)
        setSelection(s.cursor.coerceIn(0, s.text.length))
        restoring = false
        updateGutter()
        highlightNow()
        onContentChanged?.invoke()
    }

    private fun commitSnapshot() {
        mainHandler.removeCallbacks(snapshotTask)
        val current = editableText.toString()
        if (historyIndex >= 0 && history[historyIndex].text == current) return
        while (history.size > historyIndex + 1) history.removeAt(history.size - 1)
        history.add(Snapshot(current, max(0, selectionStart)))
        if (history.size > MAX_HISTORY) history.removeAt(0)
        historyIndex = history.size - 1
    }

    private fun highlightNow() {
        mainHandler.removeCallbacks(highlightTask)
        highlighter.apply(editableText)
    }

    /** Indentation for a new line: the previous line's, one level deeper after ?, :, func and for. */
    private fun indentAfter(s: CharSequence, newline: Int): String {
        if (newline < 0) return ""
        var start = newline
        while (start > 0 && s[start - 1] != '\n') start--
        val line = s.subSequence(start, newline).toString()
        val indent = line.takeWhile { it == ' ' || it == '\t' }
        val code = line.trim()
        if (language != Project.Kind.STONE && language != Project.Kind.LUA) return indent
        if (language == Project.Kind.LUA) {
            // Deeper after a line ending in then, do, repeat, else, function(...) or {.
            val opens = Regex("(\\bthen|\\bdo|\\brepeat|\\belse|\\bfunction\\b.*\\)|\\{)\\s*(--.*)?$").containsMatchIn(code)
            return if (opens) "$indent  " else indent
        }
        if (code.endsWith("ascii")) return ""  // ascii art is raw text
        val opensBlock = code.startsWith("?") || code.startsWith(":") ||
            code.startsWith("func ") || code.startsWith("for ")
        return if (opensBlock) "$indent  " else indent
    }

    private fun updateGutter() {
        val lines = max(1, lineCount)
        val digits = max(3, lines.toString().length)
        if (digits != gutterDigits) {
            gutterDigits = digits
            gutterWidth = gutterText.measureText("0".repeat(digits)) + context.dp(14)
            setPadding(gutterWidth.toInt() + context.dp(6), paddingTop, paddingRight, paddingBottom)
        }
    }

    // Physical keyboards: Tab indents instead of moving the focus away.
    override fun onKeyDown(keyCode: Int, event: KeyEvent): Boolean {
        if (keyCode == KeyEvent.KEYCODE_TAB && !event.hasModifiers(KeyEvent.META_SHIFT_ON) &&
            !event.isCtrlPressed && !event.isAltPressed
        ) {
            insertAtCursor("  ")
            return true
        }
        return super.onKeyDown(keyCode, event)
    }

    override fun onSelectionChanged(selStart: Int, selEnd: Int) {
        super.onSelectionChanged(selStart, selEnd)
        val callback = onCursorMoved ?: return
        val l = layout ?: return
        val line = l.getLineForOffset(selStart)
        callback(line + 1, selStart - l.getLineStart(line) + 1)
    }

    override fun onDraw(canvas: Canvas) {
        super.onDraw(canvas)
        val l = layout ?: return
        val left = scrollX.toFloat()
        canvas.drawRect(left, scrollY.toFloat(), left + gutterWidth, (scrollY + height).toFloat(), gutterBg)
        val top = totalPaddingTop
        val first = l.getLineForVertical(max(0, scrollY - top))
        val last = l.getLineForVertical(scrollY + height - top)
        for (i in first..last) {
            gutterText.color = if ((i + 1) in errorLines) errorColor else numberColor
            canvas.drawText((i + 1).toString(), left + gutterWidth - context.dp(6), (l.getLineBaseline(i) + top).toFloat(), gutterText)
        }
    }

    companion object {
        private const val MAX_HISTORY = 200
    }
}
