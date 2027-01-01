package io.github.alerrandrov.mindstone

import android.net.Uri
import android.os.Bundle
import android.text.format.DateUtils
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.TextView
import androidx.activity.result.contract.ActivityResultContracts
import androidx.annotation.VisibleForTesting
import androidx.recyclerview.widget.LinearLayoutManager
import androidx.recyclerview.widget.RecyclerView
import com.google.android.material.button.MaterialButton
import com.google.android.material.card.MaterialCardView
import com.google.android.material.dialog.MaterialAlertDialogBuilder
import com.google.android.material.floatingactionbutton.ExtendedFloatingActionButton
import kotlin.concurrent.thread
import com.google.android.material.R as MaterialR

/** The projects: create, import, open, run, rename, duplicate, export, delete. */
class MainActivity : IdeActivity() {
    private class Item(val project: Project, val files: Int, val modified: Long)

    private lateinit var store: ProjectStore
    private lateinit var exporter: ProjectExporter
    private lateinit var keys: KeyCopies
    private lateinit var empty: View
    private val adapter = Adapter()
    private var items: List<Item> = emptyList()
    private var loading = 0

    private val pickImport = registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        if (uri != null) importFrom(uri)
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        store = ProjectStore.open(this)
        exporter = ProjectExporter(this)
        keys = KeyCopies(this) {}

        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(themeColor(MaterialR.attr.colorSurface))
        }
        val toolbar = makeToolbar(getString(R.string.projects))
        toolbar.menu.add(0, MENU_IMPORT, 0, R.string.action_import_project)
        toolbar.menu.add(0, MENU_DOWNLOAD, 0, R.string.action_download_github)
        toolbar.menu.add(0, MENU_EXAMPLES, 0, R.string.action_examples)
        toolbar.menu.add(0, MENU_TERMINAL, 1, R.string.action_terminal)
        toolbar.menu.add(0, MENU_CONSOLE, 2, R.string.action_console)
        toolbar.menu.add(0, MENU_KEY, 3, R.string.signing_key)
        toolbar.menu.add(0, MENU_ABOUT, 4, R.string.action_about)
        toolbar.setOnMenuItemClickListener { onMenu(it.itemId) }
        root.addView(toolbar)

        val list = RecyclerView(this).apply {
            layoutManager = LinearLayoutManager(this@MainActivity)
            adapter = this@MainActivity.adapter
            setPadding(dp(16), dp(8), dp(16), dp(96))  // the last card stays clear of the button
            clipToPadding = false
        }
        empty = emptyView()
        val create = ExtendedFloatingActionButton(this).apply {
            setText(R.string.action_new_project)
            setIconResource(R.drawable.ic_add)
            setOnClickListener { newProject() }
        }
        val frame = FrameLayout(this)
        frame.addView(list)
        frame.addView(empty)
        frame.addView(create, FrameLayout.LayoutParams(
            ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT, Gravity.BOTTOM or Gravity.END,
        ).apply { setMargins(dp(16), dp(16), dp(16), dp(16)) })
        root.addView(frame, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f))
        setContentView(root)
        fitSystemBars(root, withIme = false)
    }

    private fun emptyView() = LinearLayout(this).apply {
        orientation = LinearLayout.VERTICAL
        gravity = Gravity.CENTER
        setPadding(dp(32), dp(32), dp(32), dp(96))
        visibility = View.GONE
        addView(TextView(context).apply {
            setText(R.string.no_projects)
            setTextColor(themeColor(MaterialR.attr.colorOnSurfaceVariant))
            gravity = Gravity.CENTER
        })
        addView(MaterialButton(context, null, MaterialR.attr.materialButtonOutlinedStyle).apply {
            setText(R.string.action_import)
            setOnClickListener { pickImport() }
        }, LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply { topMargin = dp(16) })
    }

    override fun onResume() {
        super.onResume()
        if (!isFinishing) refresh()
    }

    /** Reads the projects off the main thread: they may have thousands of files. */
    private fun refresh() {
        val turn = ++loading
        thread(name = "mindstone-list") {
            val list = store.list().map { Item(it, it.fileCount(), it.lastModified()) }
            runOnUiThread {
                if (turn != loading) return@runOnUiThread
                items = list
                empty.visibility = if (list.isEmpty()) View.VISIBLE else View.GONE
                @Suppress("NotifyDataSetChanged")
                adapter.notifyDataSetChanged()
            }
        }
    }

    private fun onMenu(id: Int): Boolean {
        when (id) {
            MENU_IMPORT -> pickImport()
            MENU_DOWNLOAD -> CloneActivity.open(this)
            MENU_EXAMPLES -> pickExample()
            MENU_ABOUT -> showAbout()
            MENU_KEY -> keys.show()
            MENU_CONSOLE -> ToolsActivity.open(this, ToolsActivity.TAB_CONSOLE, null)
            MENU_TERMINAL -> ToolsActivity.open(this, ToolsActivity.TAB_TERMINAL, null)
            else -> return false
        }
        return true
    }

    private fun pickImport() = pickImport.launch(arrayOf("*/*"))

    private fun newProject() =
        askName(getString(R.string.action_new_project), store.uniqueName("Meu jogo"), getString(R.string.project_name)) { name ->
            ProjectActivity.open(this, store.create(name, Templates.GAME).name)
        }

    /** The examples of this version: an update of the app does not touch the projects made from older ones. */
    private fun pickExample() {
        val names = ProjectStore.examples(this)
        choose(getString(R.string.action_examples), names) { i ->
            inBackground({ store.createExample(this, names[i]) }) { project ->
                refresh()
                ProjectActivity.open(this, project.name)
            }
        }
    }

    private fun showActions(project: Project) {
        val actions = listOf<Pair<Int, () -> Unit>>(
            R.string.action_run to { withMain(project) { GameActivity.runFile(this, project.file(it)) } },
            R.string.action_build_game to { BuildActivity.open(this, project.name) },
            R.string.versions to { VersionsActivity.open(this, project.name) },
            R.string.action_rename to { rename(project) },
            R.string.action_duplicate to { inBackground({ store.duplicate(project) }) { refresh() } },
            R.string.action_export_zip to { exporter.start(project) },
            R.string.action_delete to { delete(project) },
        )
        choose(project.name, actions.map { getString(it.first) }) { actions[it].second() }
    }

    private fun rename(project: Project) =
        askName(getString(R.string.action_rename), project.name, getString(R.string.project_name)) { name ->
            val renamed = store.rename(project, name)
            if (renamed.name != project.name) {
                ConsoleSession.leave(project)
                ShellSession.leave(project)
                LinuxTerminal.leave(project)
                Builds.forget(project.name)
            }
            ScreenMemory.renamed(this, project.name, renamed.name)
            refresh()
        }

    private fun delete(project: Project) =
        confirm(getString(R.string.confirm_delete_project, project.name), getString(R.string.action_delete)) {
            ConsoleSession.leave(project)
            ShellSession.leave(project)
            LinuxTerminal.leave(project)
            Builds.forget(project.name)
            inBackground({ store.delete(project) }) {
                ScreenMemory.deleted(this, project.name)
                refresh()
            }
        }

    private fun showAbout() {
        val version = packageManager.getPackageInfo(packageName, 0).versionName
        MaterialAlertDialogBuilder(this)
            .setTitle(R.string.app_name)
            .setMessage(getString(R.string.about_text, version))
            .setPositiveButton(android.R.string.ok, null)
            .show()
    }

    /** A project's zip, or a single script, which becomes a project's main file. */
    @VisibleForTesting
    fun importFrom(uri: Uri) = inBackground({
        val name = displayName(uri, uri.lastPathSegment ?: "importado.ss")
        val input = contentResolver.openInputStream(uri) ?: throw ProjectException(getString(R.string.cannot_read))
        input.use { if (name.endsWith(".zip", ignoreCase = true)) ProjectZip.import(store, it, name) else store.importScript(name, it) }
    }) { project ->
        refresh()
        ProjectActivity.open(this, project.name)
    }

    private inner class Holder(val card: MaterialCardView) : RecyclerView.ViewHolder(card) {
        val name = TextView(card.context)
        val info = TextView(card.context)

        init {
            card.layoutParams = RecyclerView.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT)
                .apply { setMargins(0, dp(4), 0, dp(4)) }
            val box = LinearLayout(card.context).apply {
                orientation = LinearLayout.VERTICAL
                setPadding(dp(16), dp(16), dp(16), dp(16))
            }
            name.setTextAppearance(MaterialR.style.TextAppearance_Material3_TitleMedium)
            info.setTextAppearance(MaterialR.style.TextAppearance_Material3_BodyMedium)
            info.setTextColor(themeColor(MaterialR.attr.colorOnSurfaceVariant))
            box.addView(name)
            box.addView(info)
            card.addView(box)
        }
    }

    private inner class Adapter : RecyclerView.Adapter<Holder>() {
        override fun getItemCount() = items.size

        override fun onCreateViewHolder(parent: ViewGroup, viewType: Int) =
            Holder(MaterialCardView(parent.context, null, MaterialR.attr.materialCardViewFilledStyle))

        override fun onBindViewHolder(holder: Holder, position: Int) {
            val item = items[position]
            holder.name.text = item.project.name
            val day = DateUtils.getRelativeTimeSpanString(item.modified, System.currentTimeMillis(), DateUtils.DAY_IN_MILLIS)
            holder.info.text = resources.getQuantityString(R.plurals.project_info, item.files, item.files, day)
            holder.card.setOnClickListener { ProjectActivity.open(this@MainActivity, item.project.name) }
            holder.card.setOnLongClickListener { showActions(item.project); true }
        }
    }

    private companion object {
        const val MENU_IMPORT = 1
        const val MENU_ABOUT = 2
        const val MENU_CONSOLE = 3
        const val MENU_TERMINAL = 4
        const val MENU_KEY = 5
        const val MENU_DOWNLOAD = 6
        const val MENU_EXAMPLES = 7
    }
}
