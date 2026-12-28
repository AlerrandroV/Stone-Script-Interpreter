package io.github.alerrandrov.mindstone

import android.app.Activity
import android.content.Context
import android.content.Intent
import android.os.Bundle
import android.text.InputType
import android.text.format.DateUtils
import android.view.Gravity
import android.view.MenuItem
import android.view.View
import android.view.ViewGroup
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import androidx.activity.OnBackPressedCallback
import androidx.appcompat.app.AlertDialog
import androidx.core.widget.doAfterTextChanged
import androidx.recyclerview.widget.DiffUtil
import androidx.recyclerview.widget.LinearLayoutManager
import androidx.recyclerview.widget.ListAdapter
import androidx.recyclerview.widget.RecyclerView
import com.google.android.material.button.MaterialButton
import com.google.android.material.checkbox.MaterialCheckBox
import com.google.android.material.dialog.MaterialAlertDialogBuilder
import com.google.android.material.progressindicator.LinearProgressIndicator
import com.google.android.material.textfield.TextInputEditText
import com.google.android.material.textfield.TextInputLayout
import kotlin.concurrent.thread
import com.google.android.material.R as MaterialR

/** The project's versions: what changed since the last one, and the history. */
class VersionsActivity : IdeActivity() {
    /** What the screen shows and takes reading files to know. */
    private class Facts(
        val started: Boolean, val changes: List<GitChange>, val history: List<GitVersion>, val problem: String?,
        val remote: GitRemote? = null, val user: GitHubUser? = null,
    ) {
        /** The last page was full, so there may be older ones. */
        val more get() = history.isNotEmpty() && history.size % Versions.PAGE == 0
    }

    private sealed interface Row {
        data class Problem(val text: String) : Row
        data object Intro : Row
        data object GitHub : Row
        data class ChangesTitle(val count: Int, val allChecked: Boolean) : Row
        data class File(val change: GitChange, val checked: Boolean) : Row
        data class OtherFiles(val count: Int) : Row
        data object Save : Row
        data object HistoryTitle : Row
        data object NoVersions : Row
        data class Version(val version: GitVersion) : Row
    }

    private lateinit var versions: Versions
    private lateinit var github: GitHub
    private lateinit var remotes: Remotes
    private lateinit var progress: View

    // One of each, whatever the list does: the text being typed lives here.
    private lateinit var intro: View
    private lateinit var start: View
    private lateinit var saveBox: View
    private lateinit var message: TextInputLayout
    private lateinit var save: View
    private lateinit var panel: GitHubPanel
    private lateinit var account: MenuItem
    private lateinit var disconnect: MenuItem
    private val adapter = Adapter()
    private var facts: Facts? = null
    private var loading = 0

    /** What stays out of the next version. */
    private val unchecked = HashSet<String>()
    private var allFiles = false
    private var wanted = Versions.PAGE

    /** The look at GitHub that the screen takes by itself, once. */
    private var look: GitProgress? = null
    private var looked = false

