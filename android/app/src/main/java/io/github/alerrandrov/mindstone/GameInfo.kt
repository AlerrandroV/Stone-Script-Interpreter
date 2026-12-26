package io.github.alerrandrov.mindstone

/**
 * How the project's game is presented and identified, kept in project.cfg
 * so it goes along with the project. [packageName] is chosen at the first
 * APK and never changes: with another one, Android would see another app
 * instead of an update. [versionCode] is the one of the last APK.
 */
data class GameInfo(
    val name: String,
    val version: String,
    val versionCode: Int,
    val packageName: String?,
    val icon: String?,
)
