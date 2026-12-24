package io.github.alerrandrov.mindstone

import android.app.Activity
import android.view.ViewGroup
import android.widget.LinearLayout
import android.widget.Toast
import androidx.appcompat.app.AlertDialog
import com.google.android.material.dialog.MaterialAlertDialogBuilder
import com.google.android.material.textfield.TextInputEditText
import com.google.android.material.textfield.TextInputLayout

fun Activity.toast(text: String) = Toast.makeText(this, text, Toast.LENGTH_LONG).show()

/**
 * Asks for a name. [onOk] does the work: when it throws a
 * [ProjectException], the dialog shows why and stays open.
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
            }
        }
    }
    dialog.show()
}

fun Activity.confirm(message: String, action: String, onYes: () -> Unit) {
    MaterialAlertDialogBuilder(this)
        .setMessage(message)
        .setPositiveButton(action) { _, _ -> onYes() }
        .setNegativeButton(android.R.string.cancel, null)
        .show()
}

fun Activity.choose(title: String, items: List<String>, onChoice: (Int) -> Unit) {
    MaterialAlertDialogBuilder(this)
        .setTitle(title)
        .setItems(items.toTypedArray()) { _, which -> onChoice(which) }
        .show()
}
