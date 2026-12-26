package io.github.alerrandrov.mindstone

import android.content.Context
import android.content.Intent
import android.graphics.Typeface
import android.os.Bundle
import android.text.format.DateUtils
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.widget.LinearLayout
import android.widget.TextView
import androidx.activity.OnBackPressedCallback
import androidx.recyclerview.widget.LinearLayoutManager
import androidx.recyclerview.widget.RecyclerView
import com.google.android.material.button.MaterialButton
import com.google.android.material.progressindicator.LinearProgressIndicator
import kotlin.concurrent.thread
import com.google.android.material.R as MaterialR

/**
 * One change, line by line: what a file has that is not in a version yet,
 * or what a version did to it. Without a file, the version itself: its
 * text and its files.
 */
class ChangeActivity : IdeActivity() {
    private lateinit var versions: Versions
    private lateinit var progress: View
    private lateinit var header: LinearLayout
    private lateinit var note: TextView
    private var action: View? = null
    private var version: GitVersion? = null
    private var change: GitChange? = null

    /** Between here and GitHub, instead of between versions. */
    private var compares = false

    private var files: List<GitChange> = emptyList()
    private var lines: List<GitLine> = emptyList()
    private val adapter = Adapter()

    /** In the editor, what is on the screen could be saved over the files that are coming back. */
    private val stay = object : OnBackPressedCallback(false) {
        override fun handleOnBackPressed() = toast(getString(R.string.please_wait))
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val store = ProjectStore.open(this)
        val project = intent.getStringExtra(EXTRA_PROJECT)?.let { store.get(it) }
        version = intent.getStringArrayExtra(EXTRA_VERSION)?.let {
            GitVersion(it[0], it[1], it[2], it[3], it[4].toLong(), it[5].toInt())
        }
        change = intent.getStringExtra(EXTRA_PATH)?.let { GitChange(intent.getCharExtra(EXTRA_KIND, 'M'), it) }
        compares = intent.getBooleanExtra(EXTRA_COMPARE, false)
        if (project == null || (version == null && change == null)) return finish()
        versions = Versions(store, project)

        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(themeColor(MaterialR.attr.colorSurface))
        }
        root.addView(makeBackToolbar(change?.path?.substringAfterLast('/') ?: getString(R.string.version)).apply {
            setNavigationOnClickListener { onBackPressedDispatcher.onBackPressed() }
        })
        onBackPressedDispatcher.addCallback(this, stay)
        progress = LinearProgressIndicator(this).apply {
            isIndeterminate = true
            contentDescription = getString(R.string.please_wait)
        }
        root.addView(progress, wide())
        header = makeHeader()
        root.addView(RecyclerView(this).apply {
            layoutManager = LinearLayoutManager(context)
            adapter = this@ChangeActivity.adapter
            setPadding(0, 0, 0, dp(32))
            clipToPadding = false
        }, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f))
        setContentView(root)
        fitSystemBars(root, withIme = false)
        load()
    }

    private fun makeHeader() = LinearLayout(this).apply {
        orientation = LinearLayout.VERTICAL
        setPadding(dp(16), dp(8), dp(16), dp(8))
        val file = change
        val old = version
        if (file != null) {
            addView(ChangeView(context).apply { show(file) }, wide())
            if (compares) addView(label(MaterialR.style.TextAppearance_Material3_BodyMedium).apply { setText(R.string.compare_note) }, wide())
            else if (old == null) {
                action = MaterialButton(context, null, MaterialR.attr.materialButtonOutlinedStyle).apply {
                    setText(if (file.kind == 'N') R.string.action_delete_file else R.string.action_discard)
                    setOnClickListener { askToDiscard(file) }
                }
            }
        } else if (old != null) {
            addView(label(MaterialR.style.TextAppearance_Material3_BodyLarge).apply {
                text = old.message
                setTextIsSelectable(true)
            }, wide())
            addView(label(MaterialR.style.TextAppearance_Material3_BodyMedium).apply {
                val time = DateUtils.formatDateTime(context, old.time * 1000,
                    DateUtils.FORMAT_SHOW_DATE or DateUtils.FORMAT_SHOW_YEAR or DateUtils.FORMAT_SHOW_TIME)
                text = getString(R.string.version_details, old.author, old.email, time)
                setTextColor(themeColor(MaterialR.attr.colorOnSurfaceVariant))
            }, wide(top = 8))
            action = MaterialButton(context).apply {
                setText(R.string.action_go_back)
                setOnClickListener { askToGoBack(old) }
            }
        }
        action?.let { addView(it, wide(top = 8)) }
        note = label(MaterialR.style.TextAppearance_Material3_BodyMedium).apply { visibility = View.GONE }
        addView(note, wide(top = 8))
    }

    override fun onResume() {
        super.onResume()
        if (isFinishing) return
        if (!versions.project.dir.isDirectory) return finish()
        VersionWork.onChange = { workEnded() }
        workEnded()
    }

    override fun onPause() {
        super.onPause()
        VersionWork.onChange = null
    }

    private fun workEnded() {
        val outcome = VersionWork.takeOutcome(versions.project, saves = false)
        if (outcome != null && outcome.problem == null) return finish()
        outcome?.problem?.let { explain(it) }
        showWork()
    }

    private fun showWork() {
        stay.isEnabled = VersionWork.running
        action?.isEnabled = !VersionWork.running
        progress.visibility = if (VersionWork.running) View.VISIBLE else View.INVISIBLE
    }

    private fun load() {
        val file = change
        val old = version
        thread(name = "mindstone-change") {
            var diff: GitDiff? = null
            var list = emptyList<GitChange>()
            val problem = try {
                if (file != null && compares) diff = Remotes(ProjectStore.open(this), GitHub.of(this)).compare(versions.project, file.path)
                else if (file != null) diff = versions.diff(old?.id, file.path) else list = versions.changesOf(old!!.id)
                null
            } catch (e: Exception) {
                e.message ?: e.toString()
            }
            runOnUiThread {
                if (isDestroyed) return@runOnUiThread
                files = list
                lines = diff?.lines.orEmpty()
                note.text = when {
                    problem != null -> problem
                    diff == null -> if (list.isEmpty()) getString(R.string.version_without_files) else null
                    diff.binary -> getString(R.string.diff_binary)
                    diff.cut -> getString(R.string.diff_cut)
                    lines.isEmpty() -> getString(R.string.diff_empty)
                    else -> null
                }
                note.visibility = if (note.text.isEmpty()) View.GONE else View.VISIBLE
                @Suppress("NotifyDataSetChanged")
                adapter.notifyDataSetChanged()
            }
        }
    }

    private fun askToDiscard(file: GitChange) {
        val new = file.kind == 'N'
        confirm(getString(if (new) R.string.confirm_delete_new else R.string.confirm_discard, file.path),
            getString(if (new) R.string.action_delete else R.string.action_discard_yes)) { work { versions.discard(file.path) } }
    }

    private fun askToGoBack(old: GitVersion) =
        confirm(getString(R.string.confirm_go_back, old.title), getString(R.string.action_go_back_yes)) {
            withAuthor { work { versions.goBack(old) } }
        }

    private fun work(work: () -> Unit) {
        VersionWork.start(versions.project, work = work)
        showWork()
    }

    private class Holder(view: View) : RecyclerView.ViewHolder(view)

    /** The header, then files or lines. */
    private inner class Adapter : RecyclerView.Adapter<Holder>() {
        override fun getItemCount() = 1 + files.size + lines.size

        override fun getItemViewType(position: Int) = if (position == 0) HEADER else if (files.isNotEmpty()) FILE else LINE

        override fun onCreateViewHolder(parent: ViewGroup, viewType: Int): Holder {
            val view = when (viewType) {
                HEADER -> header.also { (it.parent as? ViewGroup)?.removeView(it) }
                FILE -> ChangeView(parent.context).apply {
                    setPadding(dp(16), dp(8), dp(16), dp(8))
                    setBackgroundResource(themeResource(android.R.attr.selectableItemBackground))
                }
                else -> LineView(parent.context)
            }
            view.layoutParams = RecyclerView.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT)
            return Holder(view)
        }

        override fun onBindViewHolder(holder: Holder, position: Int) {
            when (val view = holder.itemView) {
                is ChangeView -> files[position - 1].let { file ->
                    view.show(file)
                    view.setOnClickListener { open(this@ChangeActivity, versions.project.name, version, file) }
                }
                is LineView -> view.show(lines[position - 1])
            }
        }
    }

    /** "12  + texto": the sign says what the color says. */
    private class LineView(context: Context) : LinearLayout(context) {
        private val number = context.label(MaterialR.style.TextAppearance_Material3_BodySmall).apply {
            typeface = Typeface.MONOSPACE
            gravity = Gravity.END
            minWidth = context.dp(36)
            setPadding(0, 0, context.dp(8), 0)
        }
        private val text = context.label(MaterialR.style.TextAppearance_Material3_BodyMedium).apply { typeface = Typeface.MONOSPACE }

        init {
            setPadding(context.dp(8), context.dp(1), context.dp(16), context.dp(1))
            addView(number)
            addView(text, LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f))
        }

        fun show(line: GitLine) {
            number.text = when (line.kind) {
                '@' -> ""
                '-' -> "${line.old}"
                else -> "${line.new}"
            }
            text.text = when (line.kind) {
                '+' -> "+ ${line.text}"
                '-' -> "− ${line.text}"
                '@' -> "⋯"
                else -> "  ${line.text}"
            }
            val color = when (line.kind) {
                '+' -> context.color(R.color.diff_added)
                '-' -> context.color(R.color.diff_removed)
                else -> context.themeColor(MaterialR.attr.colorOnSurface)
            }
            number.setTextColor(color)
            text.setTextColor(color)
            when (line.kind) {
                '+' -> setBackgroundResource(R.color.diff_added_background)
                '-' -> setBackgroundResource(R.color.diff_removed_background)
                else -> background = null
            }
        }
    }

    companion object {
        private const val EXTRA_PROJECT = "project"
        private const val EXTRA_VERSION = "version"
        private const val EXTRA_PATH = "path"
        private const val EXTRA_KIND = "kind"
        private const val EXTRA_COMPARE = "compare"
        private const val HEADER = 0
        private const val FILE = 1
        private const val LINE = 2

        /** A file here and at GitHub, as last seen there. */
        fun compare(context: Context, project: String, path: String) = context.startActivity(
            Intent(context, ChangeActivity::class.java).putExtra(EXTRA_PROJECT, project).putExtra(EXTRA_PATH, path).putExtra(EXTRA_COMPARE, true),
        )

        /** Without [version], what is not in one yet; without [change], the whole version. */
        fun open(context: Context, project: String, version: GitVersion?, change: GitChange?) {
            val intent = Intent(context, ChangeActivity::class.java).putExtra(EXTRA_PROJECT, project)
            // Android limits what one screen gives to another; a text from a PC may be any size.
            version?.let {
                intent.putExtra(EXTRA_VERSION, arrayOf(it.id, it.author.take(200), it.email.take(200), it.message.take(10_000), "${it.time}", "${it.offset}"))
            }
            change?.let { intent.putExtra(EXTRA_PATH, it.path).putExtra(EXTRA_KIND, it.kind) }
            context.startActivity(intent)
        }
    }
}
