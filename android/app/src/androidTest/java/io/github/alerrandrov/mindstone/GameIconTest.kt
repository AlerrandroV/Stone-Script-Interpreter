package io.github.alerrandrov.mindstone

import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.media.ExifInterface
import androidx.test.ext.junit.runners.AndroidJUnit4
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Assert.fail
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File

/** Any picture of the phone becomes a square PNG in the project. */
@RunWith(AndroidJUnit4::class)
class GameIconTest : UiTest() {
    /** A picture with vertical stripes of these colors. */
    private fun picture(width: Int, height: Int, vararg stripes: Int, config: Bitmap.Config = Bitmap.Config.ARGB_8888): Bitmap {
        val b = Bitmap.createBitmap(width, height, config)
        val canvas = Canvas(b)
        val paint = Paint()
        for ((i, color) in stripes.withIndex()) {
            paint.color = color
            canvas.drawRect(width * i / stripes.size.toFloat(), 0f, width * (i + 1) / stripes.size.toFloat(), height.toFloat(), paint)
        }
        return b
    }

    private fun save(b: Bitmap, format: Bitmap.CompressFormat): File =
        File(context.cacheDir, "figura").apply { outputStream().use { b.compress(format, 95, it) } }.also { b.recycle() }

    private fun iconOf(p: Project, file: File): Bitmap {
        val rel = GameIcon.choose(p) { file.inputStream() }
        assertEquals(rel, p.gameInfo().icon)
        val icon = BitmapFactory.decodeFile(p.file(rel).path)
        assertEquals(GameIcon.SIZE, icon.width)
        assertEquals(GameIcon.SIZE, icon.height)
        return icon
    }

    private fun assertColor(expected: Int, b: Bitmap, x: Int, y: Int) {
        val c = b.getPixel(x, y)
        val near = listOf<(Int) -> Int>(Color::red, Color::green, Color::blue, Color::alpha).all { Math.abs(it(c) - it(expected)) < 24 }
        assertTrue("at $x,$y: ${Integer.toHexString(c)}, not ${Integer.toHexString(expected)}", near)
    }

    @Test
    fun cropsTheCenter() {
        // Only the two stripes in the middle fit in the square.
        val icon = iconOf(project("P"), save(picture(1000, 500, Color.RED, Color.GREEN, Color.BLUE, Color.RED), Bitmap.CompressFormat.PNG))
        assertColor(Color.GREEN, icon, 4, 200)
        assertColor(Color.GREEN, icon, 200, 200)
        assertColor(Color.BLUE, icon, 232, 200)
        assertColor(Color.BLUE, icon, 427, 200)
    }

    @Test
    fun followsTheExifRotation() {
        val file = save(picture(600, 600, Color.RED, Color.BLUE), Bitmap.CompressFormat.JPEG)
        ExifInterface(file.path).apply {
            setAttribute(ExifInterface.TAG_ORIENTATION, ExifInterface.ORIENTATION_ROTATE_90.toString())
            saveAttributes()
        }
        // Turned clockwise, the left side is on top.
        val icon = iconOf(project("P"), file)
        assertColor(Color.RED, icon, 216, 20)
        assertColor(Color.BLUE, icon, 216, 410)
    }

    @Test
    fun hugeImagesAreSampled() {
        val file = save(picture(8000, 8000, Color.RED, Color.BLUE, config = Bitmap.Config.RGB_565), Bitmap.CompressFormat.JPEG)
        val icon = iconOf(project("P"), file)
        assertColor(Color.RED, icon, 20, 216)
        assertColor(Color.BLUE, icon, 410, 216)
    }

    @Test
    fun keepsTransparency() {
        val icon = iconOf(project("P"), save(picture(100, 100, Color.TRANSPARENT, Color.GREEN), Bitmap.CompressFormat.PNG))
        assertEquals(0, Color.alpha(icon.getPixel(20, 216)))
        assertColor(Color.GREEN, icon, 410, 216)
    }

    @Test
    fun notAnImageIsExplained() {
        val p = project("P")
        iconOf(p, save(picture(50, 50, Color.RED), Bitmap.CompressFormat.PNG))
        val before = p.file("icone.png").readBytes()
        val info = p.gameInfo()
        for (bytes in listOf(ByteArray(0), "texto".toByteArray(), before.copyOf(40))) {
            try {
                GameIcon.choose(p) { bytes.inputStream() }
                fail("accepted ${bytes.size} bytes")
            } catch (e: ProjectException) {
                assertTrue(e.message, e.message!!.contains("imagem"))
            }
        }
        assertArrayEquals(before, p.file("icone.png").readBytes())
        assertEquals(info, p.gameInfo())
    }

    @Test
    fun replacesTheOldIconButNotOtherPictures() {
        val p = project("P", "icone.png" to "um desenho do jogo")
        assertColor(Color.RED, iconOf(p, save(picture(50, 50, Color.RED), Bitmap.CompressFormat.PNG)), 9, 9)
        assertEquals("um desenho do jogo", p.file("icone.png").readText())
        val first = p.gameInfo().icon
        assertColor(Color.BLUE, iconOf(p, save(picture(50, 50, Color.BLUE), Bitmap.CompressFormat.PNG)), 9, 9)
        assertEquals(first, p.gameInfo().icon)
        assertEquals(2, p.dir.list()!!.count { it.endsWith(".png") })
    }
}
