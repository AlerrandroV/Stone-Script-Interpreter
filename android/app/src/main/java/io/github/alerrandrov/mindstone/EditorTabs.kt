package io.github.alerrandrov.mindstone

import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.widget.FrameLayout
import android.widget.ImageButton
import android.widget.LinearLayout
import android.widget.TextView
import com.google.android.material.tabs.TabLayout

/**
 * The open files of a project, each with its own editor, so undo and the
 * cursor are kept while switching. Which files are open is remembered
 * between runs of the app.
 */
class EditorTabs(private val activity: ProjectActivity, private val project: Project) {
    private inner class Tab(var rel: String) {
        val editor = CodeEditor(activity)
        val title = TextView(activity)
        val close = ImageButton(activity)
        lateinit var view: TabLayout.Tab
        var dirty = false
        var diagnostics: List<Diagnostic> = emptyList()
        var stamp = 0L to 0L

        /** The file's text when it was last read or written. */
        var onDisk = ""
        var kind = Project.Kind.TEXT
        val readOnly get() = project.isReadOnly(rel)
    }

    val bar = TabLayout(activity).apply { tabMode = TabLayout.MODE_SCROLLABLE }
    val content = FrameLayout(activity)
    private val tabs = mutableListOf<Tab>()
    private var current: Tab? = null
    private val checkTask = Runnable { check() }

    val activeFile: String? get() = current?.rel
    val activeKind: Project.Kind? get() = current?.kind
    val activeEditor: CodeEditor? get() = current?.editor
    val activeIsReadOnly: Boolean get() = current?.readOnly == true
    val diagnostics: List<Diagnostic> get() = current?.diagnostics.orEmpty()

    init {
        bar.addOnTabSelectedListener(object : TabLayout.OnTabSelectedListener {
            override fun onTabSelected(view: TabLayout.Tab) = show(tabs.first { it.view === view })
            override fun onTabUnselected(view: TabLayout.Tab) {}
            override fun onTabReselected(view: TabLayout.Tab) {}
        })
    }

    /** Opens the files of the last time, or the main script. */
    fun restore() {
        val saved = ScreenMemory.tabs(activity).getString(project.name, "").orEmpty().lines()
        val files = saved.drop(1).filter { it.isNotEmpty() && project.file(it).isFile }
        files.forEach { open(it) }
        val active = saved.firstOrNull()?.takeIf { it in files } ?: project.main().takeIf { files.isEmpty() }
        if (active != null) open(active)
        activity.tabsChanged()
    }

    /** Shows the file, opening it if needed; with [line], puts the cursor there. */
    fun open(rel: String, line: Int = 0, col: Int = 0) {
        val tab = tabs.find { it.rel == rel } ?: add(rel) ?: return
        if (current !== tab) bar.selectTab(tab.view)
        if (line > 0) tab.editor.goTo(line, col)
    }

