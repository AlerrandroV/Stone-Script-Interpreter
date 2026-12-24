package io.github.alerrandrov.mindstone

import android.app.Activity
import android.content.Context
import android.content.Intent
import android.os.Bundle
import android.view.Gravity
import android.view.KeyEvent
import android.view.MenuItem
import android.view.View
import android.view.ViewGroup
import android.widget.FrameLayout
import android.widget.HorizontalScrollView
import android.widget.LinearLayout
import android.widget.TextView
import android.widget.Toast
import android.view.inputmethod.InputMethodManager
import androidx.activity.OnBackPressedCallback
import androidx.annotation.VisibleForTesting
import androidx.core.view.GravityCompat
import androidx.drawerlayout.widget.DrawerLayout
import androidx.lifecycle.ViewModel
import androidx.lifecycle.ViewModelProvider
import kotlin.math.min
import com.google.android.material.appbar.MaterialToolbar

/** Text that could not be saved, kept while the screen is made again (light and dark). */
class UnsavedText : ViewModel() {
    var texts: Map<String, String> = emptyMap()
}

/** A project: its files in tabs, checked while typing, and the game to run. */
class ProjectActivity : IdeActivity() {
    private lateinit var project: Project
    private lateinit var tabs: EditorTabs
    private lateinit var drawer: FileDrawer
    @VisibleForTesting
    internal lateinit var exporter: ProjectExporter
    private lateinit var drawerLayout: DrawerLayout
    private lateinit var toolbar: MaterialToolbar
    private lateinit var status: TextView
    private lateinit var symbols: View
    private lateinit var readOnlyNote: View
    private lateinit var empty: View
    private lateinit var unsaved: UnsavedText
    private var opened = false
    private var compact = false

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        project = intent.getStringExtra(EXTRA_PROJECT)?.let { ProjectStore.open(this).get(it) } ?: run {
            finish()
            return
        }

        val root = CompactColumn(this) {
            compact = it
            showBars()
        }.apply {
            setBackgroundColor(themeColor(com.google.android.material.R.attr.colorSurface))
        }
        toolbar = makeToolbar(project.name)
        toolbar.menu.apply {
            add(0, MENU_UNDO, 0, R.string.action_undo).setIcon(R.drawable.ic_undo)
                .setShowAsAction(MenuItem.SHOW_AS_ACTION_ALWAYS)
            add(0, MENU_REDO, 1, R.string.action_redo).setIcon(R.drawable.ic_redo)
                .setShowAsAction(MenuItem.SHOW_AS_ACTION_ALWAYS)
            add(0, MENU_RUN, 2, R.string.action_run).setIcon(R.drawable.ic_run)
                .setShowAsAction(MenuItem.SHOW_AS_ACTION_ALWAYS)
            add(0, MENU_BUILD, 3, R.string.action_build_game)
            add(0, MENU_VERSIONS, 3, R.string.versions)
            add(0, MENU_RUN_FILE, 3, R.string.action_run_file)
            add(0, MENU_SAVE, 4, R.string.action_save)
            add(0, MENU_ERRORS, 5, R.string.action_errors)
            add(0, MENU_SHARE, 6, R.string.action_share)
            add(0, MENU_CONSOLE, 7, R.string.action_console)
            add(0, MENU_TERMINAL, 8, R.string.action_terminal)
            add(0, MENU_EXPORT, 9, R.string.action_export_project)
        }
        toolbar.setOnMenuItemClickListener { onMenu(it.itemId) }
        toolbar.setNavigationIcon(R.drawable.ic_menu)
        toolbar.setNavigationContentDescription(R.string.files)
        toolbar.setNavigationOnClickListener { drawerLayout.openDrawer(GravityCompat.START) }
        root.addView(toolbar)