    /** In the editor, what is on the screen could be saved over the files that are coming. */
    private val stay = object : OnBackPressedCallback(false) {
        override fun handleOnBackPressed() = toast(getString(R.string.wait_or_cancel))
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val store = ProjectStore.open(this)
        val project = intent.getStringExtra(EXTRA_PROJECT)?.let { store.get(it) } ?: run {
            finish()
            return
        }
        versions = Versions(store, project)
        github = GitHub.of(this)
        remotes = Remotes(store, github)
        panel = GitHubPanel(this, ::publish, ::send, ::receive)
        intro = makeIntro()
        saveBox = makeSaveBox()
        savedInstanceState?.let {
            message.editText!!.setText(it.getString(STATE_MESSAGE))
            unchecked += it.getStringArrayList(STATE_UNCHECKED).orEmpty()
            wanted = it.getInt(STATE_WANTED, wanted)
        }

        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(themeColor(MaterialR.attr.colorSurface))
        }
        val toolbar = makeBackToolbar(getString(R.string.versions_title, project.name))
        toolbar.setNavigationOnClickListener { onBackPressedDispatcher.onBackPressed() }
        onBackPressedDispatcher.addCallback(this, stay)
        toolbar.menu.add(R.string.git_author).setOnMenuItemClickListener { askAuthor {}; true }
        account = toolbar.menu.add(R.string.action_sign_in).setVisible(false).setOnMenuItemClickListener {
            if (facts?.user == null) signIn(github) { load() } else signOut(github) { load() }
            true
        }
        disconnect = toolbar.menu.add(R.string.action_disconnect_github).setVisible(false).setOnMenuItemClickListener {
            confirm(getString(R.string.confirm_disconnect), getString(R.string.action_disconnect)) { work { remotes.forget(project) } }
            true
        }
        root.addView(toolbar)
        progress = LinearProgressIndicator(this).apply {
            isIndeterminate = true
            contentDescription = getString(R.string.please_wait)
        }
        root.addView(progress, wide())
        root.addView(RecyclerView(this).apply {
            layoutManager = LinearLayoutManager(context)
            adapter = this@VersionsActivity.adapter
            itemAnimator = null
            setPadding(dp(16), dp(8), dp(16), dp(32))
            clipToPadding = false
        }, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f))
        setContentView(root)
        fitSystemBars(root, withIme = true)
        show()
    }

    private fun makeIntro() = LinearLayout(this).apply {
        orientation = LinearLayout.VERTICAL
        addView(label(MaterialR.style.TextAppearance_Material3_BodyLarge).apply { setText(R.string.versions_intro) }, wide(top = 8))
        start = MaterialButton(context).apply {
            setText(R.string.action_start_versions)
            setOnClickListener { withAuthor { work { versions.start() } } }
        }
        addView(start, wide(top = 16))
    }

    private fun makeSaveBox() = LinearLayout(this).apply {
        orientation = LinearLayout.VERTICAL
        message = TextInputLayout(context).apply {
            hint = getString(R.string.version_message)
            addView(TextInputEditText(context).apply {
                id = R.id.version_message
                inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_MULTI_LINE or InputType.TYPE_TEXT_FLAG_CAP_SENTENCES
                maxLines = 5
                doAfterTextChanged { error = null }
            })
        }
        addView(message, wide(top = 8))
        save = MaterialButton(context).apply {
            id = R.id.save_version
            setText(R.string.action_save_version)
            setOnClickListener { saveVersion() }
        }
        addView(save, wide(top = 8))
    }

    override fun onSaveInstanceState(outState: Bundle) {
        super.onSaveInstanceState(outState)
        if (!::message.isInitialized) return
        outState.putString(STATE_MESSAGE, message.editText!!.text.toString())
        // Android limits what a screen may keep: with so many, they are chosen again.
        if (unchecked.size <= 1_000) outState.putStringArrayList(STATE_UNCHECKED, ArrayList(unchecked))
        outState.putInt(STATE_WANTED, wanted)
    }

    override fun onResume() {
        super.onResume()
        if (isFinishing) return
        if (!versions.project.dir.isDirectory) return finish()
        VersionWork.onChange = { workEnded() }
        VersionWork.onProgress = { show() }
        workEnded()
    }

    override fun onPause() {
        super.onPause()
        VersionWork.onChange = null
        VersionWork.onProgress = null
        stopLooking()
    }

    /** Here, or while this screen was not in front. */
    private fun workEnded() {
        val outcome = VersionWork.takeOutcome(versions.project)
        if (outcome?.problem != null) explain(outcome.problem)
        else if (outcome?.saved == true) {
            message.editText!!.setText("")
            unchecked.clear()
        }
        when (val done = outcome?.done) {
            is VersionWork.Done.Choices -> ConflictsActivity.open(this, versions.project.name, done.files)
            is VersionWork.Done.Received -> toast(getString(if (done.news) R.string.github_received else R.string.github_nothing_new))
            VersionWork.Done.Sent -> toast(getString(R.string.github_sent))
            else -> {}
        }
        show()
        load()
    }

    // --- GitHub ---

    /** What to send and to receive may have changed; without internet, what was known stays on the screen. */
    private fun lookAtGitHub() {
        if (looked || look != null || VersionWork.running || facts?.remote?.repo == null) return
        val mine = GitProgress().also { look = it }
        thread(name = "mindstone-look") {
            val news = runCatching { remotes.hasNews(versions.project, mine).also { if (it) remotes.check(versions.project, mine) } }
            runOnUiThread {
                if (look !== mine) return@runOnUiThread
                look = null
                looked = true
                if (news.getOrDefault(false) && !isDestroyed) load()
            }
        }
    }

    private fun stopLooking() {
        val now = look ?: return
        look = null
        thread(name = "mindstone-cancel") { now.cancel() }
    }

    private fun online(what: VersionWork.Online, work: (GitProgress) -> VersionWork.Done) {
        stopLooking()
        looked = true
        VersionWork.startOnline(versions.project, what, work)
        show()
    }

    private fun publish() {
        val user = facts?.user ?: return signIn(github) {
            // The next step needs to know who came in.
            inBackground({ github.user }) { if (it != null) askToPublish(it) }
        }
        askToPublish(user)
    }

    private fun askToPublish(user: GitHubUser) = askToPublish(versions.project, user) { name, private ->
        online(VersionWork.Online.SEND) {
            remotes.publish(versions.project, name, private, it)
            VersionWork.Done.Sent
        }
    }

    private fun send() {
        if (facts?.user == null) return signIn(github) { load(); startSending() }
        startSending()
    }

    private fun startSending() = online(VersionWork.Online.SEND) {
        remotes.send(versions.project, it)
        VersionWork.Done.Sent
    }

    private fun receive() = withAuthor {
        online(VersionWork.Online.RECEIVE) {
            val before = versions.history().firstOrNull()?.id
            val asked = remotes.receive(versions.project, emptyMap(), it)
            if (asked.isEmpty()) VersionWork.Done.Received(versions.history().firstOrNull()?.id != before)
            else VersionWork.Done.Choices(asked)
        }
    }

    private fun load() {
        val turn = ++loading
        val count = wanted
        thread(name = "mindstone-versions-list") {
            val found = read(count)
            runOnUiThread {
                if (turn != loading || isDestroyed) return@runOnUiThread
                facts = found
                if (found.problem == null) unchecked.retainAll(found.changes.mapTo(HashSet()) { it.path })
                show()
                lookAtGitHub()
            }
        }
    }

    private fun read(count: Int): Facts {
        val user = github.user
        if (!versions.started) return Facts(false, emptyList(), emptyList(), null, user = user)
        return try {
            val history = versions.history().toMutableList()
            while (history.size in Versions.PAGE until count) {
                val older = versions.history(history.last().id)
                history += older
                if (older.size < Versions.PAGE) break
            }
            Facts(true, versions.changes(), history, null, remotes.state(versions.project), user)
        } catch (e: Exception) {
            Facts(true, emptyList(), emptyList(), e.message ?: e.toString())
        }
    }

    /** The end of the list is near. */
    private fun loadOlder() {
        val f = facts ?: return
        if (!f.more || wanted > f.history.size) return
        wanted = f.history.size + Versions.PAGE
        load()
    }

    private fun show() {
        val f = facts
        val busy = VersionWork.running
        progress.visibility = if (f == null || busy) View.VISIBLE else View.INVISIBLE
        start.isEnabled = !busy
        save.isEnabled = !busy
        message.isEnabled = !busy
        // Files only change while receiving; sending can go on by itself.
        stay.isEnabled = VersionWork.online == VersionWork.Online.RECEIVE
        panel.show(f?.remote)
        account.isVisible = f != null && (github.available || f.user != null)
        account.isEnabled = !busy
        account.title = f?.user?.let { getString(R.string.github_account, it.login) } ?: getString(R.string.action_sign_in)
        disconnect.isVisible = f?.remote != null
        disconnect.isEnabled = !busy
        adapter.submitList(when {
            f != null -> rows(f)
            // Reading the project waits for this work, which may take long: at least say so, and offer to stop it.
            VersionWork.online != null -> listOf(Row.GitHub)
            else -> emptyList()
        })
    }

    private fun rows(f: Facts): List<Row> = buildList {
        if (f.problem != null) {
            add(Row.Problem(f.problem))
            return@buildList
        }
        if (!f.started) {
            add(Row.Intro)
            return@buildList
        }
        // With no version there is nothing to publish.
        if (f.history.isNotEmpty() || f.remote != null) add(Row.GitHub)
        add(Row.ChangesTitle(f.changes.size, unchecked.isEmpty()))
        val shown = if (allFiles || f.changes.size <= FEW_FILES) f.changes else f.changes.take(FEW_FILES)
        shown.mapTo(this) { Row.File(it, it.path !in unchecked) }
        if (shown.size < f.changes.size) add(Row.OtherFiles(f.changes.size - shown.size))
        if (f.changes.isNotEmpty()) add(Row.Save)
        add(Row.HistoryTitle)
        if (f.history.isEmpty()) add(Row.NoVersions)
        f.history.mapTo(this) { Row.Version(it) }
    }

    private fun check(paths: Collection<String>, yes: Boolean) {
        if (yes) unchecked -= paths.toSet() else unchecked += paths
        show()
    }

    private fun saveVersion() {
        val paths = facts?.changes.orEmpty().map { it.path }.filter { it !in unchecked }
        val text = message.editText!!.text.toString()
        when {
            paths.isEmpty() -> toast(getString(R.string.nothing_checked))
            text.isBlank() -> message.error = getString(R.string.needs_message)
            else -> withAuthor { work(saves = true) { versions.save(paths, text) } }
        }
    }

    private fun work(saves: Boolean = false, work: () -> Unit) {
        VersionWork.start(versions.project, saves, work)
        show()
    }

    private class Holder(view: View) : RecyclerView.ViewHolder(view)

    private inner class Adapter : ListAdapter<Row, Holder>(object : DiffUtil.ItemCallback<Row>() {
        override fun areItemsTheSame(a: Row, b: Row) = when {
            a is Row.File && b is Row.File -> a.change.path == b.change.path
            a is Row.Version && b is Row.Version -> a.version.id == b.version.id
            else -> a::class == b::class
        }

        override fun areContentsTheSame(a: Row, b: Row) = a == b
    }) {
        override fun getItemViewType(position: Int) = when (getItem(position)) {
            is Row.Problem -> PROBLEM
            is Row.Intro -> INTRO
            is Row.GitHub -> GITHUB
            is Row.ChangesTitle -> CHANGES_TITLE
            is Row.File -> FILE
            is Row.OtherFiles -> OTHER_FILES
            is Row.Save -> SAVE
            is Row.HistoryTitle -> HISTORY_TITLE
            is Row.NoVersions -> NO_VERSIONS
            is Row.Version -> VERSION
        }

        override fun onCreateViewHolder(parent: ViewGroup, viewType: Int): Holder {
            val view = when (viewType) {
                PROBLEM -> label(MaterialR.style.TextAppearance_Material3_BodyLarge)
                INTRO -> single(intro)
                GITHUB -> single(panel)
                CHANGES_TITLE -> ChangesTitleView(parent.context)
                FILE -> FileView(parent.context)
                OTHER_FILES -> textButton(null) { allFiles = true; show() }
                SAVE -> single(saveBox)
                HISTORY_TITLE -> title().apply {
                    setText(R.string.history)
                    setPadding(0, dp(24), 0, dp(8))
                }
                NO_VERSIONS -> label(MaterialR.style.TextAppearance_Material3_BodyMedium).apply { setText(R.string.no_versions) }
                else -> VersionView(parent.context)
            }
            view.layoutParams = RecyclerView.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT)
            return Holder(view)
        }

        private fun single(view: View) = view.also { (it.parent as? ViewGroup)?.removeView(it) }

        override fun onBindViewHolder(holder: Holder, position: Int) {
            val view = holder.itemView
            when (val row = getItem(position)) {
                is Row.Problem -> (view as TextView).text = row.text
                is Row.ChangesTitle -> (view as ChangesTitleView).show(row)
                is Row.File -> (view as FileView).show(row)
                is Row.OtherFiles -> (view as TextView).text = resources.getQuantityString(R.plurals.other_files, row.count, row.count)
                is Row.Version -> (view as VersionView).show(row.version)
                Row.Intro, Row.GitHub, Row.Save, Row.HistoryTitle, Row.NoVersions -> {}
            }
            if (position >= itemCount - 10) view.post { loadOlder() }
        }
    }

    private inner class ChangesTitleView(context: Context) : LinearLayout(context) {
        private val text = title()
        private val toggle = textButton(R.string.check_none) { check(facts?.changes.orEmpty().map { it.path }, unchecked.isNotEmpty()) }

        init {
            gravity = Gravity.CENTER_VERTICAL
            minimumHeight = dp(48)
            addView(text, LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f))
            addView(toggle)
        }

        fun show(row: Row.ChangesTitle) {
            text.text = if (row.count == 0) getString(R.string.no_changes)
            else resources.getQuantityString(R.plurals.files_changed, row.count, row.count)
            toggle.visibility = if (row.count == 0) View.GONE else View.VISIBLE
            toggle.setText(if (row.allChecked) R.string.check_none else R.string.check_all)
        }
    }

    private inner class FileView(context: Context) : LinearLayout(context) {
        private val check = MaterialCheckBox(context).apply {
            minimumWidth = dp(48)
            minimumHeight = dp(48)
        }
        private val text = ChangeView(context).apply {
            setBackgroundResource(context.themeResource(android.R.attr.selectableItemBackground))
        }

        init {
            gravity = Gravity.CENTER_VERTICAL
            addView(check)
            addView(text, LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f))
        }

        fun show(row: Row.File) {
            check.setOnCheckedChangeListener(null)
            check.isChecked = row.checked
            check.contentDescription = getString(R.string.include_file, row.change.path)
            check.setOnCheckedChangeListener { _, yes -> check(listOf(row.change.path), yes) }
            text.show(row.change)
            text.setOnClickListener {
                // Its lines are in its own history.
                if (row.change.path.endsWith("/")) explain(getString(R.string.nested_repository, row.change.path))
                else ChangeActivity.open(this@VersionsActivity, versions.project.name, null, row.change)
            }
        }
    }

    private inner class VersionView(context: Context) : LinearLayout(context) {
        private val title = label(MaterialR.style.TextAppearance_Material3_BodyLarge)
        private val info = label(MaterialR.style.TextAppearance_Material3_BodyMedium).apply {
            setTextColor(themeColor(MaterialR.attr.colorOnSurfaceVariant))
        }

        init {
            orientation = VERTICAL
            gravity = Gravity.CENTER_VERTICAL
            minimumHeight = dp(56)
            setPadding(0, dp(8), 0, dp(8))
            setBackgroundResource(context.themeResource(android.R.attr.selectableItemBackground))
            addView(title)
            addView(info)
        }

        fun show(version: GitVersion) {
            title.text = version.title
            val day = DateUtils.getRelativeTimeSpanString(version.time * 1000, System.currentTimeMillis(), DateUtils.MINUTE_IN_MILLIS)
            info.text = getString(R.string.version_by, version.author, day)
            setOnClickListener { ChangeActivity.open(this@VersionsActivity, versions.project.name, version, null) }
        }
    }

    private fun title() = label(MaterialR.style.TextAppearance_Material3_TitleMedium)

    companion object {
        private const val EXTRA_PROJECT = "project"
        private const val STATE_MESSAGE = "message"
        private const val STATE_UNCHECKED = "unchecked"
        private const val STATE_WANTED = "wanted"

        /** With more, the rest shows on request, so the history stays near. */
        private const val FEW_FILES = 20
        private const val PROBLEM = 0
        private const val INTRO = 1
        private const val CHANGES_TITLE = 2
        private const val FILE = 3
        private const val OTHER_FILES = 4
        private const val SAVE = 5
        private const val HISTORY_TITLE = 6
        private const val NO_VERSIONS = 7
        private const val VERSION = 8
        private const val GITHUB = 9

        fun open(context: Context, project: String) =
            context.startActivity(Intent(context, VersionsActivity::class.java).putExtra(EXTRA_PROJECT, project))
    }
}

