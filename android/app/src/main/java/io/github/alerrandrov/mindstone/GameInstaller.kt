package io.github.alerrandrov.mindstone

import android.annotation.SuppressLint
import android.app.Activity
import android.content.Context
import android.content.Intent
import android.content.pm.PackageInfo
import android.content.pm.PackageManager
import android.net.Uri
import android.os.Build
import android.provider.Settings
import androidx.core.content.FileProvider
import java.io.File

/** Hands games to Android: its installer and its share sheet. */
object GameInstaller {
    /** Why Android would refuse an APK: on this phone, or as an update of what is installed. */
    enum class Conflict { OTHER_PROCESSOR, OTHER_SIGNATURE, NEWER_INSTALLED }

    fun mime(file: File) =
        if (file.extension == BuildTarget.APK.extension) "application/vnd.android.package-archive" else "text/html"

    fun uri(context: Context, file: File): Uri =
        FileProvider.getUriForFile(context, context.packageName + ".files", file)

    /** Null when nothing is in the way. Reads the APK: call it off the main thread. */
    fun conflict(context: Context, file: File): Conflict? {
        if (GameEngineInfo.read(file)?.runsOn(Build.SUPPORTED_ABIS.toList()) == false) return Conflict.OTHER_PROCESSOR
        val packages = context.packageManager
        val game = packages.getPackageArchiveInfo(file.path, SIGNATURES) ?: return null
        val installed = installed(context, game.packageName) ?: return null
        return when {
            signatures(game) != signatures(installed) -> Conflict.OTHER_SIGNATURE
            code(game) < code(installed) -> Conflict.NEWER_INSTALLED
            else -> null
        }
    }

    /** The version code of an installed game, or 0. */
    fun installedCode(context: Context, packageName: String): Int = installed(context, packageName)?.let { code(it) } ?: 0

    /** Before Android 8 the installer itself deals with the permission. */
    fun allowed(context: Context) =
        Build.VERSION.SDK_INT < Build.VERSION_CODES.O || context.packageManager.canRequestPackageInstalls()

    /** Where the user lets MindStone install apps. Android 8 and later: before that it is always allowed. */
    @SuppressLint("InlinedApi")
    fun permissionScreen(context: Context) =
        Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES, Uri.fromParts("package", context.packageName, null))

    /** Where the user can uninstall an app. */
    fun detailsScreen(packageName: String) =
        Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, Uri.fromParts("package", packageName, null))

    fun install(activity: Activity, file: File) = activity.startActivity(
        Intent(Intent.ACTION_VIEW)
            .setDataAndType(uri(activity, file), mime(file))
            .addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION),
    )

    fun share(activity: Activity, file: File) {
        val uri = uri(activity, file)
        val send = Intent(Intent.ACTION_SEND).setType(mime(file))
            .putExtra(Intent.EXTRA_STREAM, uri)
            .addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
        send.clipData = android.content.ClipData.newRawUri(file.name, uri)
        activity.startActivity(Intent.createChooser(send, activity.getString(R.string.action_share)))
    }

    // The newer names of these do not read APK files before Android 9.
    @Suppress("DEPRECATION")
    private const val SIGNATURES = PackageManager.GET_SIGNATURES

    private fun installed(context: Context, name: String): PackageInfo? = try {
        context.packageManager.getPackageInfo(name, SIGNATURES)
    } catch (e: PackageManager.NameNotFoundException) {
        null
    }

    @Suppress("DEPRECATION")
    private fun signatures(info: PackageInfo) = info.signatures.orEmpty().toSet()

    @Suppress("DEPRECATION")
    private fun code(info: PackageInfo) = info.versionCode
}
