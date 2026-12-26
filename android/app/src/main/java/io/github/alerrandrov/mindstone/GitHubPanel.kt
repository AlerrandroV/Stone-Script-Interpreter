package io.github.alerrandrov.mindstone

import android.app.Activity
import android.content.ActivityNotFoundException
import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.content.Intent
import android.graphics.Typeface
import android.net.Uri
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.view.WindowManager
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import androidx.appcompat.app.AlertDialog
import androidx.core.widget.doAfterTextChanged
import com.google.android.material.button.MaterialButton
import com.google.android.material.checkbox.MaterialCheckBox
import com.google.android.material.dialog.MaterialAlertDialogBuilder
import com.google.android.material.textfield.TextInputEditText
import com.google.android.material.textfield.TextInputLayout
import java.util.concurrent.atomic.AtomicBoolean
import kotlin.concurrent.thread
import com.google.android.material.R as MaterialR

/** The part of the Versões screen about GitHub: where the project is there, and what to send and to receive. */
class GitHubPanel(context: Context, onPublish: () -> Unit, onSend: () -> Unit, onReceive: () -> Unit) : LinearLayout(context) {
    private val title = context.label(MaterialR.style.TextAppearance_Material3_TitleMedium)
    private val text = context.label(MaterialR.style.TextAppearance_Material3_BodyMedium).apply {
        setTextColor(context.themeColor(MaterialR.attr.colorOnSurfaceVariant))
    }
    private val publish = MaterialButton(context, null, MaterialR.attr.materialButtonOutlinedStyle).apply {
        setText(R.string.action_publish_github)
        setOnClickListener { onPublish() }
    }
    private val receive = MaterialButton(context, null, MaterialR.attr.materialButtonOutlinedStyle).apply {
        id = R.id.github_receive
        setText(R.string.action_receive)
        setOnClickListener { onReceive() }
    }
    private val send = MaterialButton(context).apply {
        id = R.id.github_send
        setText(R.string.action_send)
        setOnClickListener { onSend() }
    }
    private val buttons = LinearLayout(context).apply {
        addView(receive, LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f).apply { marginEnd = context.dp(8) })
        addView(send, LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f))
    }
    private val cancel = context.textButton(R.string.action_cancel_work) { VersionWork.cancel() }

    init {
        orientation = VERTICAL
        setPadding(0, context.dp(8), 0, context.dp(8))
        addView(title)
        addView(text)
        addView(publish, context.wide())
        addView(buttons, context.wide(top = 4))
        addView(cancel)
    }

    fun show(remote: GitRemote?) {
        val working = VersionWork.online != null
        val here = remote?.repo != null
        title.text = context.getString(R.string.github_at, remote?.repo.orEmpty())
        title.visibility = if (here) VISIBLE else GONE
        text.text = when {
            working -> context.workInWords()
            remote == null -> null
            !here -> context.getString(R.string.github_other_site, remote.shown)
            else -> context.countsInWords(remote)
        }
        text.visibility = if (text.text.isEmpty()) GONE else VISIBLE
        publish.visibility = if (remote == null && !working) VISIBLE else GONE
        buttons.visibility = if (here && !working) VISIBLE else GONE
        cancel.visibility = if (working) VISIBLE else GONE
        for (button in listOf(publish, receive)) button.isEnabled = !VersionWork.running
        send.isEnabled = !VersionWork.running && remote != null && remote.toSend > 0
    }

    private fun Context.countsInWords(remote: GitRemote): String {
        fun send() = resources.getQuantityString(R.plurals.versions_to_send, remote.toSend, remote.toSend)
        return when {
            remote.toSend > 0 && remote.toReceive > 0 -> getString(R.string.github_both, send(), remote.toReceive)
            remote.toSend > 0 -> send()
            remote.toReceive > 0 -> resources.getQuantityString(R.plurals.versions_to_receive, remote.toReceive, remote.toReceive)
            else -> getString(R.string.github_up_to_date)
        }
    }
}

/** "Enviando… 45%" */
fun Context.workInWords(): String {
    val what = getString(when (VersionWork.online) {
        VersionWork.Online.SEND -> R.string.github_sending
        VersionWork.Online.DOWNLOAD -> R.string.github_downloading
        else -> R.string.github_receiving
    })
    return VersionWork.percent?.let { "$what $it%" } ?: what
}

