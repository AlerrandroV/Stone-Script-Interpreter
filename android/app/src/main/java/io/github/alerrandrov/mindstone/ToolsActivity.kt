package io.github.alerrandrov.mindstone

import android.content.Context
import android.content.Intent
import android.os.Bundle
import android.view.KeyEvent
import android.view.View
import android.view.ViewGroup
import android.view.inputmethod.InputMethodManager
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.TextView
import androidx.activity.OnBackPressedCallback

/**
 * The console (StoneScript, line by line) and the terminal (the Android
 * shell plus `mindstone`), in two tabs. Both sessions live as long as the
 * app, so leaving this screen keeps them.
 */
class ToolsActivity : IdeActivity() {
    private lateinit var console: TermPanel
    private lateinit var terminal: TermPanel
    private lateinit var tabs: List<TextView>
    private var current = TAB_CONSOLE
    private val onPromptChanged: () -> Unit = { terminal.setPrompt(ShellSession.prompt()) }
    private val onSwitchToConsole: () -> Unit = { show(TAB_CONSOLE) }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val bars = mutableListOf<View>()
        val root = CompactColumn(this) { compact ->
            bars.forEach { it.visibility = if (compact) View.GONE else View.VISIBLE }
        }.apply {
            setBackgroundColor(themeColor(com.google.android.material.R.attr.colorSurface))
        }
        val toolbar = makeToolbar(getString(R.string.tools_title))
        toolbar.setNavigationIcon(R.drawable.ic_back)
        toolbar.setNavigationContentDescription(R.string.back)
        toolbar.setNavigationOnClickListener { onBackPressedDispatcher.onBackPressed() }
        onBackPressedDispatcher.addCallback(this, object : OnBackPressedCallback(true) {
            override fun handleOnBackPressed() {
                // In the editor, what is on the screen could be saved over the files that are coming.
                if (ShellSession.receiving) toast(getString(R.string.wait_or_stop)) else finish()
            }
        })
        root.addView(toolbar)

        val tabBar = LinearLayout(this).apply { setBackgroundColor(themeColor(com.google.android.material.R.attr.colorSurfaceContainer)) }
        tabs = listOf(R.string.tab_console, R.string.tab_terminal).mapIndexed { i, label ->
            barButton(getString(label)) { show(i) }.also {
                tabBar.addView(it, LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f))
            }
        }
        root.addView(tabBar)
        bars += listOf(toolbar, tabBar)

        console = TermPanel(this).apply {
            onSubmit = { line ->
                ConsoleSession.submit(this@ToolsActivity, line)
                setPrompt(ConsoleSession.prompt)
            }
            onCtrlKey = { code -> if (code == KeyEvent.KEYCODE_L) { ConsoleSession.transcript.clear(); true } else false }
            addKey(getString(R.string.key_clear)) { ConsoleSession.transcript.clear() }
            addKey(".help") { ConsoleSession.submit(this@ToolsActivity, ".help") }
            addKey(".vars") { ConsoleSession.submit(this@ToolsActivity, ".vars") }
            for (s in listOf("(", ")", "[", "]", "\"", "=", "?", ":", "@", ">")) addKey(s) { insert(s) }
        }
        terminal = TermPanel(this).apply {
            onSubmit = { line -> ShellSession.submit(this@ToolsActivity, line) }
            onCtrlKey = { code ->
                when (code) {
                    KeyEvent.KEYCODE_C -> { ShellSession.interrupt(this@ToolsActivity); true }
                    KeyEvent.KEYCODE_L -> { ShellSession.transcript.clear(); true }
                    else -> false
                }
            }
            addKey("^C") { ShellSession.interrupt(this@ToolsActivity) }
            addKey(getString(R.string.key_clear)) { ShellSession.transcript.clear() }
            for (s in listOf("ls", "cd ..", "mindstone ", "/", "-", "|", ">", "~", "*")) addKey(s.trim()) { insert(s) }
        }
        val content = FrameLayout(this)
        content.addView(console)
        content.addView(terminal)
        root.addView(content, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f))
        setContentView(root)
        fitSystemBars(root, withIme = true)

        val project = intent.getStringExtra(EXTRA_PROJECT)?.let { ProjectStore.open(this).get(it) }
        toolbar.subtitle = project?.name
        ConsoleSession.ensure(this, project)
        ShellSession.ensure(this, project)
        console.bind(ConsoleSession.transcript, ConsoleSession.history)
        terminal.bind(ShellSession.transcript, ShellSession.history)
        console.setPrompt(ConsoleSession.prompt)
        terminal.setPrompt(ShellSession.prompt())
        ShellSession.onPromptChanged = onPromptChanged
        ShellSession.onSwitchToConsole = onSwitchToConsole

        show(savedInstanceState?.getInt(STATE_TAB) ?: intent.getIntExtra(EXTRA_TAB, TAB_CONSOLE))
    }

    override fun onSaveInstanceState(outState: Bundle) {
        super.onSaveInstanceState(outState)
        outState.putInt(STATE_TAB, current)
    }

    override fun onResume() {
        super.onResume()
        ShellSession.seeSharedFiles(this)
    }

    override fun onDestroy() {
        super.onDestroy()
        console.unbind()
        terminal.unbind()
        // A newer tools screen may be using the sessions already.
        if (ShellSession.onPromptChanged === onPromptChanged) ShellSession.onPromptChanged = null
        if (ShellSession.onSwitchToConsole === onSwitchToConsole) ShellSession.onSwitchToConsole = null
    }

    private fun show(tab: Int) {
        current = tab
        console.visibility = if (tab == TAB_CONSOLE) View.VISIBLE else View.GONE
        terminal.visibility = if (tab == TAB_TERMINAL) View.VISIBLE else View.GONE
        tabs.forEachIndexed { i, t -> t.setTextColor(themeColor(if (i == tab) androidx.appcompat.R.attr.colorPrimary else com.google.android.material.R.attr.colorOnSurfaceVariant)) }
        val panel = if (tab == TAB_CONSOLE) console else terminal
        panel.input.requestFocus()
        (getSystemService(Context.INPUT_METHOD_SERVICE) as InputMethodManager)
            .showSoftInput(panel.input, InputMethodManager.SHOW_IMPLICIT)
    }

    companion object {
        const val TAB_CONSOLE = 0
        const val TAB_TERMINAL = 1
        private const val EXTRA_TAB = "tab"
        private const val EXTRA_PROJECT = "project"
        private const val STATE_TAB = "tab"

        /** Opens in the project's folder; without one, where the projects are. */
        fun open(context: Context, tab: Int, project: String?) {
            context.startActivity(
                Intent(context, ToolsActivity::class.java).putExtra(EXTRA_TAB, tab).putExtra(EXTRA_PROJECT, project)
            )
        }
    }
}
