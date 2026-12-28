package io.github.alerrandrov.mindstone

import android.graphics.Bitmap
import android.graphics.Matrix
import java.io.InputStream
import java.text.Normalizer
import kotlin.math.min

/** Pictures of the phone on their way to a script that draws them with characters (SPEC 14.4). */
object ImageImport {
    /** The widest script, in characters, each with two dots. */
    const val MAX_WIDTH = 500
    /** All the frames together, in dots: what a script can have. */
    private const val MAX_PIXELS = 8_000_000L
    private const val USUAL_WIDTH = 40

    /** The frames, all of [width] x [height] pixels, and a name for the script. */
    class Loaded(val name: String, val width: Int, val height: Int, val frames: Array<IntArray>) {
        /** One dot for each pixel; big pictures, as wide as a phone's screen. */
        val suggestedWidth = min((width + 1) / 2, USUAL_WIDTH)
    }

    fun isPicture(type: String?) = type != null && type.startsWith("image/") && !type.startsWith("image/svg")

    /** Reads the pictures, with their names. Slow: call it off the main thread. */
    fun load(pictures: List<Pair<String, () -> InputStream>>): Loaded {
        // Files chosen together come in any order: frame2 goes before frame10.
        val sorted = pictures.sortedWith(compareBy { inOrder(it.first) })
        val each = MAX_PIXELS / sorted.size
        var width = 0
        var height = 0
        val frames = sorted.map { (_, open) ->
            val picture = small(open, each)
            if (width == 0) {
                width = picture.width
                height = picture.height
            } else if (picture.width != width || picture.height != height) {
                throw DifferentSizes()
            }
            IntArray(width * height).also {
                picture.getPixels(it, 0, width, 0, 0, width, height)
                picture.recycle()
            }
        }
        return Loaded(nameFor(sorted[0].first, sorted.size > 1), width, height, frames.toTypedArray())
    }

    /** With no more pixels than the dots it can have. A picture that is small stays as it is. */
    private fun small(open: () -> InputStream, most: Long): Bitmap {
        val side = 2 * MAX_WIDTH
        // Halved while it is loaded, and then the rest of the way: a filter only sees the pixels beside each one.
        val picture = Pictures.decode(open, 4 * most) { w, h -> w >= side || h >= 2 * side || w.toLong() * h >= most }
        val scale = min(min(side / picture.width.toFloat(), 2 * side / picture.height.toFloat()),
            kotlin.math.sqrt(most / (picture.width.toFloat() * picture.height)))
        val place = Pictures.turn(open)
        if (scale < 1) place.postScale(scale, scale)
        if (place.isIdentity) return picture
        return Bitmap.createBitmap(picture, 0, 0, picture.width, picture.height, Matrix(place), scale < 1).also {
            if (it !== picture) picture.recycle()
        }
    }

    /** So that numbers inside names compare as numbers. */
    internal fun inOrder(name: String) = name.lowercase().replace(Regex("\\d+")) { it.value.trimStart('0').padStart(12, '0') }

    /** As image_name in the engine makes it, without the accents. */
    internal fun nameFor(file: String, sequence: Boolean): String {
        val plain = Normalizer.normalize(file.substringBeforeLast('.'), Normalizer.Form.NFD).replace(Regex("\\p{M}+"), "")
        var name = plain.replace(Regex("[^A-Za-z0-9]+"), "_").trim('_')
        if (sequence) name = name.trimEnd { it == '_' || it in '0'..'9' }
        name = name.take(40).trimEnd('_')
        return if (name.isEmpty()) "imagem" else if (name[0] in '0'..'9') "imagem_$name" else name
    }

    /** It is a file and also a variable. */
    fun isValidName(name: String) = name.length <= 50 && Regex("[A-Za-z][A-Za-z0-9_]*").matches(name)
}

class DifferentSizes : ProjectException("Para serem os quadros de uma animação, as imagens precisam ter o mesmo tamanho. Copiar os arquivos para o projeto?")
