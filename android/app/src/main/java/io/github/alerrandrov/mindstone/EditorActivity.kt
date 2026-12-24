package io.github.alerrandrov.mindstone

import android.content.Intent
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.view.KeyEvent
import android.view.MenuItem
import android.view.ViewGroup
import android.widget.HorizontalScrollView
import android.widget.LinearLayout
import android.widget.TextView
import android.widget.Toast
import com.google.android.material.dialog.MaterialAlertDialogBuilder

/** Edits one script, checks it while typing, and runs it. */
class EditorActivity : IdeActivity() {
    private lateinit var store: ScriptStore
    private lateinit var editor: CodeEditor
    private lateinit var status: TextView
    private lateinit var toolbar: com.google.android.material.appbar.MaterialToolbar
    private lateinit var name: String
    private var dirty = false
    private var diagnostics: List<Diagnostic> = emptyList()
    private var cursorLine = 1
    private var cursorCol = 1
    private val mainHandler = Handler(Looper.getMainLooper())
    private val checkTask = Runnable { runCheck() }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        store = ScriptStore(this)
        name = intent.getStringExtra(EXTRA_NAME) ?: run {
            finish()
            return
        }

        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(themeColor(com.google.android.material.R.attr.colorSurface))
        }
        toolbar = makeToolbar(name)
        toolbar.menu.add(0, MENU_UNDO, 0, R.string.action_undo).setIcon(R.drawable.ic_undo)
            .setShowAsAction(MenuItem.SHOW_AS_ACTION_ALWAYS)
        toolbar.menu.add(0, MENU_REDO, 1, R.string.action_redo).setIcon(R.drawable.ic_redo)
            .setShowAsAction(MenuItem.SHOW_AS_ACTION_ALWAYS)
        toolbar.menu.add(0, MENU_RUN, 2, R.string.action_run).setIcon(R.drawable.ic_run)
            .setShowAsAction(MenuItem.SHOW_AS_ACTION_ALWAYS)
        toolbar.menu.add(0, MENU_SAVE, 3, R.string.action_save)
        toolbar.menu.add(0, MENU_ERRORS, 4, R.string.action_errors)
        toolbar.menu.add(0, MENU_SHARE, 5, R.string.action_share)
        toolbar.menu.add(0, MENU_CONSOLE, 6, R.string.action_console)
        toolbar.menu.add(0, MENU_TERMINAL, 7, R.string.action_terminal)
        toolbar.setOnMenuItemClickListener { onMenu(it.itemId) }
        toolbar.setNavigationIcon(R.drawable.ic_back)
        toolbar.setNavigationContentDescription(R.string.back)
        toolbar.setNavigationOnClickListener { finish() }
        root.addView(toolbar)

        editor = CodeEditor(this)
        editor.language = if (ScriptStore.isLua(name)) Project.Kind.LUA else Project.Kind.STONE
        root.addView(editor, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f))
        root.addView(symbolBar())

        status = TextView(this).apply {
            textSize = 13f
            setPadding(dp(12), dp(6), dp(12), dp(6))
            setBackgroundColor(themeColor(com.google.android.material.R.attr.colorSurfaceContainer))
            setSingleLine()
            setOnClickListener { onStatusClick() }
        }
        root.addView(status)

        setContentView(root)
        fitSystemBars(root, withIme = true)

        editor.load(store.read(name))
        editor.onContentChanged = {
            if (!dirty) {
                dirty = true
                toolbar.title = "$name •"
            }
            mainHandler.removeCallbacks(checkTask)
            mainHandler.postDelayed(checkTask, 500)
        }
        editor.onCursorMoved = { line, col ->
            cursorLine = line
            cursorCol = col
            updateStatus()
        }
        runCheck()
    }

    // Physical keyboard shortcuts.
    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        if (event.action == KeyEvent.ACTION_DOWN && event.repeatCount == 0) {
            val ctrl = event.isCtrlPressed
            val handled = when {
                ctrl && event.keyCode == KeyEvent.KEYCODE_S -> onMenu(MENU_SAVE)
                ctrl && event.keyCode == KeyEvent.KEYCODE_Z && event.isShiftPressed -> onMenu(MENU_REDO)
                ctrl && event.keyCode == KeyEvent.KEYCODE_Z -> onMenu(MENU_UNDO)
                ctrl && event.keyCode == KeyEvent.KEYCODE_Y -> onMenu(MENU_REDO)
                ctrl && event.keyCode == KeyEvent.KEYCODE_R -> onMenu(MENU_RUN)
                event.keyCode == KeyEvent.KEYCODE_F5 -> onMenu(MENU_RUN)
                else -> false
            }
            if (handled) return true
        }
        return super.dispatchKeyEvent(event)
    }

    override fun onPause() {
        super.onPause()
        save()
    }

    private fun save() {
        if (!dirty) return
        store.write(name, editor.text.toString())
        dirty = false
        toolbar.title = name
    }

    private fun onMenu(id: Int): Boolean {
        when (id) {
            MENU_UNDO -> editor.undo()
            MENU_REDO -> editor.redo()
            MENU_SAVE -> {
                save()
                Toast.makeText(this, R.string.saved, Toast.LENGTH_SHORT).show()
            }
            MENU_RUN -> run()
            MENU_ERRORS -> showErrors()
            MENU_CONSOLE -> { save(); ToolsActivity.open(this, ToolsActivity.TAB_CONSOLE, null) }
            MENU_TERMINAL -> { save(); ToolsActivity.open(this, ToolsActivity.TAB_TERMINAL, null) }
            MENU_SHARE -> {
                val send = Intent(Intent.ACTION_SEND).setType("text/plain")
                    .putExtra(Intent.EXTRA_SUBJECT, name)
                    .putExtra(Intent.EXTRA_TEXT, editor.text.toString())
                startActivity(Intent.createChooser(send, getString(R.string.action_share)))
            }
            else -> return false
        }
        return true
    }

    private fun run() {
        save()
        if ((editor.language == Project.Kind.LUA)) {
            Toast.makeText(this, getString(R.string.lua_not_runnable, ScriptStore.baseName(name)), Toast.LENGTH_LONG).show()
            return
        }
        runCheck()
        val first = diagnostics.firstOrNull()
        if (first != null) {
            editor.goTo(first.line, first.col)
            Toast.makeText(this, getString(R.string.fix_errors_first, first.line, first.message), Toast.LENGTH_LONG).show()
            return
        }
        startActivity(Intent(this, GameActivity::class.java).putExtra(GameActivity.EXTRA_NAME, name))
    }

    private fun runCheck() {
        mainHandler.removeCallbacks(checkTask)
        val source = editor.text.toString()
        diagnostics = parseDiagnostics(if ((editor.language == Project.Kind.LUA)) NativeEngine.checkLua(source) else NativeEngine.check(source))
        editor.errorLines = diagnostics.map { it.line }.toSet()
        updateStatus()
    }

    private fun updateStatus() {
        val first = diagnostics.firstOrNull()
        if (first == null) {
            status.setTextColor(color(R.color.ok))
            status.text = getString(R.string.status_ok, cursorLine, cursorCol)
        } else {
            status.setTextColor(themeColor(androidx.appcompat.R.attr.colorError))
            status.text = if (diagnostics.size > 1) {
                getString(R.string.status_error_more, first.line, first.message, diagnostics.size - 1)
            } else {
                getString(R.string.status_error, first.line, first.message)
            }
        }
    }

    private fun onStatusClick() {
        when (diagnostics.size) {
            0 -> Unit
            1 -> diagnostics[0].let { editor.goTo(it.line, it.col) }
            else -> showErrors()
        }
    }

    private fun showErrors() {
        if (diagnostics.isEmpty()) {
            Toast.makeText(this, R.string.no_errors, Toast.LENGTH_SHORT).show()
            return
        }
        val items = diagnostics.map { getString(R.string.status_error, it.line, it.message) }.toTypedArray()
        MaterialAlertDialogBuilder(this)
            .setTitle(R.string.action_errors)
            .setItems(items) { _, which -> diagnostics[which].let { editor.goTo(it.line, it.col) } }
            .show()
    }

    /** Characters that are awkward on phone keyboards. */
    private fun symbolBar(): HorizontalScrollView {
        val row = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL }
        row.addView(barButton("⇥") { editor.insertAtCursor("  ") })
        for (symbol in SYMBOLS) row.addView(barButton(symbol) { editor.insertAtCursor(symbol) })
        return HorizontalScrollView(this).apply {
            setBackgroundColor(themeColor(com.google.android.material.R.attr.colorSurfaceContainer))
            isHorizontalScrollBarEnabled = false
            addView(row)
        }
    }

    companion object {
        const val EXTRA_NAME = "name"
        private val SYMBOLS = listOf(
            "?", ":", ">", "@", "^", "\"", "(", ")", "[", "]", "=", "!", "&", "|",
            "#", "`", "<", "+", "-", "*", "/", "%", ".", ",", "_",
        )
        private const val MENU_UNDO = 1
        private const val MENU_REDO = 2
        private const val MENU_RUN = 3
        private const val MENU_SAVE = 4
        private const val MENU_ERRORS = 5
        private const val MENU_SHARE = 6
        private const val MENU_CONSOLE = 7
        private const val MENU_TERMINAL = 8
    }
}
