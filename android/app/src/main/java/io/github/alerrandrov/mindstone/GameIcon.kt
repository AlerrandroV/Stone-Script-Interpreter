package io.github.alerrandrov.mindstone

import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Matrix
import android.graphics.Paint
import java.io.File
import java.io.IOException
import java.io.InputStream
import kotlin.math.min

/** Turns a picture into the game's icon: a square PNG, cut from the middle, in the project. */
object GameIcon {
    /** What the largest screens show of an icon (108dp at 4x). */
    const val SIZE = 432
    private const val MAX_PIXELS = 8_000_000L

    /** [open] gives the picture from the start, each time. Slow: call it off the main thread. */
    fun choose(project: Project, open: () -> InputStream): String {
        val icon = draw(open)
        // Only the icon chosen before is replaced: the project may have a picture with this name.
        val rel = project.gameInfo().icon ?: free(project)
        val file = project.file(rel)
        val tmp = File(file.parentFile, ".${file.name}.tmp")
        try {
            tmp.outputStream().use { if (!icon.compress(Bitmap.CompressFormat.PNG, 100, it)) throw IOException("PNG") }
            moveFile(tmp, file)
        } finally {
            tmp.delete()
            icon.recycle()
        }
        project.saveGameInfo(project.gameInfo().copy(icon = rel))
        return rel
    }

    private fun free(project: Project): String =
        generateSequence(1) { it + 1 }.map { if (it == 1) "icone.png" else "icone$it.png" }.first { !project.file(it).exists() }

    private fun draw(open: () -> InputStream): Bitmap {
        val picture = Pictures.decode(open, MAX_PIXELS) { w, h -> min(w, h) >= SIZE }
        val scale = SIZE / min(picture.width, picture.height).toFloat()
        val place = Matrix().apply {
            postTranslate(-picture.width / 2f, -picture.height / 2f)
            postConcat(Pictures.turn(open))
            postScale(scale, scale)
            postTranslate(SIZE / 2f, SIZE / 2f)
        }
        val icon = Bitmap.createBitmap(SIZE, SIZE, Bitmap.Config.ARGB_8888)
        Canvas(icon).drawBitmap(picture, place, Paint(Paint.FILTER_BITMAP_FLAG or Paint.ANTI_ALIAS_FLAG))
        picture.recycle()
        return icon
    }
}
