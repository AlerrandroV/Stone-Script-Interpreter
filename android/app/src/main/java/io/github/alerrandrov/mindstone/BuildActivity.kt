package io.github.alerrandrov.mindstone

import android.content.Context
import android.content.Intent
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.net.Uri
import android.os.Bundle
import android.provider.DocumentsContract
import android.text.InputType
import android.text.format.Formatter
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.widget.ImageView
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import androidx.activity.result.contract.ActivityResultContracts
import androidx.annotation.VisibleForTesting
import androidx.core.widget.doAfterTextChanged
import com.google.android.material.button.MaterialButton
import com.google.android.material.button.MaterialButtonToggleGroup
import com.google.android.material.card.MaterialCardView
import com.google.android.material.progressindicator.LinearProgressIndicator
import com.google.android.material.textfield.TextInputEditText
import com.google.android.material.textfield.TextInputLayout
import java.io.File
import kotlin.concurrent.thread
import com.google.android.material.R as MaterialR

/** Makes the project's game: an app to install and share, or a web page. */
class BuildActivity : IdeActivity() {
    /** What the screen shows and takes reading files to know. */
    private class Facts(
        val target: BuildTarget, val icon: Bitmap?, val last: File?, val conflict: GameInstaller.Conflict?,
        val sharedWith: String?, val backedUp: Boolean,
    )

    private lateinit var store: ProjectStore
    private lateinit var project: Project
    private lateinit var keys: KeyCopies
    private lateinit var name: TextInputLayout
    private lateinit var version: TextInputLayout
    private lateinit var kinds: MaterialButtonToggleGroup
    private lateinit var iconRow: View
    private lateinit var icon: ImageView
    private lateinit var removeIcon: View
    private lateinit var build: MaterialButton
    private lateinit var progress: View
    private lateinit var results: LinearLayout
    private var target = BuildTarget.APK
    private var facts: Facts? = null

    /** What the fields were filled with: only what is different was typed here. */
    private lateinit var filled: GameInfo
    private var loading = 0

    private val pickIcon = registerForActivityResult(ActivityResultContracts.GetContent()) { uri ->
        if (uri != null) useIcon(uri)
    }
    private val pickPlaceForApk = placePicker(BuildTarget.APK, "application/vnd.android.package-archive")
    private val pickPlaceForPage = placePicker(BuildTarget.WEB, "text/html")
    private val allowInstalls = registerForActivityResult(ActivityResultContracts.StartActivityForResult()) {
        if (GameInstaller.allowed(this)) lastFile(BuildTarget.APK)?.let { reporting { GameInstaller.install(this, it) } }
    }

    private fun placePicker(target: BuildTarget, mime: String) =
        registerForActivityResult(ActivityResultContracts.CreateDocument(mime)) { uri ->
            val file = lastFile(target)
            if (uri != null && file != null) copyTo(file, uri)
        }

