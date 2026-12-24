package io.github.alerrandrov.mindstone

import android.net.Uri
import android.os.Build
import android.provider.DocumentsContract
import android.text.InputType
import android.view.View
import android.view.ViewGroup
import android.view.WindowManager
import android.widget.LinearLayout
import android.widget.TextView
import androidx.activity.result.contract.ActivityResultContracts
import androidx.annotation.VisibleForTesting
import androidx.appcompat.app.AlertDialog
import androidx.core.widget.doAfterTextChanged
import androidx.lifecycle.ViewModel
import androidx.lifecycle.ViewModelProvider
import com.google.android.material.dialog.MaterialAlertDialogBuilder
import com.google.android.material.textfield.TextInputEditText
import com.google.android.material.textfield.TextInputLayout
import java.io.ByteArrayOutputStream
import kotlin.concurrent.thread

/**
 * Saving and restoring the signing key, from the menus. Make one while the
 * screen is being created. The password is only in the dialog and in an
 * array that is cleared after use; it is never kept nor shown in messages.
 */
class KeyCopies(private val activity: IdeActivity, private val onChange: () -> Unit) {
    /** The copy, already closed with the password, while the user chooses where to put it. */
    class Pending : ViewModel() {
        var copy: ByteArray? = null
    }

    private val keys = SigningKeys(activity.filesDir)
    private val pending get() = ViewModelProvider(activity)[Pending::class.java]

    private val pickPlace = activity.registerForActivityResult(ActivityResultContracts.CreateDocument(MIME)) { uri ->
        val copy = pending.copy
        pending.copy = null
        if (uri != null) write(copy, uri)
    }

