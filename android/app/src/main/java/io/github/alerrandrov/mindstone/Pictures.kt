package io.github.alerrandrov.mindstone

import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Matrix
import android.media.ExifInterface
import java.io.IOException
import java.io.InputStream

/** Reads pictures of the phone: any kind that Android opens. Slow: call it off the main thread. */
object Pictures {
    /**
     * Photos have far more pixels than what they are used for, too many to
     * load whole: this one loads with at most [most] pixels, and halved as
     * many times as [enough] still accepts the size.
     * [open] gives the picture from the start, each time.
     */
    fun decode(open: () -> InputStream, most: Long, enough: (Int, Int) -> Boolean): Bitmap {
        val size = BitmapFactory.Options().apply { inJustDecodeBounds = true }
        open().use { BitmapFactory.decodeStream(it, null, size) }
        if (size.outWidth <= 0 || size.outHeight <= 0) throw notAPicture()
        val options = BitmapFactory.Options().apply { inSampleSize = 1 }
        while (enough(size.outWidth / (options.inSampleSize * 2), size.outHeight / (options.inSampleSize * 2)) ||
            size.outWidth.toLong() * size.outHeight / options.inSampleSize / options.inSampleSize > most
        ) options.inSampleSize *= 2
        return open().use { BitmapFactory.decodeStream(it, null, options) } ?: throw notAPicture()
    }

    /** Cameras save photos lying down and note how to turn them. */
    fun turn(open: () -> InputStream) = Matrix().apply {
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