    private fun lastFile(target: BuildTarget) = GameBuilder(this, store).last(project, target)

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        store = ProjectStore.open(this)
        keys = KeyCopies(this) { load() }
        project = intent.getStringExtra(EXTRA_PROJECT)?.let { store.get(it) } ?: run {
            finish()
            return
        }
        target = when {
            !GameBuilder.canMakePages(this) -> BuildTarget.APK
            preferences().getString(PREF_TARGET, null) == BuildTarget.WEB.name -> BuildTarget.WEB
            else -> BuildTarget.APK
        }

        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(themeColor(MaterialR.attr.colorSurface))
        }
        val toolbar = makeToolbar(getString(R.string.build_title, project.name))
        toolbar.setNavigationIcon(R.drawable.ic_back)
        toolbar.setNavigationContentDescription(R.string.back)
        toolbar.setNavigationOnClickListener { finish() }
        toolbar.menu.add(R.string.signing_key).setOnMenuItemClickListener { keys.show(); true }
        root.addView(toolbar)
        root.addView(ScrollView(this).apply { addView(form()) },
            LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f))
        setContentView(root)
        fitSystemBars(root, withIme = true)

        filled = project.gameInfo()
        name.editText!!.setText(filled.name)
        version.editText!!.setText(filled.version)
        show()
    }

    private fun form() = LinearLayout(this).apply {
        orientation = LinearLayout.VERTICAL
        setPadding(dp(16), dp(16), dp(16), dp(32))
        name = field(R.string.game_name)
        addView(name, wide())
        kinds = MaterialButtonToggleGroup(context).apply {
            isSingleSelection = true
            isSelectionRequired = true
            for (kind in BuildTarget.entries) {
                addView(MaterialButton(context, null, MaterialR.attr.materialButtonOutlinedStyle).apply {
                    id = kindId(kind)
                    setText(if (kind == BuildTarget.APK) R.string.kind_apk else R.string.kind_web)
                }, LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f))
            }
            check(kindId(target))
            addOnButtonCheckedListener { _, id, checked -> if (checked) changeKind(BuildTarget.entries.first { kindId(it) == id }) }
            visibility = if (GameBuilder.canMakePages(context)) View.VISIBLE else View.GONE
        }
        addView(kinds, wide(top = 12))
        version = field(R.string.game_version)
        addView(version, wide(top = 12))
        iconRow = LinearLayout(context).apply {
            gravity = Gravity.CENTER_VERTICAL
            icon = ImageView(context).apply { contentDescription = getString(R.string.game_icon) }
            addView(icon, LinearLayout.LayoutParams(dp(56), dp(56)))
            addView(LinearLayout(context).apply {
                orientation = LinearLayout.VERTICAL
                addView(textButton(R.string.choose_icon) { pickIcon.launch("image/*") })
                removeIcon = textButton(R.string.remove_icon) { dropIcon() }
                addView(removeIcon)
            }, LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f).apply { marginStart = dp(8) })
        }
        addView(iconRow, wide(top = 12))
        build = MaterialButton(context).apply {
            setText(R.string.action_build)
            setOnClickListener { start() }
        }
        addView(build, wide(top = 16))
        progress = LinearProgressIndicator(context).apply {
            isIndeterminate = true
            contentDescription = getString(R.string.building)
        }
        addView(progress, wide(top = 8))
        results = LinearLayout(context).apply { orientation = LinearLayout.VERTICAL }
        addView(results, wide(top = 8))
    }

    private fun wide(top: Int = 0) =
        LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply { topMargin = dp(top) }

    private fun field(hint: Int) = TextInputLayout(this).apply {
        this.hint = getString(hint)
        addView(TextInputEditText(context).apply {
            inputType = InputType.TYPE_CLASS_TEXT
            isSaveEnabled = false  // project.cfg has it
            doAfterTextChanged { error = null }
        })
    }

    private fun textButton(label: Int, onClick: () -> Unit) =
        MaterialButton(this, null, androidx.appcompat.R.attr.borderlessButtonStyle).apply {
            setText(label)
            setOnClickListener { onClick() }
        }

    private fun kindId(kind: BuildTarget) = if (kind == BuildTarget.APK) R.id.kind_apk else R.id.kind_web

    private fun preferences() = getSharedPreferences("mindstone", MODE_PRIVATE)

    private fun changeKind(to: BuildTarget) {
        target = to
        preferences().edit().putString(PREF_TARGET, to.name).apply()
        show()
        load()
    }

    override fun onResume() {
        super.onResume()
        if (isFinishing) return
        if (!project.dir.isDirectory) return finish()
        refill()
        Builds.onChange = { load() }
        show()
        load()
    }

    override fun onPause() {
        super.onPause()
        Builds.onChange = null
        // What was typed stays; what is not valid is only explained by "Gerar".
        if (!isReady() || Builds.running) return
        runCatching { save() }
    }

    private fun isReady() = ::name.isInitialized && project.dir.isDirectory

    private fun typed(field: TextInputLayout) = field.editText!!.text.toString().trim()

    /** project.cfg may have changed in the editor or in a newer screen like this one. */
    private fun refill() {
        val now = project.gameInfo()
        if (typed(name) == filled.name && now.name != filled.name) name.editText!!.setText(now.name)
        if (typed(version) == filled.version && now.version != filled.version) version.editText!!.setText(now.version)
        filled = now
    }

    /** Keeps in project.cfg what was typed. */
    private fun save() {
        val info = project.gameInfo()
        val new = info.copy(
            name = typed(name).takeIf { it != filled.name } ?: info.name,
            version = typed(version).takeIf { it != filled.version } ?: info.version,
        )
        if (new != info) project.saveGameInfo(new)
        filled = new
    }

    private fun start() {
        val typed = typed(version)
        try {
            save()
        } catch (e: ProjectException) {
            // The version only shows for an app, so there is always a field to fix.
            if (Names.isValidVersion(typed)) name.error = e.message
            else {
                version.error = e.message
                version.visibility = View.VISIBLE
            }
            return
        }
        withMain(project) {
            Builds.start(this, project, target)
            show()
        }
    }

    // --------------------------------------------------------------- icon

    @VisibleForTesting
    fun useIcon(uri: Uri) = inBackground({
        GameIcon.choose(project) { contentResolver.openInputStream(uri) ?: throw ProjectException(getString(R.string.cannot_read)) }
    }) { load() }

    private fun dropIcon() = reporting {
        project.saveGameInfo(project.gameInfo().copy(icon = null))
        load()
    }

    // ------------------------------------------------------------ results

    /** Reads the files off the main thread, then draws again. */
    private fun load() {
        val turn = ++loading
        val target = target
        val app = applicationContext
        thread(name = "mindstone-facts") {
            val read = runCatching {
                val info = project.gameInfo()
                val last = GameBuilder(app, store).last(project, target)
                val apk = last.takeIf { target == BuildTarget.APK }
                val keys = SigningKeys(app.filesDir)
                Facts(
                    target,
                    info.icon?.let { BitmapFactory.decodeFile(project.file(it).path) },
                    last,
                    apk?.let { GameInstaller.conflict(app, it) },
                    info.packageName?.let { id -> store.projectsWithPackage(id).firstOrNull { it.name != project.name }?.name },
                    !keys.exists || keys.backedUp,
                )
            }.getOrNull()
            runOnUiThread {
                if (turn != loading || isDestroyed) return@runOnUiThread
                facts = read
                show()
            }
        }
    }

    private fun View.show(yes: Boolean) {
        visibility = if (yes) View.VISIBLE else View.GONE
    }

    private fun show() {
        val apk = target == BuildTarget.APK
        val busy = Builds.running
        iconRow.show(apk)
        version.show(apk || version.error != null)
        build.isEnabled = !busy
        build.setText(if (busy) R.string.building else R.string.action_build)
        progress.show(busy)
        for (v in listOf(name, version)) v.isEnabled = !busy
        for (i in 0 until kinds.childCount) kinds.getChildAt(i).isEnabled = !busy

        val facts = facts
        if (facts?.icon != null) icon.setImageBitmap(facts.icon) else icon.setImageResource(R.mipmap.ic_launcher)
        removeIcon.show(facts?.icon != null)
        results.removeAllViews()
        if (busy) return
        if (apk && facts?.sharedWith != null) {
            card(getString(R.string.same_package, facts.sharedWith), R.string.action_separate to { separate() })
        }
        when (val outcome = Builds.outcome(project.name, target)) {
            is BuildOutcome.Failed -> {
                card(outcome.message, error = true)
                for (p in outcome.problems) problem(p)
            }
            is BuildOutcome.Done -> for (p in outcome.warnings) problem(p)
            BuildOutcome.MissingKey -> card(
                getString(R.string.key_missing),
                R.string.action_restore to { keys.restore() },
                R.string.action_new_key to {
                    Builds.start(this, project, target, newKey = true)
                    show()
                },
                error = true,
            )
            null -> Unit
        }
        val last = facts?.takeIf { it.target == target }?.last ?: return
        val size = Formatter.formatShortFileSize(this, last.length())
        val actions = mutableListOf<Pair<Int, () -> Unit>>()
        if (apk) actions += R.string.action_install to { install(last) }
        actions += R.string.action_share to { reporting { GameInstaller.share(this, last) } }
        actions += R.string.action_save to { (if (apk) pickPlaceForApk else pickPlaceForPage).launch(last.name) }
        card(getString(R.string.build_result, last.name, size), *actions.toTypedArray())
        if (apk && !facts.backedUp) card(getString(R.string.key_not_backed_up), R.string.action_save_copy to { keys.save() })
    }

    private fun card(text: String, vararg actions: Pair<Int, () -> Unit>, error: Boolean = false) {
        val box = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(16), dp(16), dp(16), dp(8))
            addView(TextView(context).apply {
                this.text = text
                setTextAppearance(MaterialR.style.TextAppearance_Material3_BodyLarge)
                if (error) setTextColor(themeColor(MaterialR.attr.colorOnErrorContainer))
                setPadding(0, 0, 0, dp(8))
            })
            // One below the other: three of them do not fit side by side with large text.
            for ((label, action) in actions) {
                addView(textButton(label, action).apply {
                    if (error) setTextColor(themeColor(MaterialR.attr.colorOnErrorContainer))
                }, wide())
            }
        }
        results.addView(MaterialCardView(this, null, MaterialR.attr.materialCardViewFilledStyle).apply {
            if (error) setCardBackgroundColor(themeColor(MaterialR.attr.colorErrorContainer))
            addView(box)
        }, wide(top = 8))
    }

    /** Something in a file; touching it opens the editor there. */
    private fun problem(p: BuildProblem) {
        val place = if (p.line > 0) getString(R.string.problem_place, p.file, p.line) else p.file
        val text = getString(if (p.warning) R.string.problem_warning else R.string.problem_error, place, p.message)
        results.addView(TextView(this).apply {
            this.text = text
            minHeight = dp(48)
            gravity = Gravity.CENTER_VERTICAL
            setPadding(dp(16), dp(8), dp(16), dp(8))
            setTextColor(themeColor(if (p.warning) MaterialR.attr.colorOnSurface else androidx.appcompat.R.attr.colorError))
            setBackgroundResource(themeResource(android.R.attr.selectableItemBackground))
            setOnClickListener { ProjectActivity.open(this@BuildActivity, project.name, p.file, p.line) }
        }, wide())
    }

    /** Two projects with one identity would replace each other on the phone. */
    private fun separate() = reporting {
        project.forgetIdentity()
        // It still has the other project's identity, and would replace its game.
        lastFile(BuildTarget.APK)?.delete()
        Builds.forget(project.name)
        load()
    }

    private fun install(file: File) = when (facts?.conflict) {
        GameInstaller.Conflict.OTHER_SIGNATURE ->
            confirm(getString(R.string.conflict_signature), getString(R.string.action_app_details)) {
                project.gameInfo().packageName?.let { startActivity(GameInstaller.detailsScreen(it)) }
            }
        GameInstaller.Conflict.NEWER_INSTALLED ->
            confirm(getString(R.string.conflict_newer), getString(R.string.action_build_again)) { buildNewer() }
        null ->
            if (GameInstaller.allowed(this)) reporting { GameInstaller.install(this, file) }
            else confirm(getString(R.string.allow_installs), getString(R.string.action_open_settings)) {
                allowInstalls.launch(GameInstaller.permissionScreen(this))
            }
    }

    /** Numbers the next build after the installed one, which may come from another copy of the project. */
    private fun buildNewer() = reporting {
        val info = project.gameInfo()
        val installed = info.packageName?.let { GameInstaller.installedCode(this, it) } ?: 0
        project.saveGameInfo(info.copy(versionCode = maxOf(info.versionCode, installed)))
        start()
    }

    private fun copyTo(file: File, uri: Uri) = inBackground({
        try {
            val out = contentResolver.openOutputStream(uri, "wt") ?: throw ProjectException(getString(R.string.cannot_write))
            out.use { o -> file.inputStream().use { it.copyTo(o) } }
        } catch (e: Exception) {
            runCatching { DocumentsContract.deleteDocument(contentResolver, uri) }
            throw e
        }
    }) { toast(getString(R.string.exported)) }

    @VisibleForTesting
    fun keyCopies() = keys

    companion object {
        private const val EXTRA_PROJECT = "project"
        private const val PREF_TARGET = "build_target"

        fun open(context: Context, project: String) =
            context.startActivity(Intent(context, BuildActivity::class.java).putExtra(EXTRA_PROJECT, project))
    }
}
