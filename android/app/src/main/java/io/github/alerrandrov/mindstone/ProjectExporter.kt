package io.github.alerrandrov.mindstone

import android.net.Uri
import android.os.Bundle
import android.provider.DocumentsContract
import androidx.activity.result.contract.ActivityResultContracts

/** Asks where to save a project's zip, and writes it. Make one while the screen is being created. */
class ProjectExporter(private val activity: IdeActivity) {
    // The system's file screen may outlive this one: remember what was asked.
    private var name: String? = activity.savedStateRegistry.consumeRestoredStateForKey(STATE)?.getString("name")

    private val pick = activity.registerForActivityResult(ActivityResultContracts.CreateDocument("application/zip")) { uri ->
        val project = name?.let { ProjectStore.open(activity).get(it) }
        name = null
        if (uri != null && project != null) write(project, uri)
    }

    init {
        activity.savedStateRegistry.registerSavedStateProvider(STATE) { Bundle().apply { putString("name", name) } }
    }

    fun start(project: Project) {
        name = project.name
        pick.launch(project.name + ".zip")
    }

    private fun write(project: Project, uri: Uri) {
        val resolver = activity.contentResolver
        activity.inBackground({
            try {
                val out = resolver.openOutputStream(uri, "wt") ?: throw ProjectException(activity.getString(R.string.cannot_write))
                out.use { ProjectZip.export(project, it) }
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
