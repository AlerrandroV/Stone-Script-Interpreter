package io.github.alerrandrov.mindstone

import android.content.Context
import android.content.Intent
import android.os.Bundle
import android.view.View
import android.view.ViewGroup
import android.widget.LinearLayout
import androidx.activity.OnBackPressedCallback
import androidx.recyclerview.widget.LinearLayoutManager
import androidx.recyclerview.widget.RecyclerView
import com.google.android.material.button.MaterialButton
import com.google.android.material.button.MaterialButtonToggleGroup
import com.google.android.material.progressindicator.LinearProgressIndicator
import com.google.android.material.R as MaterialR

/**
 * Files that changed here and at GitHub in the same lines: the person says
 * which one stays. Until all have an answer nothing changes, and the other
 * one is in the history anyway.
 */
class ConflictsActivity : IdeActivity() {
    private lateinit var project: Project
    private lateinit var progress: View
    private lateinit var finish: View
    private var files: List<GitConflict> = emptyList()

    /** True is the one from GitHub. */
    private val choices = HashMap<String, Boolean>()
    private val adapter = Adapter()

    /** In the editor, what is on the screen could be saved over the files that are coming. */
    private val stay = object : OnBackPressedCallback(false) {
        override fun handleOnBackPressed() = toast(getString(R.string.please_wait))
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val (name, asked) = pending ?: return finish()  // the app was closed meanwhile: receiving asks again
        project = intent.getStringExtra(EXTRA_PROJECT)?.takeIf { it == name }?.let { ProjectStore.open(this).get(it) } ?: return finish()
        files = asked
        for (path in savedInstanceState?.getStringArrayList(STATE_HERE).orEmpty()) choices[path] = false
        for (path in savedInstanceState?.getStringArrayList(STATE_THERE).orEmpty()) choices[path] = true

        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(themeColor(MaterialR.attr.colorSurface))
        }
        root.addView(makeBackToolbar(getString(R.string.conflicts_title)).apply {
            setNavigationOnClickListener { onBackPressedDispatcher.onBackPressed() }
        })
        onBackPressedDispatcher.addCallback(this, stay)
        progress = LinearProgressIndicator(this).apply {
            isIndeterminate = true
            contentDescription = getString(R.string.please_wait)
        }
        root.addView(progress, wide())
        root.addView(RecyclerView(this).apply {
            layoutManager = LinearLayoutManager(context)
            adapter = this@ConflictsActivity.adapter
            itemAnimator = null
            setPadding(dp(16), dp(8), dp(16), dp(8))
            clipToPadding = false
        }, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f))
        finish = MaterialButton(this).apply {
            setText(R.string.action_conclude)
            setOnClickListener { conclude() }
        }
        root.addView(finish, wide(top = 4).apply { setMargins(dp(16), dp(4), dp(16), dp(8)) })
        setContentView(root)
        fitSystemBars(root, withIme = false)
    }

    override fun onSaveInstanceState(outState: Bundle) {
        super.onSaveInstanceState(outState)
        // Android limits what a screen may keep: with so many, they are chosen again.
        if (choices.size > 1_000) return
        val (there, here) = choices.keys.partition { choices.getValue(it) }
        outState.putStringArrayList(STATE_HERE, ArrayList(here))
        outState.putStringArrayList(STATE_THERE, ArrayList(there))
    }

    override fun onResume() {
        super.onResume()
        if (isFinishing) return
        if (!project.dir.isDirectory) return finish()
        VersionWork.onChange = { workEnded() }
        workEnded()
    }

    override fun onPause() {
        super.onPause()
        VersionWork.onChange = null
    }

    private fun conclude() {
        val chosen = files.associate { it.path to choices.getValue(it.path) }
        VersionWork.startOnline(project, VersionWork.Online.RECEIVE) { online ->
            val more = Remotes(ProjectStore.open(this), GitHub.of(this)).receive(project, chosen, online)
            if (more.isEmpty()) VersionWork.Done.Received(news = true) else VersionWork.Done.Choices(more)
        }
        show()
    }

    private fun workEnded() {
        val outcome = VersionWork.takeOutcome(project)
        when (val done = outcome?.done) {
            is VersionWork.Done.Received -> {
                toast(getString(R.string.github_received))
                return finish()
            }
            // A file changed here while this screen was open.
            is VersionWork.Done.Choices -> {
                files = done.files
                pending = project.name to files
            }
            else -> outcome?.problem?.let { explain(it) }
        }
        show()
    }

    @Suppress("NotifyDataSetChanged")
    private fun show() {
        stay.isEnabled = VersionWork.running
        progress.visibility = if (VersionWork.running) View.VISIBLE else View.INVISIBLE
        finish.isEnabled = !VersionWork.running && files.all { it.path in choices }
        adapter.notifyDataSetChanged()
    }

    private class Holder(view: View) : RecyclerView.ViewHolder(view)

    /** What this is about, then the files. */
    private inner class Adapter : RecyclerView.Adapter<Holder>() {
        override fun getItemCount() = 1 + files.size

        override fun getItemViewType(position: Int) = if (position == 0) INTRO else FILE

        override fun onCreateViewHolder(parent: ViewGroup, viewType: Int): Holder {
            val view = if (viewType == FILE) FileView(parent.context)
            else label(MaterialR.style.TextAppearance_Material3_BodyLarge).apply { setText(R.string.conflicts_intro) }
            view.layoutParams = RecyclerView.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT)
            return Holder(view)
        }

        override fun onBindViewHolder(holder: Holder, position: Int) {
            (holder.itemView as? FileView)?.show(files[position - 1])
        }
    }

    private inner class FileView(context: Context) : LinearLayout(context) {
        private val path = label(MaterialR.style.TextAppearance_Material3_BodyLarge)
        private val what = label(MaterialR.style.TextAppearance_Material3_BodyMedium).apply {
            setTextColor(themeColor(MaterialR.attr.colorOnSurfaceVariant))
        }
        private val here = side(R.string.choice_here)
        private val there = side(R.string.choice_there)
        private val sides = MaterialButtonToggleGroup(context).apply {
            isSingleSelection = true
            for (button in listOf(here, there)) addView(button, LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f))
        }
        private val text = LinearLayout(context).apply {
            orientation = VERTICAL
            minimumHeight = dp(48)
            setBackgroundResource(context.themeResource(android.R.attr.selectableItemBackground))
            addView(path)
            addView(what)
        }
        private var file: GitConflict? = null

        init {
            orientation = VERTICAL
            setPadding(0, dp(16), 0, 0)
            addView(text, wide())
            addView(sides, wide(top = 4))
            sides.addOnButtonCheckedListener { _, id, checked ->
                val now = file ?: return@addOnButtonCheckedListener
                if (checked) choices[now.path] = id == there.id
                else if (sides.checkedButtonId == View.NO_ID) choices.remove(now.path)
                finish.isEnabled = !VersionWork.running && files.all { it.path in choices }
            }
        }

        private fun side(label: Int) = MaterialButton(context, null, MaterialR.attr.materialButtonOutlinedStyle).apply {
            id = View.generateViewId()
            setText(label)
        }

        fun show(next: GitConflict) {
            file = null  // the changes below are not the person's
            sides.clearChecked()
            choices[next.path]?.let { sides.check(if (it) there.id else here.id) }
            file = next
            for (button in listOf(here, there)) button.isEnabled = !VersionWork.running
            here.contentDescription = getString(R.string.choice_here_of, next.path)
            there.contentDescription = getString(R.string.choice_there_of, next.path)
            path.text = next.path
            what.text = getString(R.string.conflict_kinds, kind(next.here), kind(next.there))
            text.setOnClickListener { ChangeActivity.compare(this@ConflictsActivity, project.name, next.path) }
        }

        private fun kind(kind: Char) = getString(when (kind) {
            'N' -> R.string.change_new
            'D' -> R.string.change_deleted
            else -> R.string.change_modified
        })
    }

    companion object {
        private const val EXTRA_PROJECT = "project"
        private const val STATE_HERE = "here"
        private const val STATE_THERE = "there"
        private const val INTRO = 0
        private const val FILE = 1

        /** The project and its files: they may be more than Android lets one screen give to another. */
        private var pending: Pair<String, List<GitConflict>>? = null

        fun open(context: Context, project: String, files: List<GitConflict>) {
            pending = project to files
            context.startActivity(Intent(context, ConflictsActivity::class.java).putExtra(EXTRA_PROJECT, project))
        }
    }
}
