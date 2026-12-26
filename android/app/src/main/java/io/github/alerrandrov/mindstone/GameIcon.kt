package io.github.alerrandrov.mindstone

import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Canvas
import android.graphics.Matrix
import android.graphics.Paint
import android.media.ExifInterface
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
        val size = BitmapFactory.Options().apply { inJustDecodeBounds = true }
        open().use { BitmapFactory.decodeStream(it, null, size) }
        if (size.outWidth <= 0 || size.outHeight <= 0) throw notAPicture()
        // Photos have far more pixels than an icon, too many to load whole.
        val options = BitmapFactory.Options().apply { inSampleSize = 1 }
        while (min(size.outWidth, size.outHeight) / (options.inSampleSize * 2) >= SIZE ||
            size.outWidth.toLong() * size.outHeight / options.inSampleSize / options.inSampleSize > MAX_PIXELS
        ) options.inSampleSize *= 2
        val picture = open().use { BitmapFactory.decodeStream(it, null, options) } ?: throw notAPicture()

        val scale = SIZE / min(picture.width, picture.height).toFloat()
        val place = Matrix().apply {
            postTranslate(-picture.width / 2f, -picture.height / 2f)
            postConcat(turn(open))
            postScale(scale, scale)
            postTranslate(SIZE / 2f, SIZE / 2f)
        }
        val icon = Bitmap.createBitmap(SIZE, SIZE, Bitmap.Config.ARGB_8888)
        Canvas(icon).drawBitmap(picture, place, Paint(Paint.FILTER_BITMAP_FLAG or Paint.ANTI_ALIAS_FLAG))
        picture.recycle()
        return icon
    }

    /** Cameras save photos lying down and note how to turn them. */
    private fun turn(open: () -> InputStream) = Matrix().apply {
        val how = try {
            open().use { ExifInterface(it) }.getAttributeInt(ExifInterface.TAG_ORIENTATION, 0)
        } catch (e: IOException) {
            0  // a kind of picture without the note
        }
        when (how) {
            ExifInterface.ORIENTATION_FLIP_HORIZONTAL -> postScale(-1f, 1f)
            ExifInterface.ORIENTATION_ROTATE_180 -> postRotate(180f)
            ExifInterface.ORIENTATION_FLIP_VERTICAL -> postScale(1f, -1f)
            ExifInterface.ORIENTATION_TRANSPOSE -> { postRotate(90f); postScale(-1f, 1f) }
            ExifInterface.ORIENTATION_ROTATE_90 -> postRotate(90f)
            ExifInterface.ORIENTATION_TRANSVERSE -> { postRotate(270f); postScale(-1f, 1f) }
            ExifInterface.ORIENTATION_ROTATE_270 -> postRotate(270f)
        }
    }

    private fun notAPicture() = ProjectException("O arquivo escolhido não é uma imagem que o Android saiba abrir")
}
