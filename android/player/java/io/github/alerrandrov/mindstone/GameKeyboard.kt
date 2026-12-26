package io.github.alerrandrov.mindstone

import android.content.Context
import android.text.InputType
import android.view.View
import android.view.inputmethod.BaseInputConnection
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.InputConnection
import android.view.inputmethod.InputMethodManager

/**
 * The keyboard on the screen, for the text fields of the ui (SPEC 15.13).
 * The field itself is drawn by the script's engine: [view] only takes what is
 * typed, so it tells keyboards that there is no text around the cursor.
 */
class GameKeyboard(private val view: View, private val engine: () -> Long) {
    private val manager = view.context.getSystemService(Context.INPUT_METHOD_SERVICE) as InputMethodManager

    /** A field has the focus. The user may have put the keyboard away all the same. */
    var open = false
        private set

    /** Called every frame: a tap or the script gave a field the focus, or took it. */
    fun follow(typing: Boolean) {
        if (typing == open) return
        open = typing
        view.isFocusableInTouchMode = true
        view.requestFocus()
        manager.restartInput(view)
        if (typing) show() else manager.hideSoftInputFromWindow(view.windowToken, 0)
    }

    /** Brings back a keyboard that was put away with the field still in focus. */
    fun show() {
        if (open) manager.showSoftInput(view, 0)
    }

    /** Takes the focus from the field, which closes the keyboard. */
    fun leaveField() = tapKey("escape")

    private fun tapKey(name: String) {
        val handle = engine()
        if (handle == 0L) return
        NativeEngine.keyEvent(handle, name, true)
        NativeEngine.keyEvent(handle, name, false)
    }

    private fun send(text: String) {
        val handle = engine()
        if (handle == 0L) return
        text.split('\n').forEachIndexed { i, line ->
            if (i > 0) tapKey("enter")
            if (line.isNotEmpty()) NativeEngine.textEvent(handle, line)
        }
    }

    fun connect(info: EditorInfo): InputConnection {
        // No suggestions: they need the text around the cursor, and change what is already written.
        info.inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS or
            InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD
        info.imeOptions = EditorInfo.IME_ACTION_DONE or EditorInfo.IME_FLAG_NO_FULLSCREEN or EditorInfo.IME_FLAG_NO_EXTRACT_UI
        return object : BaseInputConnection(view, false) {
            // Some keyboards compose words anyway: these wait here until they are done.
            override fun commitText(text: CharSequence, newCursorPosition: Int): Boolean {
                editable?.clear()
                send(text.toString())
                return true
            }

            override fun finishComposingText(): Boolean {
                val text = editable?.toString().orEmpty()
                editable?.clear()
                send(text)
                return true
            }

            override fun deleteSurroundingText(beforeLength: Int, afterLength: Int): Boolean {
                if (beforeLength > 0) tapKey("backspace")
                if (afterLength > 0) tapKey("delete")
                return true
            }

            override fun performEditorAction(actionCode: Int): Boolean {
                finishComposingText()
                tapKey("enter")
                return true
            }
        }
    }
}
