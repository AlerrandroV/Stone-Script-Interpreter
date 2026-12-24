package io.github.alerrandrov.mindstone

import android.net.Uri
import android.os.Bundle
import android.provider.DocumentsContract
import android.widget.LinearLayout
import android.widget.TextView
import androidx.activity.result.contract.ActivityResultContracts
import androidx.annotation.VisibleForTesting
import com.google.android.material.checkbox.MaterialCheckBox
import com.google.android.material.dialog.MaterialAlertDialogBuilder

/** Asks where to save a project's zip, and writes it. Make one while the screen is being created. */
class ProjectExporter(private val activity: IdeActivity) {
    // The system's file screen may outlive this one: remember what was asked.
    private var name: String?
    private var history: Boolean

    private val pick = activity.registerForActivityResult(ActivityResultContracts.CreateDocument("application/zip")) { uri ->
        val project = name?.let { ProjectStore.open(activity).get(it) }
        name = null
        if (uri != null && project != null) write(project, uri)
    }

    init {
        val saved = activity.savedStateRegistry.consumeRestoredStateForKey(STATE)
        name = saved?.getString("name")
        history = saved?.getBoolean("history", true) ?: true
        activity.savedStateRegistry.registerSavedStateProvider(STATE) {
            Bundle().apply {
                putString("name", name)
                putBoolean("history", history)
            }
        }
    }

    /** A project with versions may go without them: they tell who made them, and show what was removed. */
    fun start(project: Project) {
        if (!Versions(ProjectStore.open(activity), project).started) return choosePlace(project, true)
        val include = MaterialCheckBox(activity).apply {
            setText(R.string.include_history)
            isChecked = true
            minimumHeight = activity.dp(48)
        }
        MaterialAlertDialogBuilder(activity)
            .setTitle(R.string.action_export_zip)
            .setView(LinearLayout(activity).apply {
                orientation = LinearLayout.VERTICAL
                setPadding(context.dp(24), context.dp(12), context.dp(24), 0)
                addView(include, context.wide())
                addView(TextView(context).apply { setText(R.string.include_history_note) }, context.wide())
            })
            .setPositiveButton(R.string.action_export_now) { _, _ -> choosePlace(project, include.isChecked) }
            .setNegativeButton(android.R.string.cancel, null)
            .show()
    }

    private fun choosePlace(project: Project, history: Boolean) {
        name = project.name
        this.history = history
        pick.launch(project.name + ".zip")
    }

    @VisibleForTesting
    fun write(project: Project, uri: Uri) {
        val resolver = activity.contentResolver
        val history = history
        activity.inBackground({
            try {
                val out = resolver.openOutputStream(uri, "wt") ?: throw ProjectException(activity.getString(R.string.cannot_write))
                out.use { ProjectZip.export(project, it, history) }
            } catch (e: Exception) {
                // Half a zip would look like a good copy.
                runCatching { DocumentsContract.deleteDocument(resolver, uri) }
                throw e
            }
        }) { activity.toast(activity.getString(R.string.project_exported)) }
    }

    private companion object {
        const val STATE = "project-exporter"
    }
}
