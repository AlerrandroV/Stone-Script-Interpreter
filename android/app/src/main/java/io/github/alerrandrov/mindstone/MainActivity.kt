package io.github.alerrandrov.mindstone

import android.app.Activity
import android.app.AlertDialog
import android.content.Intent
import android.net.Uri
import android.os.Bundle
import android.provider.OpenableColumns
import android.text.format.DateFormat
import android.text.format.Formatter
import android.view.Gravity
import android.view.MenuItem
import android.view.View
import android.view.ViewGroup
import android.widget.BaseAdapter
import android.widget.EditText
import android.widget.LinearLayout
import android.widget.ListView
import android.widget.TextView
import android.widget.Toast
import java.io.File

/** The script list: create, import, open, run, rename, export, delete. */
class MainActivity : Activity() {
    private lateinit var store: ScriptStore
    private lateinit var adapter: ScriptAdapter
    private var exportName: String? = null

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        // An app made with `mindstone build` is just the game: no editor.
        if (GameActivity.hasBundledGame(this)) {
            startActivity(Intent(this, GameActivity::class.java).putExtra(GameActivity.EXTRA_BUNDLED, true))
            finish()
            return
        }
        store = ScriptStore(this)
        store.installExamples()

        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(color(R.color.background))
        }
        val toolbar = makeToolbar(getString(R.string.app_name))
        toolbar.menu.add(0, MENU_NEW, 0, R.string.action_new).setShowAsAction(MenuItem.SHOW_AS_ACTION_ALWAYS)
        toolbar.menu.add(0, MENU_IMPORT, 1, R.string.action_import).setShowAsAction(MenuItem.SHOW_AS_ACTION_IF_ROOM)
        toolbar.menu.add(0, MENU_NEW_LUA, 2, R.string.action_new_lua)
        toolbar.menu.add(0, MENU_CONSOLE, 2, R.string.action_console)
        toolbar.menu.add(0, MENU_TERMINAL, 3, R.string.action_terminal)
        toolbar.menu.add(0, MENU_ABOUT, 4, R.string.action_about)
        toolbar.setOnMenuItemClickListener { onMenu(it.itemId) }
        root.addView(toolbar)

        val list = ListView(this).apply {
            divider = null
            setPadding(0, dp(4), 0, dp(4))
            clipToPadding = false
        }
        adapter = ScriptAdapter()
        list.adapter = adapter
        val empty = TextView(this).apply {
            setText(R.string.empty_list)
            setTextColor(color(R.color.text_dim))
            gravity = Gravity.CENTER
            setPadding(dp(32), dp(32), dp(32), dp(32))
        }
        val frame = android.widget.FrameLayout(this)
        frame.addView(list)
        frame.addView(empty)
        list.emptyView = empty
        root.addView(frame, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f))

        list.setOnItemClickListener { _, _, position, _ -> openEditor(adapter.getItem(position).name) }
        list.setOnItemLongClickListener { _, _, position, _ ->
            showActions(adapter.getItem(position).name)
            true
        }
        setContentView(root)
        fitSystemBars(root, withIme = false)
    }

    override fun onResume() {
        super.onResume()
        if (isFinishing) return
        adapter.refresh()
    }

    private fun onMenu(id: Int): Boolean {
        when (id) {
            MENU_NEW -> askName(getString(R.string.dialog_new_title), store.uniqueBase("jogo")) { base ->
                store.create(base, ScriptStore.TEMPLATE)
                openEditor("$base.ss")
            }
            MENU_NEW_LUA -> askName(getString(R.string.dialog_new_lua_title), store.uniqueBase("modulo")) { base ->
                store.create(base, ScriptStore.luaTemplate(base), "lua")
                openEditor("$base.lua")
            }
            MENU_IMPORT -> startActivityForResult(
                Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*"),
                REQUEST_IMPORT,
            )
            MENU_ABOUT -> showAbout()
            MENU_CONSOLE -> ToolsActivity.open(this, ToolsActivity.TAB_CONSOLE)
            MENU_TERMINAL -> ToolsActivity.open(this, ToolsActivity.TAB_TERMINAL)
            else -> return false
        }
        return true
    }

    private fun openEditor(name: String) {
        startActivity(Intent(this, EditorActivity::class.java).putExtra(EditorActivity.EXTRA_NAME, name))
    }

    private fun showActions(name: String) {
        val labels = arrayOf(
            getString(R.string.action_run),
            getString(R.string.action_rename),
            getString(R.string.action_duplicate),
            getString(R.string.action_export),
            getString(R.string.action_share),
            getString(R.string.action_delete),
        )
        AlertDialog.Builder(this)
            .setTitle(name)
            .setItems(labels) { _, which ->
                when (which) {
                    0 -> if (ScriptStore.isLua(name)) {
                        Toast.makeText(this, getString(R.string.lua_not_runnable, ScriptStore.baseName(name)), Toast.LENGTH_LONG).show()
                    } else {
                        startActivity(Intent(this, GameActivity::class.java).putExtra(GameActivity.EXTRA_NAME, name))
                    }
                    1 -> askName(getString(R.string.dialog_rename_title), ScriptStore.baseName(name)) { base ->
                        store.rename(name, base)
                        adapter.refresh()
                    }
                    2 -> {
                        store.duplicate(name)
                        adapter.refresh()
                    }
                    3 -> {
                        exportName = name
                        startActivityForResult(
                            Intent(Intent.ACTION_CREATE_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE)
                                .setType("text/plain").putExtra(Intent.EXTRA_TITLE, name),
                            REQUEST_EXPORT,
                        )
                    }
                    4 -> {
                        val send = Intent(Intent.ACTION_SEND).setType("text/plain")
                            .putExtra(Intent.EXTRA_SUBJECT, name)
                            .putExtra(Intent.EXTRA_TEXT, store.read(name))
                        startActivity(Intent.createChooser(send, getString(R.string.action_share)))
                    }
                    5 -> AlertDialog.Builder(this)
                        .setMessage(getString(R.string.confirm_delete, name))
                        .setPositiveButton(R.string.action_delete) { _, _ ->
                            store.delete(name)
                            adapter.refresh()
                        }
                        .setNegativeButton(android.R.string.cancel, null)
                        .show()
                }
            }
            .show()
    }

    /** Asks for a script name and validates it before calling [onOk]. */
    private fun askName(title: String, initial: String, onOk: (String) -> Unit) {
        val input = EditText(this).apply {
            setText(initial)
            setSingleLine()
            selectAll()
        }
        val box = LinearLayout(this).apply {
            setPadding(dp(20), dp(8), dp(20), 0)
            addView(input, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT))
        }
        val dialog = AlertDialog.Builder(this)
            .setTitle(title)
            .setMessage(R.string.name_rules)
            .setView(box)
            .setPositiveButton(android.R.string.ok, null)
            .setNegativeButton(android.R.string.cancel, null)
            .create()
        dialog.setOnShowListener {
            dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener {
                val base = input.text.toString().trim().removeSuffix(".ss").removeSuffix(".lua")
                when {
                    !ScriptStore.isValidBase(base) -> input.error = getString(R.string.name_invalid)
                    base != initial && store.exists(base) -> input.error = getString(R.string.name_taken)
                    else -> {
                        dialog.dismiss()
                        onOk(base)
                    }
                }
            }
        }
        dialog.show()
    }

    private fun showAbout() {
        val version = packageManager.getPackageInfo(packageName, 0).versionName
        AlertDialog.Builder(this)
            .setTitle(R.string.app_name)
            .setMessage(getString(R.string.about_text, version))
            .setPositiveButton(android.R.string.ok, null)
            .show()
    }

    @Deprecated("Framework Activity API")
    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?) {
        super.onActivityResult(requestCode, resultCode, data)
        val uri = data?.data
        if (resultCode != RESULT_OK || uri == null) return
        try {
            when (requestCode) {
                REQUEST_IMPORT -> importFrom(uri)
                REQUEST_EXPORT -> exportName?.let { name ->
                    contentResolver.openOutputStream(uri)?.use { it.write(store.read(name).toByteArray()) }
                    Toast.makeText(this, R.string.exported, Toast.LENGTH_SHORT).show()
                }
            }
        } catch (e: Exception) {
            Toast.makeText(this, getString(R.string.io_error, e.message ?: ""), Toast.LENGTH_LONG).show()
        }
    }

    private fun importFrom(uri: Uri) {
        var displayName = "importado.ss"
        contentResolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { c ->
            if (c.moveToFirst()) c.getString(0)?.let { displayName = it }
        }
        val text = contentResolver.openInputStream(uri)?.use { it.readBytes().toString(Charsets.UTF_8) } ?: return
        val base = store.uniqueBase(ScriptStore.sanitize(displayName))
        val extension = if (ScriptStore.isLua(displayName)) "lua" else "ss"
        store.create(base, text, extension)
        adapter.refresh()
        openEditor("$base.$extension")
    }

    private inner class ScriptAdapter : BaseAdapter() {
        private var files: List<File> = emptyList()

        fun refresh() {
            files = store.list()
            notifyDataSetChanged()
        }

        override fun getCount() = files.size
        override fun getItem(position: Int) = files[position]
        override fun getItemId(position: Int) = position.toLong()

        override fun getView(position: Int, convertView: View?, parent: ViewGroup): View {
            val row = (convertView as? LinearLayout) ?: LinearLayout(this@MainActivity).apply {
                orientation = LinearLayout.VERTICAL
                setPadding(dp(20), dp(12), dp(20), dp(12))
                addView(TextView(context).apply {
                    textSize = 17f
                    setTextColor(color(R.color.text))
                    typeface = android.graphics.Typeface.MONOSPACE
                })
                addView(TextView(context).apply {
                    textSize = 13f
                    setTextColor(color(R.color.text_dim))
                })
            }
            val f = files[position]
            (row.getChildAt(0) as TextView).text = f.name
            val date = DateFormat.getMediumDateFormat(this@MainActivity).format(f.lastModified())
            (row.getChildAt(1) as TextView).text =
                getString(R.string.script_info, Formatter.formatShortFileSize(this@MainActivity, f.length()), date)
            return row
        }
    }

    companion object {
        private const val MENU_NEW = 1
        private const val MENU_IMPORT = 2
        private const val MENU_ABOUT = 3
        private const val MENU_CONSOLE = 4
        private const val MENU_TERMINAL = 5
        private const val MENU_NEW_LUA = 6
        private const val REQUEST_IMPORT = 10
        private const val REQUEST_EXPORT = 11
    }
}
