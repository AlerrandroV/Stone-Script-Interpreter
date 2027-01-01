package io.github.alerrandrov.mindstone

import android.Manifest
import android.app.Activity
import android.content.ActivityNotFoundException
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.os.Build
import android.os.Environment
import android.provider.Settings
import androidx.core.net.toUri

/**
 * The phone's own files (/sdcard), for the terminal and the scripts. Only
 * when the person asks: with it, every script run here reaches them too.
 */
object SharedFiles {
    private val PERMISSIONS = arrayOf(Manifest.permission.READ_EXTERNAL_STORAGE, Manifest.permission.WRITE_EXTERNAL_STORAGE)

    fun allowed(context: Context): Boolean =
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) Environment.isExternalStorageManager()
        else PERMISSIONS.all { context.checkSelfPermission(it) == PackageManager.PERMISSION_GRANTED }

    /** Opens Android's own question; the answer is seen when the screen comes back. */
    fun ask(activity: Activity) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R) return activity.requestPermissions(PERMISSIONS, 1)
        try {
            activity.startActivity(Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION, "package:${activity.packageName}".toUri()))
        } catch (_: ActivityNotFoundException) {  // some phones only have the list of apps
            activity.startActivity(Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION))
        }
    }

    /** Whether a folder or a command line is about them. */
    fun mentioned(text: String): Boolean = PLACE.containsMatchIn(text)

    private val PLACE = Regex("""(^|[\s"'=:])/(sdcard|storage|mnt/sdcard)(/|$|[\s"'])""")
}
