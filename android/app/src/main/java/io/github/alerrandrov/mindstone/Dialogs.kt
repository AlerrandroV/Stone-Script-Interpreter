package io.github.alerrandrov.mindstone

import android.app.Activity
import android.net.Uri
import android.os.Handler
import android.os.Looper
import android.provider.OpenableColumns
import android.view.ViewGroup
import android.widget.LinearLayout
import android.widget.Toast
import androidx.appcompat.app.AlertDialog
import com.google.android.material.dialog.MaterialAlertDialogBuilder
import com.google.android.material.textfield.TextInputEditText
import com.google.android.material.textfield.TextInputLayout
import java.io.IOException
import kotlin.concurrent.thread

fun Activity.toast(text: String) = Toast.makeText(this, text, Toast.LENGTH_LONG).show()

/**
 * Asks for a name. [onOk] does the work: when it fails, the dialog shows
 * why and stays open.
 */
fun Activity.askName(title: String, initial: String, hint: String, onOk: (String) -> Unit) {
    val field = TextInputLayout(this).apply { this.hint = hint }
    val input = TextInputEditText(field.context).apply {
        setText(initial)
        setSingleLine()
        // The extension stays when the name is typed over.
        setSelection(0, initial.lastIndexOf('.').takeIf { it > 0 } ?: initial.length)
    }
    field.addView(input)
    val box = LinearLayout(this).apply {
        setPadding(dp(24), dp(12), dp(24), 0)
        addView(field, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT))
    }
    val dialog = MaterialAlertDialogBuilder(this)
        .setTitle(title)
        .setView(box)
        .setPositiveButton(android.R.string.ok, null)
        .setNegativeButton(android.R.string.cancel, null)
        .create()
    dialog.setOnShowListener {
        input.requestFocus()
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener {
            try {
                onOk(input.text.toString().trim())
                dialog.dismiss()
            } catch (e: ProjectException) {
                field.error = e.message
            } catch (e: IOException) {
                field.error = getString(R.string.io_error, e.message.orEmpty())
            }
        }
    }
    dialog.show()
}

/** Calls [run] with the project's main script, asking which one it is the first time. */
fun Activity.withMain(project: Project, run: (String) -> Unit) {
    project.main()?.let { return run(it) }
    val scripts = project.mainCandidates()
    if (scripts.isEmpty()) return toast(getString(R.string.no_script_to_run))
    choose(getString(R.string.choose_main), scripts) { which ->
        reporting {
            project.setMain(scripts[which])
            run(scripts[which])
        }
    }
}

fun Activity.confirm(message: String, action: String, onYes: () -> Unit) {
    MaterialAlertDialogBuilder(this)
        .setMessage(message)
        .setPositiveButton(action) { _, _ -> onYes() }
        .setNegativeButton(android.R.string.cancel, null)
        .show()
}

/** For a text too long for a [toast], which Android cuts after two lines. */
fun Activity.explain(message: String) {
    MaterialAlertDialogBuilder(this).setMessage(message).setPositiveButton(android.R.string.ok, null).show()
}

/** Shows why something could not be done, instead of closing the app. */
fun Activity.reporting(work: () -> Unit) {
    try {
        work()
    } catch (e: ProjectException) {
        toast(e.message.orEmpty())
    } catch (e: IOException) {
        toast(getString(R.string.io_error, e.message.orEmpty()))
    }
}

/** Does slow work off the main thread, with a "please wait" if it takes long; then [done], if the screen is still there. */
fun <T> Activity.inBackground(work: () -> T, done: (T) -> Unit) {
    val main = Handler(Looper.getMainLooper())
    val wait = MaterialAlertDialogBuilder(this).setMessage(R.string.please_wait).setCancelable(false).create()
    val showWait = Runnable { if (!isFinishing && !isDestroyed) wait.show() }
    main.postDelayed(showWait, 400)
    thread(name = "mindstone-files") {
        val result = runCatching(work)
        main.post {
            main.removeCallbacks(showWait)
            if (isDestroyed) return@post
            wait.dismiss()
            reporting {
                result.exceptionOrNull()?.let { throw if (it is Error || it is ProjectException) it else IOException(it.message, it) }
                done(result.getOrThrow())
            }
        }
    }
}

/** The name another app gives a document. */
fun Activity.displayName(uri: Uri, fallback: String): String =
    contentResolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { c ->
        if (c.moveToFirst()) c.getString(0) else null
    } ?: fallback

fun Activity.choose(title: String, items: List<String>, onChoice: (Int) -> Unit) {
    MaterialAlertDialogBuilder(this)
        .setTitle(title)
        .setItems(items.toTypedArray()) { _, which -> onChoice(which) }
        .show()
}