/** Shows a code to type at GitHub's site, and waits for it; [then], with the person in. */
fun Activity.signIn(github: GitHub, then: () -> Unit) {
    if (!github.available) return explain(getString(R.string.github_unavailable))
    val stopped = AtomicBoolean()
    val note = TextView(this).apply { setText(R.string.please_wait) }
    val shown = label(MaterialR.style.TextAppearance_Material3_HeadlineMedium).apply {
        typeface = Typeface.MONOSPACE
        gravity = Gravity.CENTER
        setTextIsSelectable(true)
        visibility = View.GONE
    }
    val box = LinearLayout(this).apply {
        orientation = LinearLayout.VERTICAL
        setPadding(dp(24), dp(12), dp(24), 0)
        addView(note, wide())
        addView(shown, wide(top = 16))
    }
    val dialog = MaterialAlertDialogBuilder(this)
        .setTitle(R.string.action_sign_in)
        .setView(ScrollView(this).apply { addView(box) })
        .setPositiveButton(R.string.action_open_github, null)
        .setNeutralButton(R.string.action_copy_code, null)
        .setNegativeButton(android.R.string.cancel, null)
        .setCancelable(false)  // a touch beside it would throw the code away
        .create()
    // Who sees the code could enter with it first.
    dialog.window?.setFlags(WindowManager.LayoutParams.FLAG_SECURE, WindowManager.LayoutParams.FLAG_SECURE)
    dialog.setOnDismissListener { stopped.set(true) }
    dialog.show()
    val open = dialog.getButton(AlertDialog.BUTTON_POSITIVE)
    val copy = dialog.getButton(AlertDialog.BUTTON_NEUTRAL)
    open.isEnabled = false
    copy.isEnabled = false

    fun show(code: DeviceCode) {
        fun copy() = (getSystemService(Context.CLIPBOARD_SERVICE) as ClipboardManager)
            .setPrimaryClip(ClipData.newPlainText(getString(R.string.action_sign_in), code.userCode))
        note.text = getString(R.string.github_code_note, code.page)
        shown.text = code.userCode
        shown.visibility = View.VISIBLE
        copy.isEnabled = true
        copy.setOnClickListener { copy() }
        open.isEnabled = true
        open.setOnClickListener {
            copy()
            openPage(code.page)
        }
    }

    thread(name = "mindstone-github") {
        val entered = try {
            val code = github.startLogin()
            runOnUiThread { if (dialog.isShowing) show(code) }
            github.waitFor(code) { stopped.get() }
        } catch (e: Exception) {
            runOnUiThread {
                if (!dialog.isShowing || isDestroyed) return@runOnUiThread
                dialog.dismiss()
                explain(e.message ?: e.toString())
            }
            return@thread
        }
        runOnUiThread {
            if (!entered || !dialog.isShowing || isDestroyed) return@runOnUiThread
            dialog.dismiss()
            then()
        }
    }
}

private fun Activity.openPage(page: String) {
    try {
        startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(page)))
    } catch (e: ActivityNotFoundException) {
        toast(getString(R.string.no_browser, page))
    }
}

/** Forgets the access, and says where to end it at the site too. */
fun Activity.signOut(github: GitHub, then: () -> Unit) =
    confirm(getString(R.string.github_sign_out_note), getString(R.string.action_sign_out)) {
        github.signOut()
        then()
    }

/** Asks for the repository to be made, and says what goes to it. */
fun Activity.askToPublish(project: Project, user: GitHubUser, then: (name: String, private: Boolean) -> Unit) {
    val files = ProjectStore.open(this).files
    val author = GitAuthor.load(files)
    val name = TextInputLayout(this).apply {
        hint = getString(R.string.repo_name)
        prefixText = "${user.login}/"
        addView(TextInputEditText(context).apply {
            id = R.id.repo_name
            setText(GitHubUrl.suggest(project.name))
            setSingleLine()
            doAfterTextChanged { error = null }
        })
    }
    val private = MaterialCheckBox(this).apply {
        setText(R.string.repo_private)
        isChecked = true
    }
    val hides = MaterialCheckBox(this).apply {
        setText(R.string.hide_email)
        visibility = if (author == null || author.email == user.privateEmail) View.GONE else View.VISIBLE
    }
    val box = LinearLayout(this).apply {
        orientation = LinearLayout.VERTICAL
        setPadding(dp(24), dp(12), dp(24), 0)
        addView(name, wide())
        addView(private, wide(top = 8))
        addView(TextView(context).apply { setText(R.string.publish_note) }, wide(top = 8))
        addView(hides, wide(top = 8))
    }
    val dialog = MaterialAlertDialogBuilder(this)
        .setTitle(R.string.action_publish_github)
        .setView(ScrollView(this).apply { addView(box) })
        .setPositiveButton(R.string.action_publish, null)
        .setNegativeButton(android.R.string.cancel, null)
        .create()
    dialog.setOnShowListener {
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener {
            val chosen = name.editText!!.text.toString().trim()
            if (!GitHubUrl.isValidName(chosen)) {
                name.error = getString(R.string.repo_bad_name)
                return@setOnClickListener
            }
            reporting {
                if (hides.isChecked && author != null) author.copy(email = user.privateEmail).save(files)
                dialog.dismiss()
                then(chosen, private.isChecked)
            }
        }
    }
    dialog.show()
}
