package io.github.alerrandrov.mindstone

import android.graphics.Bitmap
import android.graphics.drawable.BitmapDrawable
import android.os.Handler
import android.os.Looper
import android.text.InputType
import android.view.Gravity
import android.view.ViewGroup
import android.widget.ImageView
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import androidx.appcompat.app.AlertDialog
import androidx.core.widget.doAfterTextChanged
import com.google.android.material.dialog.MaterialAlertDialogBuilder
import com.google.android.material.textfield.TextInputEditText
import com.google.android.material.textfield.TextInputLayout
import java.util.concurrent.Executors

/** Asks the name and the width of a picture, showing how it will look, and writes its script. */
class ImageDialog(
    private val activity: ProjectActivity,
    private val project: Project,
    private val pictures: ImageImport.Loaded,
    private val copy: () -> Unit,
    private val created: () -> Unit,
) {
    private val worker = Executors.newSingleThreadExecutor()
    private val main = Handler(Looper.getMainLooper())
    private val name = field(R.string.image_name, freeName())
    private val width = field(R.string.image_width, pictures.suggestedWidth.toString()).apply {
        editText!!.inputType = InputType.TYPE_CLASS_NUMBER
    }
    private val preview = ImageView(activity).apply {
        contentDescription = activity.getString(R.string.image_preview)
        adjustViewBounds = true
        maxHeight = activity.dp(260)
    }
    private val size = TextView(activity).apply { gravity = Gravity.CENTER }
    private lateinit var dialog: AlertDialog
    private var asked = 0  // the last width asked for: older answers are dropped

    fun show() {
        val box = LinearLayout(activity).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(activity.dp(24), activity.dp(12), activity.dp(24), 0)
        }
        for (v in listOf(name, width, preview, size)) {
            box.addView(v, LinearLayout.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT).apply {
                bottomMargin = activity.dp(8)
            })
        }
        val frames = pictures.frames.size
        dialog = MaterialAlertDialogBuilder(activity)
            .setTitle(if (frames > 1) activity.getString(R.string.image_title_frames, frames) else activity.getString(R.string.image_title))
            .setView(ScrollView(activity).apply { addView(box) })
            .setPositiveButton(R.string.image_create, null)
            .setNeutralButton(R.string.image_copy) { _, _ -> copy() }
            .setNegativeButton(android.R.string.cancel, null)
            .setOnDismissListener { worker.shutdown() }
            .create()
        dialog.setOnShowListener {
            dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener { activity.reporting { create() } }
        }
        width.editText!!.doAfterTextChanged { showPreview() }
        name.editText!!.doAfterTextChanged { name.error = null }
        dialog.show()
        showPreview()
    }

    private fun field(label: Int, text: String) = TextInputLayout(activity).apply {
        hint = activity.getString(label)
        addView(TextInputEditText(context).apply {
            setSingleLine()
            setText(text)
        })
    }

    private fun freeName() = project.freeName("", pictures.name + ".ss").removeSuffix(".ss")

    private fun chosenWidth(): Int? {
        val n = width.editText!!.text.toString().toIntOrNull()?.takeIf { it in 1..ImageImport.MAX_WIDTH }
        width.error = if (n == null) activity.getString(R.string.image_bad_width) else null
        return n
    }

    private fun convert(name: String, chars: Int) =
        NativeTools.convertImages(pictures.frames, pictures.width, pictures.height, name, chars)

    private fun showPreview() {
        val turn = ++asked
        val chars = chosenWidth() ?: return
        worker.execute {
            if (turn != asked) return@execute
            val (script, error) = convert("imagem", chars)
            val shown = if (error.isEmpty()) NativeTools.previewImage(script) else null
            main.post { if (turn == asked && !activity.isDestroyed) draw(shown, script, error) }
        }
    }

    private fun draw(shown: IntArray?, script: String, error: String) {
        if (shown == null) {
            preview.setImageDrawable(null)
            size.text = error
            return
        }
        val bitmap = Bitmap.createBitmap(shown, 2, shown[0], shown[0], shown[1], Bitmap.Config.ARGB_8888)
        preview.setImageDrawable(BitmapDrawable(activity.resources, bitmap).apply { isFilterBitmap = false })
        size.text = activity.getString(R.string.image_size, shown[0] / 2, shown[1] / 4, (script.length + 1023) / 1024)
    }

    private fun create() {
        val typed = name.editText!!.text.toString().trim()
        val chars = chosenWidth() ?: return
        if (!ImageImport.isValidName(typed)) {
            name.error = activity.getString(R.string.image_bad_name)
            return
        }
        if (project.file("$typed.ss").exists()) {
            name.error = activity.getString(R.string.image_name_used)
            return
        }
        activity.inBackground({
            val (script, error) = convert(typed, chars)
            if (error.isNotEmpty()) throw ProjectException(error)
            project.createFile("$typed.ss", script)
        }) {
            dialog.dismiss()
            created()
            activity.explain(activity.getString(R.string.image_created, typed, if (pictures.frames.size > 1) ", time / 6" else ""))
        }
    }
}
