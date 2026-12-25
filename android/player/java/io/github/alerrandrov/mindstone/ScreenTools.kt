package io.github.alerrandrov.mindstone

import android.app.Activity
import android.content.Context
import android.os.Build
import kotlin.math.roundToInt

fun Context.dp(value: Int): Int = (value * resources.displayMetrics.density).roundToInt()

fun Context.color(id: Int): Int = getColor(id)

/** Android 11-14 need opting in; Android 15+ always draws behind the bars. */
@Suppress("DEPRECATION")
fun Activity.drawBehindSystemBars() {
    if (Build.VERSION.SDK_INT in Build.VERSION_CODES.R until Build.VERSION_CODES.VANILLA_ICE_CREAM) {
        window.setDecorFitsSystemWindows(false)
    }
}

/** [col] counts UTF-8 bytes from 1, like the terminal tool's messages. */
data class Diagnostic(val line: Int, val col: Int, val message: String)

/** Parses the "line\tcol\tmessage" lines produced by the native side. */
fun parseDiagnostics(text: String): List<Diagnostic> =
    text.lineSequence()
        .filter { it.isNotBlank() }
        .map { line ->
            val parts = line.split('\t', limit = 3)
            Diagnostic(
                parts[0].toIntOrNull() ?: 0,
                parts.getOrNull(1)?.toIntOrNull() ?: 0,
                parts.getOrElse(2) { "" },
            )
        }
        .toList()
