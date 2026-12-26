package io.github.alerrandrov.mindstone

import android.content.Context
import android.content.Intent
import android.os.Bundle
import android.text.InputType
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.widget.LinearLayout
import androidx.core.widget.doAfterTextChanged
import androidx.recyclerview.widget.LinearLayoutManager
import androidx.recyclerview.widget.RecyclerView
import com.google.android.material.button.MaterialButton
import com.google.android.material.progressindicator.LinearProgressIndicator
import com.google.android.material.textfield.TextInputEditText
import com.google.android.material.textfield.TextInputLayout
import kotlin.concurrent.thread
import com.google.android.material.R as MaterialR

/** Makes a project of a repository: one of the person's, or any by its link. */
class CloneActivity : IdeActivity() {
    private lateinit var github: GitHub
    private lateinit var progress: View
    private lateinit var field: TextInputLayout
    private lateinit var download: View
    private lateinit var enter: View
    private lateinit var note: android.widget.TextView
    private lateinit var cancel: View
    private val adapter = Adapter()
    private var repos: List<GitHubRepo> = emptyList()
    private var shown: List<GitHubRepo> = emptyList()
    private var listing = false
    private var problem: String? = null

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        github = GitHub.of(this)
        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(themeColor(MaterialR.attr.colorSurface))
        }
        root.addView(makeBackToolbar(getString(R.string.action_download_github)))
        progress = LinearProgressIndicator(this).apply {
            isIndeterminate = true
            contentDescription = getString(R.string.please_wait)
        }
        root.addView(progress, wide())
        field = TextInputLayout(this).apply {
            hint = getString(R.string.clone_hint)
            addView(TextInputEditText(context).apply {
                id = R.id.clone_text
                inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_URI
                setSingleLine()
                doAfterTextChanged { show() }
            })
        }
        download = MaterialButton(this).apply {
            setText(R.string.action_download)
            setOnClickListener { GitHubUrl.parse(field.editText!!.text.toString())?.let { start(it) } }
        }
        note = label(MaterialR.style.TextAppearance_Material3_BodyMedium)
        enter = MaterialButton(this, null, MaterialR.attr.materialButtonOutlinedStyle).apply {
            setText(R.string.action_sign_in)
            setOnClickListener { signIn(github) { list() } }
        }
        cancel = textButton(R.string.action_cancel_work) { VersionWork.cancel() }
        val box = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(16), dp(8), dp(16), 0)
            for (view in listOf(field, download, note, enter)) addView(view, wide(top = 8))
            addView(cancel)
        }
        root.addView(box, wide())
        root.addView(RecyclerView(this).apply {
            layoutManager = LinearLayoutManager(context)
            adapter = this@CloneActivity.adapter
            setPadding(0, dp(8), 0, dp(32))
            clipToPadding = false
        }, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f))
        setContentView(root)
        fitSystemBars(root, withIme = true)
        list()
    }

    override fun onResume() {
        super.onResume()
        VersionWork.onChange = { workEnded() }
        VersionWork.onProgress = { show() }
        workEnded()
    }

    override fun onPause() {
        super.onPause()
        VersionWork.onChange = null
        VersionWork.onProgress = null
    }

    /** The person's repositories, page by page; nothing if nobody is in. */
    private fun list() {
        if (listing) return
        listing = true
        problem = null
        repos = emptyList()
        show()
        thread(name = "mindstone-repos") {
            var wrong: String? = null
            try {
                var page = 1
                while (github.user != null && page <= MAX_PAGES && !isDestroyed) {
                    val more = github.repos(page++)
                    if (more.isEmpty()) break
                    // One that changes meanwhile may come again in the next page.
                    runOnUiThread { repos = (repos + more).distinctBy { it.fullName }; show() }
                }
            } catch (e: Exception) {
                wrong = e.message ?: e.toString()
            }
            val signedIn = github.user != null
            runOnUiThread {
                listing = false
                problem = wrong
                enter.visibility = if (signedIn || !github.available) View.GONE else View.VISIBLE
                show()
            }
        }
    }

    private fun start(repo: String) {
        VersionWork.startOnline(null, VersionWork.Online.DOWNLOAD) {
            VersionWork.Done.Downloaded(Remotes(ProjectStore.open(this), github).download(repo, it))
        }
        show()
    }

    private fun workEnded() {
        val outcome = VersionWork.takeOutcome(null)
        val done = outcome?.done
        if (done is VersionWork.Done.Downloaded) {
            ProjectActivity.open(this, done.project.name)
            return finish()
        }
        outcome?.problem?.let { explain(it) }
        show()
    }

    @Suppress("NotifyDataSetChanged")
    private fun show() {
        val text = field.editText!!.text.toString().trim()
        val working = VersionWork.running
        progress.visibility = if (working || listing) View.VISIBLE else View.INVISIBLE
        download.isEnabled = !working && GitHubUrl.parse(text) != null
        enter.isEnabled = !working
        if (listing) enter.visibility = View.GONE
        field.isEnabled = !working
        cancel.visibility = if (VersionWork.online != null) View.VISIBLE else View.GONE
        note.text = when {
            VersionWork.online != null -> workInWords()
            problem != null -> problem
            enter.visibility == View.VISIBLE -> getString(R.string.clone_sign_in)
            else -> null
        }
        note.visibility = if (note.text.isEmpty()) View.GONE else View.VISIBLE
        // While a link is typed, the list is of no use.
        val filtered = if (working) emptyList() else repos.filter { it.fullName.contains(text, ignoreCase = true) }
        if (filtered != shown) {
            shown = filtered
            adapter.notifyDataSetChanged()
        }
    }

    private class Holder(view: View) : RecyclerView.ViewHolder(view)

    private inner class Adapter : RecyclerView.Adapter<Holder>() {
        override fun getItemCount() = shown.size

        override fun onCreateViewHolder(parent: ViewGroup, viewType: Int) = Holder(RepoView(parent.context).apply {
            layoutParams = RecyclerView.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT)
        })

        override fun onBindViewHolder(holder: Holder, position: Int) = (holder.itemView as RepoView).show(shown[position])
    }

    private inner class RepoView(context: Context) : LinearLayout(context) {
        private val name = label(MaterialR.style.TextAppearance_Material3_BodyLarge)
        private val info = label(MaterialR.style.TextAppearance_Material3_BodyMedium).apply {
            setTextColor(themeColor(MaterialR.attr.colorOnSurfaceVariant))
            maxLines = 2
        }

        init {
            orientation = VERTICAL
            gravity = Gravity.CENTER_VERTICAL
            minimumHeight = dp(56)
            setPadding(dp(16), dp(8), dp(16), dp(8))
            setBackgroundResource(context.themeResource(android.R.attr.selectableItemBackground))
            addView(name)
            addView(info)
        }

        fun show(repo: GitHubRepo) {
            name.text = repo.fullName
            val kind = getString(if (repo.private) R.string.repo_is_private else R.string.repo_is_public)
            info.text = listOfNotNull(kind, repo.description?.takeIf { it.isNotBlank() }).joinToString(" · ")
            setOnClickListener { start(repo.fullName) }
        }
    }

    companion object {
        /** A thousand; the others can be typed. */
        private const val MAX_PAGES = 20

        fun open(context: Context) = context.startActivity(Intent(context, CloneActivity::class.java))
    }
}