fun Context.label(style: Int) = TextView(this).apply { setTextAppearance(style) }

/** "main.ss" and, below it, "mudou". */
class ChangeView(context: Context) : LinearLayout(context) {
    private val path = context.label(MaterialR.style.TextAppearance_Material3_BodyLarge)
    private val kind = context.label(MaterialR.style.TextAppearance_Material3_BodyMedium).apply {
        setTextColor(context.themeColor(MaterialR.attr.colorOnSurfaceVariant))
    }

    init {
        orientation = VERTICAL
        minimumHeight = context.dp(56)
        gravity = Gravity.CENTER_VERTICAL
        setPadding(context.dp(4), context.dp(8), context.dp(4), context.dp(8))
        addView(path)
        addView(kind)
    }

    fun show(change: GitChange) {
        path.text = change.path
        kind.setText(when (change.kind) {
            'N' -> R.string.change_new
            'D' -> R.string.change_deleted
            else -> R.string.change_modified
        })
    }
}

/** Calls [then] once it is known who signs the versions, asking the first time. */
fun Activity.withAuthor(then: () -> Unit) {
    if (GitAuthor.load(ProjectStore.open(this).files) == null) askAuthor(then) else then()
}

fun Activity.askAuthor(then: () -> Unit) {
    val files = ProjectStore.open(this).files
    val now = GitAuthor.load(files)
    fun field(id: Int, hint: Int, text: String?, type: Int) = TextInputLayout(this).apply {
        this.hint = getString(hint)
        addView(TextInputEditText(context).apply {
            this.id = id
            inputType = InputType.TYPE_CLASS_TEXT or type
            setText(text)
            doAfterTextChanged { error = null }
        })
    }
    val name = field(R.id.author_name, R.string.author_name, now?.name,
        InputType.TYPE_TEXT_VARIATION_PERSON_NAME or InputType.TYPE_TEXT_FLAG_CAP_WORDS)
    val email = field(R.id.author_email, R.string.author_email, now?.email, InputType.TYPE_TEXT_VARIATION_EMAIL_ADDRESS)
    val box = LinearLayout(this).apply {
        orientation = LinearLayout.VERTICAL
        setPadding(dp(24), dp(12), dp(24), 0)
        addView(TextView(context).apply { setText(R.string.author_note) }, wide())
        addView(name, wide(top = 12))
        addView(email, wide(top = 8))
    }
    val dialog = MaterialAlertDialogBuilder(this)
        .setTitle(R.string.git_author)
        .setView(ScrollView(this).apply { addView(box) })
        .setPositiveButton(R.string.action_save, null)
        .setNegativeButton(android.R.string.cancel, null)
        .create()
    dialog.setOnShowListener {
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener {
            val author = GitAuthor(name.editText!!.text.toString().trim(), email.editText!!.text.toString().trim())
            when {
                author.isValid -> reporting {
                    author.save(files)
                    dialog.dismiss()
                    then()
                }
                GitAuthor("Ana", author.email).isValid -> name.error = getString(R.string.author_bad_name)
                else -> email.error = getString(R.string.author_bad_email)
            }
        }
    }
    dialog.show()
}
