package io.github.alerrandrov.mindstone

import android.content.Context
import android.graphics.Typeface
import android.text.InputType
import android.util.TypedValue
import android.view.Gravity
import android.view.KeyEvent
import android.view.ViewGroup
import android.view.inputmethod.EditorInfo
import android.widget.EditText
import android.widget.HorizontalScrollView
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView

/**
 * A console screen: the session's text above, a prompt and an input line
 * below, and a bar of extra keys. Enter sends the line; ↑ and ↓ (or the
 * arrow keys) walk the history.
 */
class TermPanel(context: Context) : LinearLayout(context), Transcript.Listener {
    private val output = TextView(context)
    private val scroll = ScrollView(context)
    private val promptView = TextView(context)
    val input = EditText(context)
    private val keys = KeyBar(context)
    private var transcript: Transcript? = null
    private var history: MutableList<String> = mutableListOf()
    private var historyIndex = 0

    var onSubmit: ((String) -> Unit)? = null
    /** Ctrl+key on a physical keyboard; return true if handled. */
    var onCtrlKey: ((Int) -> Boolean)? = null

    init {
        TermColor.load(context)
        orientation = VERTICAL
        setBackgroundColor(context.themeColor(com.google.android.material.R.attr.colorSurface))
        output.apply {
            typeface = Typeface.MONOSPACE
            setTextSize(TypedValue.COMPLEX_UNIT_SP, 13f)
            setTextColor(context.themeColor(com.google.android.material.R.attr.colorOnSurface))
            setTextIsSelectable(true)
            setPadding(context.dp(10), context.dp(8), context.dp(10), context.dp(8))
        }
        scroll.addView(output)
        scroll.isFillViewport = true
        addView(scroll, LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f))

        val row = LinearLayout(context).apply {
            orientation = HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
            setBackgroundColor(context.themeColor(com.google.android.material.R.attr.colorSurfaceContainerLow))
            setPadding(context.dp(10), 0, context.dp(6), 0)
        }
        promptView.apply {
            // Long folders are cut at the start, so the input keeps its room.
            setSingleLine()
            ellipsize = android.text.TextUtils.TruncateAt.START
            maxWidth = context.resources.displayMetrics.widthPixels * 2 / 5
            typeface = Typeface.MONOSPACE
            setTextSize(TypedValue.COMPLEX_UNIT_SP, 14f)
            setTextColor(context.themeColor(androidx.appcompat.R.attr.colorPrimary))
        }
        input.apply {
            typeface = Typeface.MONOSPACE
            setTextSize(TypedValue.COMPLEX_UNIT_SP, 14f)
            setTextColor(context.themeColor(com.google.android.material.R.attr.colorOnSurface))
            background = null
            setSingleLine()
            // No autocorrect or suggestions: they mangle code and commands.
            inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS or
                InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD
            imeOptions = EditorInfo.IME_ACTION_SEND or EditorInfo.IME_FLAG_NO_EXTRACT_UI or
                EditorInfo.IME_FLAG_NO_FULLSCREEN
            setOnEditorActionListener { _, action, event ->
                if (action == EditorInfo.IME_ACTION_SEND || event?.keyCode == KeyEvent.KEYCODE_ENTER) {
                    if (event == null || event.action == KeyEvent.ACTION_DOWN) submit()
                    true
                } else {
                    false
                }
            }
            setOnKeyListener { _, code, event ->
                val down = event.action == KeyEvent.ACTION_DOWN
                when {
                    // The release is consumed too: a single-line field would
                    // otherwise move the focus to the next view on Enter.
                    code == KeyEvent.KEYCODE_ENTER || code == KeyEvent.KEYCODE_NUMPAD_ENTER -> { if (down) submit(); true }
                    code == KeyEvent.KEYCODE_DPAD_UP -> { if (down) historyStep(-1); true }
                    code == KeyEvent.KEYCODE_DPAD_DOWN -> { if (down) historyStep(1); true }
                    down && event.isCtrlPressed -> onCtrlKey?.invoke(code) ?: false
                    else -> false
                }
            }
        }
        row.addView(promptView)
        row.addView(input, LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f))
        addView(row)

        addView(keys)
        addKey("↑") { historyStep(-1) }
        addKey("↓") { historyStep(1) }
    }

    /** On its side under a tall keyboard, the extra keys give their room to the output. */
    override fun onMeasure(widthMeasureSpec: Int, heightMeasureSpec: Int) {
        keys.fit(heightMeasureSpec)
        super.onMeasure(widthMeasureSpec, heightMeasureSpec)
    }

    /** The keyboard opening must not cover the last lines. */
    override fun onSizeChanged(w: Int, h: Int, oldw: Int, oldh: Int) {
        super.onSizeChanged(w, h, oldw, oldh)
        scrollToEnd()
    }

    fun addKey(label: String, action: () -> Unit) {
        keys.add(label, action)
    }

    fun bind(t: Transcript, history: MutableList<String>) {
        transcript?.listener = null
        transcript = t
        this.history = history
        historyIndex = history.size
        t.listener = this
        reset()
    }

    fun unbind() {
        // Another screen may have taken the session over already.
        transcript?.let { if (it.listener === this) it.listener = null }
        transcript = null
    }

    fun setPrompt(text: String) {
        promptView.text = text
    }

    fun insert(text: String) {
        input.text.insert(input.selectionStart.coerceAtLeast(0), text)
    }

    private fun submit() {
        val line = input.text.toString()
        input.setText("")
        if (line.isNotBlank() && history.lastOrNull() != line) history.add(line)
        if (history.size > 500) history.removeAt(0)
        historyIndex = history.size
        onSubmit?.invoke(line)
        input.requestFocus()
    }

    private fun historyStep(delta: Int) {
        if (history.isEmpty()) return
        historyIndex = (historyIndex + delta).coerceIn(0, history.size)
        input.setText(if (historyIndex == history.size) "" else history[historyIndex])
        input.setSelection(input.text.length)
    }

    override fun appended(chunk: CharSequence) {
        output.append(chunk)
        scrollToEnd()
    }

    override fun reset() {
        output.setText(transcript?.text ?: "", TextView.BufferType.EDITABLE)
        scrollToEnd()
    }

    private fun scrollToEnd() {
        scroll.post { scroll.scrollTo(0, output.height) }
    }
}

/** The keys that a phone's keyboard lacks, in a row that slides. */
class KeyBar(context: Context) : HorizontalScrollView(context) {
    private val row = LinearLayout(context)

    init {
        row.setBackgroundColor(context.themeColor(com.google.android.material.R.attr.colorSurfaceContainer))
        isHorizontalScrollBarEnabled = false
        isFillViewport = true
        addView(row)
    }

    fun add(label: String, action: () -> Unit): TextView = context.barButton(label, action).also(row::addView)

    /** Gone when the panel around it, which is being measured, is too short. */
    fun fit(panelHeight: Int) {
        visibility = if (MeasureSpec.getSize(panelHeight) < context.dp(180)) GONE else VISIBLE
    }
}