        tabs = EditorTabs(this, project)
        root.addView(tabs.bar)
        readOnlyNote = TextView(this).apply {
            setText(R.string.read_only_note)
            setPadding(dp(16), dp(8), dp(16), dp(8))
            setTextColor(themeColor(com.google.android.material.R.attr.colorOnSecondaryContainer))
            setBackgroundColor(themeColor(com.google.android.material.R.attr.colorSecondaryContainer))
        }
        root.addView(readOnlyNote)
        empty = TextView(this).apply {
            setText(R.string.no_open_files)
            gravity = Gravity.CENTER
            setPadding(dp(32), dp(32), dp(32), dp(32))
        }
        val middle = FrameLayout(this)
        middle.addView(tabs.content)
        middle.addView(empty)
        root.addView(middle, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f))
        symbols = symbolBar()
        root.addView(symbols)
        status = TextView(this).apply {
            textSize = 13f
            gravity = Gravity.CENTER_VERTICAL
            minHeight = dp(48)
            setPadding(dp(16), dp(6), dp(16), dp(6))
            setBackgroundColor(themeColor(com.google.android.material.R.attr.colorSurfaceContainer))
            setSingleLine()
            setOnClickListener { onStatusClick() }
        }
        root.addView(status)

        exporter = ProjectExporter(this)
        drawer = FileDrawer(this, project, tabs)
        drawer.onOpened = { drawerLayout.closeDrawer(GravityCompat.START) }
        drawerLayout = DrawerLayout(this)
        drawerLayout.addView(root)
        val width = min(dp(320), resources.displayMetrics.widthPixels - dp(56))
        drawerLayout.addView(drawer.view, DrawerLayout.LayoutParams(width, ViewGroup.LayoutParams.MATCH_PARENT, GravityCompat.START))
        // Added first, so an open drawer closes before this is asked.
        onBackPressedDispatcher.addCallback(this, object : OnBackPressedCallback(true) {
            override fun handleOnBackPressed() = leave()
        })
        val closeDrawer = object : OnBackPressedCallback(false) {
            override fun handleOnBackPressed() = drawerLayout.closeDrawer(GravityCompat.START)
        }
        onBackPressedDispatcher.addCallback(this, closeDrawer)
        drawerLayout.addDrawerListener(object : DrawerLayout.SimpleDrawerListener() {
            override fun onDrawerOpened(view: View) {
                closeDrawer.isEnabled = true
                currentFocus?.let {
                    (getSystemService(INPUT_METHOD_SERVICE) as InputMethodManager).hideSoftInputFromWindow(it.windowToken, 0)
                }
            }

            override fun onDrawerClosed(view: View) {
                closeDrawer.isEnabled = false
            }

            // Shows what the terminal did meanwhile, before the drawer is seen.
            override fun onDrawerStateChanged(state: Int) {
                if (state != DrawerLayout.STATE_IDLE && !drawerLayout.isDrawerVisible(GravityCompat.START)) drawer.refresh()
            }
        })
        // The drawer layout ignores padding, so what makes room for the system bars goes around it.
        val frame = FrameLayout(this)
        frame.setBackgroundColor(themeColor(com.google.android.material.R.attr.colorSurface))
        frame.addView(drawerLayout)
        setContentView(frame)
        fitSystemBars(frame, withIme = true)

        tabs.restore()
        unsaved = ViewModelProvider(this)[UnsavedText::class.java]
        tabs.restoreUnsaved(unsaved.texts)
        if (savedInstanceState == null) openRequested()
        opened = true
    }

    /** Another file, or another project, asked for from the terminal. */
    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        val same = ::project.isInitialized && intent.getStringExtra(EXTRA_PROJECT) == project.name
        if (!same && opened && !tabs.saveAll()) return
        setIntent(intent)
        if (same) openRequested() else recreateFor(intent)
    }

    private fun recreateFor(intent: Intent) {
        finish()
        startActivity(Intent(intent).setFlags(0))
    }

    private fun openRequested() {
        val rel = intent.getStringExtra(EXTRA_FILE) ?: return
        tabs.open(rel, intent.getIntExtra(EXTRA_LINE, 0))
    }

    override fun onResume() {
        super.onResume()
        if (!opened) return
        // Renamed or deleted from the terminal.
        if (!project.dir.isDirectory) return finish()
        tabs.reloadChanged()
        drawer.refresh()
    }

    override fun onPause() {
        super.onPause()
        if (!opened || !project.dir.isDirectory) return
        tabs.saveAll()
        unsaved.texts = tabs.unsaved()
    }

    private fun leave() {
        if (!project.dir.isDirectory || tabs.saveAll()) return finish()
        confirm(getString(R.string.leave_unsaved), getString(R.string.action_leave)) { finish() }
    }

    // Physical keyboard shortcuts.
    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        if (opened && event.action == KeyEvent.ACTION_DOWN && event.repeatCount == 0) {
            val ctrl = event.isCtrlPressed
            val handled = when {
                ctrl && event.keyCode == KeyEvent.KEYCODE_S -> onMenu(MENU_SAVE)
                ctrl && event.keyCode == KeyEvent.KEYCODE_Z && event.isShiftPressed -> onMenu(MENU_REDO)
                ctrl && event.keyCode == KeyEvent.KEYCODE_Z -> onMenu(MENU_UNDO)
                ctrl && event.keyCode == KeyEvent.KEYCODE_Y -> onMenu(MENU_REDO)
                ctrl && event.keyCode == KeyEvent.KEYCODE_R -> onMenu(MENU_RUN)
                ctrl && event.keyCode == KeyEvent.KEYCODE_W -> { tabs.closeActive(); true }
                event.keyCode == KeyEvent.KEYCODE_F5 -> onMenu(MENU_RUN)
                else -> false
            }
            if (handled) return true
        }
        return super.dispatchKeyEvent(event)
    }

    private fun onMenu(id: Int): Boolean {
        when (id) {
            MENU_UNDO -> tabs.activeEditor?.undo()
            MENU_REDO -> tabs.activeEditor?.redo()
            MENU_SAVE -> if (tabs.saveAll()) Toast.makeText(this, R.string.saved, Toast.LENGTH_SHORT).show()
            MENU_RUN -> runProject()
            MENU_RUN_FILE -> tabs.activeFile?.let { run(it) }
            MENU_ERRORS -> showErrors()
            MENU_CONSOLE -> openTools(ToolsActivity.TAB_CONSOLE)
            MENU_TERMINAL -> openTools(ToolsActivity.TAB_TERMINAL)
            MENU_SHARE -> shareText()
            MENU_BUILD -> if (tabs.saveAll()) BuildActivity.open(this, project.name)
            MENU_VERSIONS -> if (tabs.saveAll()) VersionsActivity.open(this, project.name)
            MENU_EXPORT -> if (tabs.saveAll()) exporter.start(project)
            else -> return false
        }
        return true
    }

    private fun openTools(tab: Int) {
        if (tabs.saveAll()) ToolsActivity.open(this, tab, project.name)
    }

    private fun shareText() {
        val rel = tabs.activeFile ?: return
        val send = Intent(Intent.ACTION_SEND).setType("text/plain")
            .putExtra(Intent.EXTRA_SUBJECT, rel.substringAfterLast('/'))
            .putExtra(Intent.EXTRA_TEXT, tabs.activeEditor?.text.toString())
        startActivity(Intent.createChooser(send, getString(R.string.action_share)))
    }

    /** Runs the project's main script, whichever file is open. */
    private fun runProject() {
        if (!tabs.saveAll()) return
        withMain(project) { run(it) }
    }

    /** Runs [rel] unless it, or the open file, has syntax errors: then goes to the first one. */
    private fun run(rel: String) {
        if (!tabs.saveAll()) return
        tabs.check()
        val inScript = parseDiagnostics(NativeEngine.check(project.read(rel))).firstOrNull()
        val first = if (inScript != null) {
            tabs.open(rel, inScript.line, inScript.col)
            inScript
        } else {
            tabs.diagnostics.firstOrNull()?.also { tabs.activeEditor?.goTo(it.line, it.col) }
        }
        if (first != null) {
            toast(getString(R.string.fix_errors_first, first.line, first.message))
            return
        }
        GameActivity.runFile(this, project.file(rel))
    }

    /** The visible file changed, or there is none. */
    fun tabsChanged() {
        val editing = tabs.activeFile != null
        empty.visibility = if (editing) View.GONE else View.VISIBLE
        readOnlyNote.visibility = if (tabs.activeIsReadOnly) View.VISIBLE else View.GONE
        showBars()
        toolbar.menu.apply {
            findItem(MENU_RUN_FILE).isVisible = tabs.activeKind == Project.Kind.STONE
            for (id in listOf(MENU_UNDO, MENU_REDO)) findItem(id).isEnabled = editing && !tabs.activeIsReadOnly
            for (id in listOf(MENU_SHARE, MENU_ERRORS)) findItem(id).isEnabled = editing
        }
        updateStatus()
    }

    private fun showBars() {
        val editing = tabs.activeFile != null
        fun View.show(yes: Boolean) { visibility = if (yes) View.VISIBLE else View.GONE }
        toolbar.show(!compact)
        tabs.bar.show(editing && !compact)
        symbols.show(editing && !tabs.activeIsReadOnly)
        status.show(editing && !compact)
    }

    fun updateStatus() {
        val editor = tabs.activeEditor ?: return
        val diagnostics = tabs.diagnostics
        val first = diagnostics.firstOrNull()
        if (first == null) {
            status.setTextColor(color(R.color.ok))
            status.text = getString(R.string.status_ok, editor.cursorLine, editor.cursorCol)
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
        when (tabs.diagnostics.size) {
            0 -> Unit
            1 -> tabs.diagnostics[0].let { tabs.activeEditor?.goTo(it.line, it.col) }
            else -> showErrors()
        }
    }

    private fun showErrors() {
        val diagnostics = tabs.diagnostics
        if (diagnostics.isEmpty()) {
            Toast.makeText(this, R.string.no_errors, Toast.LENGTH_SHORT).show()
            return
        }
        choose(getString(R.string.action_errors), diagnostics.map { getString(R.string.status_error, it.line, it.message) }) {
            tabs.activeEditor?.goTo(diagnostics[it].line, diagnostics[it].col)
        }
    }

    /** Characters that are awkward on phone keyboards. */
    private fun symbolBar(): HorizontalScrollView {
        val row = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL }
        row.addView(barButton("⇥") { tabs.activeEditor?.insertAtCursor("  ") })
        for (symbol in SYMBOLS) row.addView(barButton(symbol) { tabs.activeEditor?.insertAtCursor(symbol) })
        return HorizontalScrollView(this).apply {
            setBackgroundColor(themeColor(com.google.android.material.R.attr.colorSurfaceContainer))
            isHorizontalScrollBarEnabled = false
            addView(row)
        }
    }

    companion object {
        private const val EXTRA_PROJECT = "project"
        private const val EXTRA_FILE = "file"
        private const val EXTRA_LINE = "line"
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
        private const val MENU_RUN_FILE = 9
        private const val MENU_EXPORT = 10
        private const val MENU_BUILD = 11
        private const val MENU_VERSIONS = 12

        /** Opens a project, and a file of it; a project screen that is already open is used again. */
        fun open(context: Context, project: String, rel: String? = null, line: Int = 0) {
            val intent = Intent(context, ProjectActivity::class.java)
                .putExtra(EXTRA_PROJECT, project).putExtra(EXTRA_FILE, rel).putExtra(EXTRA_LINE, line)
                .addFlags(Intent.FLAG_ACTIVITY_CLEAR_TOP or Intent.FLAG_ACTIVITY_SINGLE_TOP)
            if (context !is Activity) intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
            context.startActivity(intent)
        }
    }
}