    private val pickCopy = activity.registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        if (uri != null) restoreFrom(uri)
    }

    /** What can be done with the key. */
    fun show() {
        MaterialAlertDialogBuilder(activity)
            .setTitle(R.string.signing_key)
            .setMessage(if (keys.exists) R.string.key_about else R.string.key_none)
            .setNeutralButton(R.string.action_restore) { _, _ -> restore() }
            .setNegativeButton(android.R.string.cancel, null)
            .apply { if (keys.exists) setPositiveButton(R.string.action_save_copy) { _, _ -> save() } }
            .show()
    }

    /** Straight to the file with the copy. */
    fun restore() = pickCopy.launch(arrayOf("*/*"))

    fun save() = askPassword(R.string.action_save_copy, R.string.key_password_new, twice = true, { password ->
        ByteArrayOutputStream().also { keys.export(password, it) }.toByteArray()
    }) { copy ->
        pending.copy = copy
        pickPlace.launch(FILE_NAME)
    }

    @VisibleForTesting
    fun write(copy: ByteArray?, uri: Uri) {
        val resolver = activity.contentResolver
        activity.inBackground({
            // The user may have chosen the file of an older copy.
            val hadContent = runCatching { resolver.openInputStream(uri)?.use { it.read() >= 0 } }.getOrNull() ?: false
            // Android may close the app while the file screen is open.
            if (copy == null) {
                if (!hadContent) runCatching { DocumentsContract.deleteDocument(resolver, uri) }
                throw ProjectException(activity.getString(R.string.key_copy_lost))
            }
            try {
                val out = resolver.openOutputStream(uri, "wt") ?: throw ProjectException(activity.getString(R.string.cannot_write))
                out.use { it.write(copy) }
                val saved = resolver.openInputStream(uri)?.use { it.readBytes() }
                if (saved == null || !saved.contentEquals(copy)) throw ProjectException(activity.getString(R.string.cannot_write))
                keys.markBackedUp()
            } catch (e: Exception) {
                // The older copy may be ruined: ask for one again.
                if (hadContent) keys.forgetBackup() else runCatching { DocumentsContract.deleteDocument(resolver, uri) }
                throw e
            }
        }) {
            activity.toast(activity.getString(R.string.key_copy_saved))
            onChange()
        }
    }

    @VisibleForTesting
    fun restoreFrom(uri: Uri) = askPassword(R.string.action_restore, R.string.key_password_old, twice = false, { password ->
        val input = activity.contentResolver.openInputStream(uri)
            ?: throw ProjectException(activity.getString(R.string.cannot_read))
        input.use { keys.read(it, password) } to runCatching { keys.fingerprint() }.getOrNull()
    }) { (restored, current) ->
        // A key that cannot be read any more is also worth a question.
        if (!keys.exists || restored.fingerprint == current) replace(restored)
        else activity.confirm(activity.getString(R.string.key_replace), activity.getString(R.string.action_replace_key)) { replace(restored) }
    }

    private fun replace(key: SigningKeys.Restored) = activity.inBackground({ keys.replace(key) }) {
        activity.toast(activity.getString(R.string.key_restored))
        onChange()
    }

    /** Asks for the password; [work] uses it off the main thread, and what goes wrong is shown in the dialog. */
    private fun <T> askPassword(title: Int, message: Int, twice: Boolean, work: (CharArray) -> T, done: (T) -> Unit) {
        val first = passwordField(R.string.password)
        val second = passwordField(R.string.password_again)
        val box = LinearLayout(activity).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(activity.dp(24), activity.dp(12), activity.dp(24), 0)
            addView(TextView(activity).apply {
                setText(message)
                setPadding(0, 0, 0, activity.dp(12))
            })
            for (field in if (twice) listOf(first, second) else listOf(first)) {
                addView(field, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT))
            }
        }
        val dialog = MaterialAlertDialogBuilder(activity)
            .setTitle(title)
            .setView(android.widget.ScrollView(activity).apply { addView(box) })
            .setPositiveButton(android.R.string.ok, null)
            .setNegativeButton(android.R.string.cancel, null)
            .create()
        dialog.window?.setFlags(WindowManager.LayoutParams.FLAG_SECURE, WindowManager.LayoutParams.FLAG_SECURE)
        dialog.setOnDismissListener { for (field in listOf(first, second)) field.editText?.text?.clear() }
        dialog.setOnShowListener {
            first.requestFocus()
            val ok = dialog.getButton(AlertDialog.BUTTON_POSITIVE)
            ok.setOnClickListener {
                val password = chars(first)
                val again = chars(second)
                val same = !twice || password.contentEquals(again)
                again.fill('\u0000')
                if (!same) {
                    password.fill('\u0000')
                    second.error = activity.getString(R.string.passwords_differ)
                    return@setOnClickListener
                }
                ok.isEnabled = false
                thread(name = "mindstone-key") {
                    val result = runCatching { work(password) }
                    password.fill('\u0000')
                    activity.runOnUiThread {
                        if (!dialog.isShowing || activity.isDestroyed) return@runOnUiThread
                        ok.isEnabled = true
                        val problem = result.exceptionOrNull()
                        if (problem == null) {
                            dialog.dismiss()
                            done(result.getOrThrow())
                        } else {
                            // Only our own messages: others could carry anything.
                            first.error = (problem as? ProjectException)?.message ?: activity.getString(R.string.cannot_read)
                        }
                    }
                }
            }
        }
        dialog.show()
    }

    private fun passwordField(hint: Int) = TextInputLayout(activity).apply {
        this.hint = activity.getString(hint)
        endIconMode = TextInputLayout.END_ICON_PASSWORD_TOGGLE
        addView(TextInputEditText(context).apply {
            inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_VARIATION_PASSWORD
            isSaveEnabled = false
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) importantForAutofill = View.IMPORTANT_FOR_AUTOFILL_NO
            doAfterTextChanged { error = null }
        })
    }

    private fun chars(field: TextInputLayout): CharArray {
        val text = field.editText?.text ?: return CharArray(0)
        return CharArray(text.length).also { text.getChars(0, text.length, it, 0) }
    }

    private companion object {
        const val MIME = "application/x-pkcs12"
        const val FILE_NAME = "mindstone-chave.p12"
    }
}