    private fun add(rel: String): Tab? {
        if (!project.file(rel).isFile) {
            activity.toast(activity.getString(R.string.file_missing, rel))
            return null
        }
        val kind = project.kind(rel)
        if (kind == Project.Kind.OTHER) {
            activity.toast(activity.getString(R.string.file_not_text, rel))
            return null
        }
        val tab = Tab(rel)
        tab.kind = kind
        tab.title.apply {
            maxLines = 1
            setTextAppearance(com.google.android.material.R.style.TextAppearance_Material3_TitleSmall)
        }
        tab.close.apply {
            setImageResource(R.drawable.ic_close)
            background = null
            setOnClickListener { close(tab) }
        }
        val row = LinearLayout(activity).apply {
            gravity = Gravity.CENTER_VERTICAL
            addView(tab.title)
            addView(tab.close, LinearLayout.LayoutParams(activity.dp(48), activity.dp(48)))
        }
        load(tab)
        tab.editor.visibility = View.GONE
        content.addView(tab.editor, FrameLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT))
        tab.editor.onContentChanged = {
            if (!tab.dirty) {
                tab.dirty = true
                retitle()
            }
            content.removeCallbacks(checkTask)
            content.postDelayed(checkTask, 500)
        }
        tab.editor.onCursorMoved = { _, _ -> if (current === tab) activity.updateStatus() }
        tab.view = bar.newTab().setCustomView(row)
        tabs.add(tab)
        // The first tab is selected (and shown) by the bar itself.
        bar.addTab(tab.view, tabs.size == 1)
        retitle()
        remember()
        return tab
    }

    private fun load(tab: Tab) {
        val file = project.file(tab.rel)
        tab.stamp = file.lastModified() to file.length()
        tab.editor.language = tab.kind
        tab.editor.readOnly = tab.readOnly
        tab.onDisk = project.read(tab.rel)
        tab.editor.load(tab.onDisk)
        tab.dirty = false
    }

    private fun show(tab: Tab) {
        check()  // what was typed just now, before leaving
        current = tab
        for (t in tabs) t.editor.visibility = if (t === tab) View.VISIBLE else View.GONE
        if (!tab.readOnly) tab.editor.requestFocus()
        check()
        remember()
        activity.tabsChanged()
    }

    private fun close(tab: Tab) {
        if (!save(tab)) {
            activity.confirm(activity.getString(R.string.close_unsaved, tab.rel), activity.getString(R.string.action_close)) { remove(tab) }
            return
        }
        remove(tab)
    }

    fun closeActive() {
        current?.let { close(it) }
    }

    private fun remove(tab: Tab) {
        if (current === tab) current = null
        tabs.remove(tab)
        content.removeView(tab.editor)
        bar.removeTab(tab.view)  // selects a neighbour, which calls show()
        retitle()
        remember()
        activity.tabsChanged()
    }

    /** Checks the visible file for syntax errors. */
    fun check() {
        content.removeCallbacks(checkTask)
        val tab = current ?: return
        val text = tab.editor.editableText.toString()
        tab.diagnostics = parseDiagnostics(
            when (tab.kind) {
                Project.Kind.STONE -> NativeTools.check(text)
                Project.Kind.LUA -> NativeTools.checkLua(text)
                else -> ""
            }
        )
        tab.editor.errorLines = tab.diagnostics.map { it.line }.toSet()
        activity.updateStatus()
    }

    /** False when a file could not be written; its tab still says so. */
    fun saveAll(): Boolean = tabs.map { save(it) }.all { it }

    private fun save(tab: Tab): Boolean {
        if (!tab.dirty) return true
        val text = tab.editor.editableText.toString()
        try {
            project.write(tab.rel, text)
        } catch (e: ProjectException) {
            activity.toast(e.message.orEmpty())
            return false
        }
        val file = project.file(tab.rel)
        tab.stamp = file.lastModified() to file.length()
        tab.onDisk = text
        tab.dirty = false
        retitle()
        return true
    }

    /** What is only on the screen: file to text. */
    fun unsaved(): Map<String, String> = tabs.filter { it.dirty }.associate { it.rel to it.editor.editableText.toString() }

    /** Puts back what [unsaved] gave to the screen that this one replaces. */
    fun restoreUnsaved(texts: Map<String, String>) {
        val active = activeFile
        for ((rel, text) in texts) {
            open(rel)
            val tab = tabs.find { it.rel == rel } ?: continue
            tab.editor.load(text)
            tab.dirty = true
        }
        retitle()
        active?.let { open(it) }
        check()
    }

    /** A file or folder has a new path. */
    fun renamed(oldRel: String, newRel: String) {
        for (tab in tabs) {
            if (tab.rel != oldRel && !tab.rel.startsWith("$oldRel/")) continue
            tab.rel = newRel + tab.rel.removePrefix(oldRel)
            val kind = project.kind(tab.rel)
            if (kind != tab.kind && kind != Project.Kind.OTHER) {
                tab.kind = kind
                tab.editor.language = kind
            }
        }
        retitle()
        remember()
        check()
        activity.tabsChanged()
    }

    /** A file or folder is gone: its tabs close without saving. */
    fun deleted(rel: String) =
        tabs.filter { it.rel == rel || it.rel.startsWith("$rel/") }.forEach { remove(it) }

    /** Takes in what the terminal or the package manager changed. Text not saved yet always stays. */
    fun reloadChanged() {
        for (tab in tabs.filter { !it.dirty }) {
            val file = project.file(tab.rel)
            when {
                !file.isFile || project.kind(tab.rel) == Project.Kind.OTHER -> {
                    remove(tab)
                    activity.toast(activity.getString(R.string.file_was_deleted, tab.rel))
                }
                // Android 7 tells the time in seconds: going back to another version may keep both time and size.
                tab.stamp != file.lastModified() to file.length() || tab.onDisk != project.read(tab.rel) -> {
                    val cursor = tab.editor.selectionStart
                    load(tab)
                    tab.editor.setSelection(cursor.coerceIn(0, tab.editor.editableText.length))
                }
            }
        }
        check()
    }

    private fun retitle() {
        for (tab in tabs) {
            val name = tab.rel.substringAfterLast('/')
            // Two files with the same name show their folders.
            val label = if (tabs.count { it.rel.substringAfterLast('/') == name } > 1) tab.rel else name
            tab.title.text = if (tab.dirty) "$label •" else label
            tab.close.contentDescription = activity.getString(R.string.close_file, label)
        }
    }

    private fun remember() = ScreenMemory.tabs(activity).edit()
        .putString(project.name, (listOf(current?.rel ?: "") + tabs.map { it.rel }).joinToString("\n")).apply()
}
