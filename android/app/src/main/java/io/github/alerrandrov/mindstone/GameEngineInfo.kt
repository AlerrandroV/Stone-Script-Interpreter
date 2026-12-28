package io.github.alerrandrov.mindstone

import android.content.Context
import java.io.File
import java.io.IOException
import java.util.zip.ZipFile

/**
 * What `mindstone build` put in a game (see src/apk.cpp). [luaAt] is the
 * script and the line where Lua is first used, or null in a game without
 * it; [processors] are named as in project.cfg. A game with [network] uses
 * `http`, and so has the permission for the internet.
 */
data class GameEngineInfo(val luaAt: Pair<String, Int>?, val processors: List<String>, val network: Boolean = false) {
    /** Whether a phone runs it. [abis] are Build.SUPPORTED_ABIS. */
    fun runsOn(abis: List<String>) = processors.any { ABIS[it] in abis }

    fun describe(context: Context): String {
        val lua = luaAt?.let { (file, line) -> context.getString(R.string.engine_lua, file, line) }
            ?: context.getString(R.string.engine_no_lua)
        val phones = when {
            "arm64" !in processors -> R.string.engine_only_32
            "arm" !in processors -> R.string.engine_only_64
            else -> R.string.engine_all
        }
        return lua + " " + context.getString(phones) + if (network) " " + context.getString(R.string.engine_network) else ""
    }

    companion object {
        private val ABIS = mapOf("arm64" to "arm64-v8a", "arm" to "armeabi-v7a", "x86_64" to "x86_64", "x86" to "x86")

        /** Null for a game made before this was noted. */
        fun read(apk: File): GameEngineInfo? {
            val text = try {
                ZipFile(apk).use { zip ->
                    val entry = zip.getEntry("assets/mindstone-engine.txt") ?: return null
                    zip.getInputStream(entry).use { it.readBytes().toString(Charsets.UTF_8) }
                }
            } catch (e: IOException) {
                return null
            }
            val values = text.lines().filter { '=' in it }.associate { it.substringBefore('=').trim() to it.substringAfter('=').trim() }
            val lua = values["lua"].orEmpty()
            return GameEngineInfo(
                lua.takeIf { it.isNotEmpty() }?.let { it.substringBeforeLast(':') to (it.substringAfterLast(':').toIntOrNull() ?: 0) },
                values["processors"].orEmpty().split(',').map { it.trim() }.filter { it.isNotEmpty() },
                values["network"].orEmpty().isNotEmpty(),
            )
        }
    }
}
