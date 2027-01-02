package io.github.alerrandrov.mindstone

import android.annotation.SuppressLint
import android.app.Activity
import android.graphics.Color
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.ViewGroup
import android.view.inputmethod.InputMethodManager
import android.widget.LinearLayout
import android.widget.TextView
import androidx.core.content.edit
import com.termux.terminal.KeyHandler
import com.termux.terminal.TerminalSession
import com.termux.view.TerminalView
import com.termux.view.TerminalViewClient

/** The screen of a [LinuxTerminal], with the keys that a phone's keyboard lacks. */
@SuppressLint("ViewConstructor")  // never from a layout file
class LinuxPanel(val activity: Activity, val project: Project?) : LinearLayout(activity), TerminalViewClient {
    val view = TerminalView(activity, null)
    private val keys = KeyBar(activity)
    private val settings = activity.getSharedPreferences("mindstone", Activity.MODE_PRIVATE)
    private var textSize = settings.getInt(TEXT_SIZE, activity.dp(13)).coerceIn(activity.dp(6), activity.dp(32))

    /** Ctrl and Alt stay down until the next key. */
    private inner class Held(label: String) {
        var down = false
            set(value) {
                field = value
                button.isSelected = value
                button.setTextColor(activity.themeColor(
                    if (value) androidx.appcompat.R.attr.colorPrimary else com.google.android.material.R.attr.colorOnSurface))
            }
        private val button: TextView = keys.add(label) { down = !down }
    }

    private val ctrl: Held
    private val alt: Held

    /** The Linux did not open: see [LinuxTerminal.broken]. */
    var onBroken: () -> Unit = {}

    init {
        orientation = VERTICAL
        view.apply {
            setBackgroundColor(Color.BLACK)
            isFocusable = true
            isFocusableInTouchMode = true
            setTerminalViewClient(this@LinuxPanel)
            setTextSize(this@LinuxPanel.textSize)
        }
        addView(view, LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f))
        keys.add("ESC") { press(KeyEvent.KEYCODE_ESCAPE) }
        keys.add("TAB") { press(KeyEvent.KEYCODE_TAB) }
        ctrl = Held("CTRL")
        alt = Held("ALT")
        keys.add("^C") { view.mTermSession?.writeCodePoint(false, 3) }
        keys.add("↑") { press(KeyEvent.KEYCODE_DPAD_UP) }
        keys.add("↓") { press(KeyEvent.KEYCODE_DPAD_DOWN) }
        keys.add("←") { press(KeyEvent.KEYCODE_DPAD_LEFT) }
        keys.add("→") { press(KeyEvent.KEYCODE_DPAD_RIGHT) }
        for (c in "/-|~>*\"'$") keys.add(c.toString()) { view.inputCodePoint(c.code, false, false) }
        addView(keys)
    }

    override fun onMeasure(widthMeasureSpec: Int, heightMeasureSpec: Int) {
        keys.fit(heightMeasureSpec)
        super.onMeasure(widthMeasureSpec, heightMeasureSpec)
    }

    private fun press(code: Int) {
        if (view.mEmulator == null) return
        view.handleKeyCode(code, (if (ctrl.down) KeyHandler.KEYMOD_CTRL else 0) or (if (alt.down) KeyHandler.KEYMOD_ALT else 0))
        release()
    }

    private fun release() {
        ctrl.down = false
        alt.down = false
    }

    override fun readControlKey() = ctrl.down
    override fun readAltKey() = alt.down
    override fun readShiftKey() = false
    override fun readFnKey() = false

    /** The last thing the view does before sending a character, when it has seen what is held. */
    override fun onCodePoint(codePoint: Int, ctrlDown: Boolean, session: TerminalSession): Boolean {
        release()
        return false
    }

    override fun onSingleTapUp(e: MotionEvent) {
        view.requestFocus()
        activity.getSystemService(InputMethodManager::class.java)?.showSoftInput(view, 0)
    }

    /** With two fingers; the size stays for the next time. */
    override fun onScale(scale: Float): Float {
        if (scale in 0.9f..1.1f) return scale
        textSize = (textSize + if (scale > 1) activity.dp(1) else -activity.dp(1)).coerceIn(activity.dp(6), activity.dp(32))
        view.setTextSize(textSize)
        settings.edit { putInt(TEXT_SIZE, textSize) }
        return 1f
    }

    override fun shouldBackButtonBeMappedToEscape() = false
    override fun shouldEnforceCharBasedInput() = true  // no autocorrect: it mangles commands
    override fun shouldUseCtrlSpaceWorkaround() = false
    override fun isTerminalViewSelected() = true
    override fun copyModeChanged(copyMode: Boolean) = Unit
    override fun onKeyDown(keyCode: Int, e: KeyEvent, session: TerminalSession) = false
    override fun onKeyUp(keyCode: Int, e: KeyEvent) = false
    override fun onLongPress(event: MotionEvent) = false
    override fun onEmulatorSet() = Unit

    override fun logError(tag: String, message: String) = LinuxTerminal.logError(tag, message)
    override fun logWarn(tag: String, message: String) = LinuxTerminal.logWarn(tag, message)
    override fun logInfo(tag: String, message: String) = Unit
    override fun logDebug(tag: String, message: String) = Unit
    override fun logVerbose(tag: String, message: String) = Unit
    override fun logStackTraceWithMessage(tag: String, message: String, e: Exception) = LinuxTerminal.logStackTraceWithMessage(tag, message, e)
    override fun logStackTrace(tag: String, e: Exception) = LinuxTerminal.logStackTrace(tag, e)

    private companion object {
        const val TEXT_SIZE = "terminal-text"
    }
}
