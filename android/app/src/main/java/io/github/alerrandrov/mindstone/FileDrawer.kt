package io.github.alerrandrov.mindstone

import android.content.Intent
import android.net.Uri
import android.os.Bundle
import android.text.TextUtils
import android.util.TypedValue
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.widget.ImageButton
import android.widget.ImageView
import android.widget.LinearLayout
import android.widget.TextView
import androidx.activity.result.contract.ActivityResultContracts
import androidx.core.content.FileProvider
import androidx.recyclerview.widget.LinearLayoutManager
import androidx.recyclerview.widget.RecyclerView
import com.google.android.material.R as MaterialR

/** The project's files, as a tree in the drawer beside the editor. Holding an item shows what can be done with it. */
class FileDrawer(
    private val activity: ProjectActivity,
    private val project: Project,
    private val tabs: EditorTabs,
) {
    private class Row(val node: Project.Node, val depth: Int)

    val view = LinearLayout(activity)
    /** A file was chosen: the drawer can close. */
    var onOpened: () -> Unit = {}

    private val adapter = Adapter()
    private var rows: List<Row> = emptyList()
    private var main: String? = null
    private val prefs = ScreenMemory.folders(activity)
    private val expanded = prefs.getStringSet(project.name, emptySet()).orEmpty().toMutableSet()

    // The system's file screens may outlive this one: remember what was asked.
    private var copying: String? =
        activity.savedStateRegistry.consumeRestoredStateForKey(STATE)?.getString(STATE_COPYING)

    private val pickImport = activity.registerForActivityResult(ActivityResultContracts.OpenMultipleDocuments()) { uris ->
        if (uris.isNotEmpty()) importAll(uris)
    }
    private val pickCopy = activity.registerForActivityResult(ActivityResultContracts.CreateDocument("application/octet-stream")) { uri ->
        val rel = copying
        copying = null
        if (uri != null && rel != null) copyTo(rel, uri)
    }

    init {
        activity.savedStateRegistry.registerSavedStateProvider(STATE) { Bundle().apply { putString(STATE_COPYING, copying) } }
        view.orientation = LinearLayout.VERTICAL
        view.setBackgroundColor(activity.themeColor(MaterialR.attr.colorSurfaceContainerLow))
        view.isClickable = true  // touches must not reach the editor below
        val header = LinearLayout(activity).apply {
            gravity = Gravity.CENTER_VERTICAL
            setPadding(activity.dp(16), activity.dp(8), activity.dp(4), activity.dp(8))
        }
        header.addView(TextView(activity).apply {
            setText(R.string.files)
            setTextAppearance(MaterialR.style.TextAppearance_Material3_TitleMedium)
        }, LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f))
        header.addView(button(R.drawable.ic_new_file, R.string.action_new_file) { newFile("") })
        header.addView(button(R.drawable.ic_new_folder, R.string.action_new_folder) { newFolder("") })
        header.addView(button(R.drawable.ic_import, R.string.action_import_file) { pickImport.launch(arrayOf("*/*")) })
        view.addView(header)
        view.addView(RecyclerView(activity).apply {
            layoutManager = LinearLayoutManager(activity)
            adapter = this@FileDrawer.adapter
        }, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f))
        refresh()
    }

    private fun button(icon: Int, label: Int, onClick: () -> Unit) = ImageButton(activity).apply {
        setImageResource(icon)
        setBackgroundResource(activity.themeResource(android.R.attr.selectableItemBackgroundBorderless))
        contentDescription = activity.getString(label)
        layoutParams = LinearLayout.LayoutParams(activity.dp(48), activity.dp(48))
        setOnClickListener { onClick() }
    }

    /** Reads the folder again. */
    fun refresh() {
        main = project.main()
        val list = mutableListOf<Row>()
        fun add(nodes: List<Project.Node>, depth: Int) {
            for (n in nodes) {
                list.add(Row(n, depth))
                if (n.isDir && n.rel in expanded) add(n.children, depth + 1)
            }
        }
        add(project.tree(), 0)
        rows = list
        @Suppress("NotifyDataSetChanged")
        adapter.notifyDataSetChanged()
    }

    private fun expand(folder: String, open: Boolean = true) {
        if (folder.isNotEmpty()) {
            if (open) expanded.add(folder) else expanded.remove(folder)
            prefs.edit().putStringSet(project.name, expanded.toSet()).apply()
        }
        refresh()
    }

    // --------------------------------------------------------------- actions

    private fun click(node: Project.Node) {
        if (node.isDir) return expand(node.rel, node.rel !in expanded)
        if (project.kind(node.rel) != Project.Kind.OTHER) return openFile(node.rel)
        com.google.android.material.dialog.MaterialAlertDialogBuilder(activity)
            .setMessage(activity.getString(R.string.file_not_text, node.name))
            .setPositiveButton(R.string.action_share) { _, _ -> share(node.rel) }
            .setNegativeButton(android.R.string.cancel, null)
            .show()
    }

    private fun openFile(rel: String) {
        tabs.open(rel)
        onOpened()
    }

    private fun showActions(node: Project.Node) {
        val rel = node.rel
        val fixed = project.isReadOnly(rel)
        val actions = buildList {
            fun action(label: Int, run: () -> Unit) = add(activity.getString(label) to run)
            if (node.isDir && !fixed) {
                action(R.string.action_new_file_here) { newFile(rel) }
                action(R.string.action_new_folder_here) { newFolder(rel) }
            }
            if (!fixed) {
                action(R.string.action_rename) { rename(node) }
                action(R.string.action_move) { move(node) }
            }
            if (!node.isDir) {
                if (!fixed) action(R.string.action_duplicate) { change { project.duplicate(rel) } }
                if (!fixed && Project.isStone(node.name) && rel != main) {
                    action(R.string.action_set_main) { change { project.setMain(rel) } }
                }
                action(R.string.action_export) {
                    copying = rel
                    pickCopy.launch(node.name)
                }
            }
            if (!fixed) action(R.string.action_delete) { delete(node) }
        }
        if (actions.isEmpty()) return activity.toast(activity.getString(R.string.read_only_note))
        activity.choose(rel, actions.map { it.first }) { actions[it].second() }
    }

    /** Saves the open files, changes something in the project and shows the result. */
    private fun change(work: () -> Unit) = activity.reporting {
        if (tabs.saveAll()) work()
        refresh()
    }

    private fun newFile(folder: String) {
        val kinds = listOf(R.string.new_stone, R.string.new_lua, R.string.new_other).map { activity.getString(it) }
        activity.choose(activity.getString(R.string.action_new_file), kinds) { which ->
            val ext = listOf(".ss", ".lua", "")[which]
            val initial = project.freeName(folder, listOf("modulo.ss", "modulo.lua", "notas.txt")[which])
            activity.askName(kinds[which], initial, activity.getString(R.string.file_name)) { typed ->
                val name = if (ext.isEmpty() || typed.endsWith(ext, ignoreCase = true)) typed else typed + ext
                val rel = join(folder, name)
                val text = when {
                    Project.isLua(name) && Names.isValidFile(name) -> Templates.lua(rel)
                    which == 0 -> Templates.GAME
                    else -> ""
                }
                project.createFile(rel, text)
                expand(folder)
                openFile(rel)
            }
        }
    }

    private fun newFolder(parent: String) =
        activity.askName(activity.getString(R.string.action_new_folder), "", activity.getString(R.string.folder_name)) { name ->
            project.createFolder(join(parent, name))
            expand(parent)
        }

    private fun rename(node: Project.Node) =
        activity.askName(activity.getString(R.string.action_rename), node.name, activity.getString(R.string.new_name)) { name ->
            if (tabs.saveAll()) moved(node, project.rename(node.rel, name))
        }

    private fun move(node: Project.Node) {
        val parent = node.rel.substringBeforeLast('/', "")
        val folders = (listOf("") + project.folders())
            .filter { it != parent && it != node.rel && !it.startsWith(node.rel + "/") }
        if (folders.isEmpty()) return activity.toast(activity.getString(R.string.no_other_folder))
        val labels = folders.map { it.ifEmpty { activity.getString(R.string.project_folder) } }
        activity.choose(activity.getString(R.string.action_move), labels) { which ->
            activity.reporting {
                if (tabs.saveAll()) {
                    moved(node, project.move(node.rel, folders[which]))
                    expand(folders[which])
                }
            }
        }
    }

    private fun moved(node: Project.Node, to: String) {
        val from = node.rel
        if (from == to) return
        val open = expanded.filter { it == from || it.startsWith("$from/") }
        expanded.removeAll(open.toSet())
        expanded.addAll(open.map { to + it.removePrefix(from) })
        prefs.edit().putStringSet(project.name, expanded.toSet()).apply()
        tabs.renamed(from, to)
        refresh()
        if (node.isDir || Project.isStone(node.name) || Project.isLua(node.name)) {
            activity.toast(activity.getString(R.string.check_imports))
        }
    }

    private fun delete(node: Project.Node) {
        activity.confirm(activity.getString(R.string.confirm_delete, node.rel), activity.getString(R.string.action_delete)) {
            change {
                try {
                    project.delete(node.rel)
                } finally {
                    // Also when only part of a folder could be deleted.
                    if (!project.file(node.rel).exists()) tabs.deleted(node.rel) else tabs.reloadChanged()
                }
            }
        }
    }

    /** Pictures become scripts that draw them, if the user wants; anything else is copied. */
    internal fun importAll(uris: List<Uri>) {
        val resolver = activity.contentResolver
        if (!uris.all { ImageImport.isPicture(resolver.getType(it)) }) return copyAll(uris)
        activity.inBackground({
            runCatching { ImageImport.load(uris.map { uri -> activity.displayName(uri, "imagem") to { open(uri) } }) }
        }) { result ->
            val pictures = result.getOrNull()
            val problem = result.exceptionOrNull()
            if (problem is DifferentSizes) {
                activity.confirm(problem.message.orEmpty(), activity.getString(R.string.image_copy)) { copyAll(uris) }
            } else if (problem is Error) throw problem
            else if (pictures == null) copyAll(uris)  // a kind of picture that Android does not open
            else ImageDialog(activity, project, pictures, copy = { copyAll(uris) }) { refresh() }.show()
        }
    }

    private fun open(uri: Uri) =
        activity.contentResolver.openInputStream(uri) ?: throw ProjectException(activity.getString(R.string.cannot_read))

    private fun copyAll(uris: List<Uri>) {
        activity.inBackground({
            uris.map { uri -> open(uri).use { project.importFile("", activity.displayName(uri, "importado.ss"), it) } }
        }) { all ->
            refresh()
            all.singleOrNull()?.let { if (project.kind(it) != Project.Kind.OTHER) openFile(it) }
        }
    }

    private fun copyTo(rel: String, uri: Uri) {
        if (!tabs.saveAll()) return
        val resolver = activity.contentResolver
        activity.inBackground({
            val out = resolver.openOutputStream(uri, "wt") ?: throw ProjectException(activity.getString(R.string.cannot_write))
            out.use { o -> project.file(rel).inputStream().use { it.copyTo(o) } }
        }) { activity.toast(activity.getString(R.string.exported)) }
    }

    private fun share(rel: String) = activity.reporting {
        val file = project.file(rel)
        val uri = FileProvider.getUriForFile(activity, activity.packageName + ".files", file)
        val type = android.webkit.MimeTypeMap.getSingleton().getMimeTypeFromExtension(file.extension.lowercase())
        val send = Intent(Intent.ACTION_SEND).setType(type ?: "application/octet-stream")
            .putExtra(Intent.EXTRA_STREAM, uri)
            .addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
        send.clipData = android.content.ClipData.newRawUri(file.name, uri)  // carries the permission through the chooser
        activity.startActivity(Intent.createChooser(send, activity.getString(R.string.action_share)))
    }

    private fun join(folder: String, name: String) = if (folder.isEmpty()) name else "$folder/$name"

    // ------------------------------------------------------------------ rows

    private inner class Holder(row: LinearLayout) : RecyclerView.ViewHolder(row) {
        val icon = ImageView(activity)
        val name = TextView(activity)
        val mark = ImageView(activity)

        init {
            row.gravity = Gravity.CENTER_VERTICAL
            row.minimumHeight = activity.dp(48)
            row.setBackgroundResource(activity.themeResource(android.R.attr.selectableItemBackground))
            row.layoutParams = RecyclerView.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT)
            row.addView(icon)
            name.setTextSize(TypedValue.COMPLEX_UNIT_SP, 16f)
            name.setTextColor(activity.themeColor(MaterialR.attr.colorOnSurface))
            name.maxLines = 1
            name.ellipsize = TextUtils.TruncateAt.MIDDLE
            name.setPadding(activity.dp(12), 0, activity.dp(12), 0)
            row.addView(name, LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f))
            mark.setImageResource(R.drawable.ic_run)
            row.addView(mark)
        }
    }

    private inner class Adapter : RecyclerView.Adapter<Holder>() {
        override fun getItemCount() = rows.size

        override fun onCreateViewHolder(parent: ViewGroup, viewType: Int) = Holder(LinearLayout(activity))

        override fun onBindViewHolder(holder: Holder, position: Int) {
            val row = rows[position]
            val node = row.node
            val isMain = node.rel == main
            holder.name.text = node.name
            holder.mark.visibility = if (isMain) View.VISIBLE else View.GONE
            holder.icon.setImageResource(
                if (!node.isDir) R.drawable.ic_file
                else if (node.rel in expanded) R.drawable.ic_folder_open else R.drawable.ic_folder
            )
            holder.itemView.apply {
                setPaddingRelative(activity.dp(16 + 20 * row.depth), 0, activity.dp(16), 0)
                contentDescription = activity.getString(
                    if (node.isDir) R.string.folder_item else if (isMain) R.string.main_item else R.string.file_item, node.rel
                )
                setOnClickListener { click(node) }
                setOnLongClickListener { showActions(node); true }
            }
        }
    }

    private companion object {
        const val STATE = "file-drawer"
        const val STATE_COPYING = "copying"
    }
}
