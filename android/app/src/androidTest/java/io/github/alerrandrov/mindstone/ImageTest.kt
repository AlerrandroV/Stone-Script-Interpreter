package io.github.alerrandrov.mindstone

import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.media.ExifInterface
import android.net.Uri
import android.view.View
import android.view.ViewGroup
import android.widget.EditText
import androidx.core.content.FileProvider
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.uiautomator.By
import androidx.test.uiautomator.Until
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File

/** Pictures drawn with characters (SPEC 14.4): in a game, and brought from the phone. */
@RunWith(AndroidJUnit4::class)
class ImageTest : UiTest() {
    private fun picture(name: String, width: Int, height: Int, color: (Int, Int) -> Int): File {
        val b = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888)
        for (y in 0 until height) for (x in 0 until width) b.setPixel(x, y, color(x, y))
        val dir = File(context.filesDir, "projects/P/.fotos").apply { mkdirs() }
        return File(dir, name).apply { outputStream().use { b.compress(Bitmap.CompressFormat.PNG, 100, it) } }
    }

    private fun uri(file: File): Uri = FileProvider.getUriForFile(context, context.packageName + ".files", file)

    /** What the system's screen gives after files are chosen there. */
    private fun choose(vararg files: File) {
        val activity = frontActivity() as ProjectActivity
        instrumentation.runOnMainSync { activity.drawer.importAll(files.map { uri(it) }) }
    }

    @Test
    fun aGameDrawsSquareDots() {
        // Each character has one red dot, at the top on the left, over blue.
        val rows = "⠁⠁⠁⠁⠁⠁⠁⠁⠁⠁\nAAAAAAAAAA\nBBBBBBBBBB\n".repeat(5)
        play("config.width = 10\nconfig.height = 5\nvar i = image.New(ascii\n10 5 1\n#ff0000#0000ff\n${rows}asciiend)\ni.Draw(0, 0)\n")
        waitFor("imagem na tela") {
            var red = 0
            var blue = 0
            var other = 0
            val view = (frontActivity() as? GameActivity)?.let { gameView(it.window.decorView) } ?: return@waitFor false
            if (view.width == 0) return@waitFor false
            val shown = Bitmap.createBitmap(view.width, view.height, Bitmap.Config.ARGB_8888)
            instrumentation.runOnMainSync { view.draw(Canvas(shown)) }
            for (y in 0 until shown.height step 3) for (x in 0 until shown.width step 3) {
                when (shown.getPixel(x, y)) {
                    Color.RED -> red++
                    Color.BLUE -> blue++
                    Color.BLACK -> {}
                    else -> other++
                }
            }
            // An eighth is red; round dots would leave more blue, and soft edges.
            red + blue > 1000 && other == 0 && Math.abs(red * 8.0 / (red + blue) - 1) < 0.05
        }
        shot("90-imagem")
    }

    private fun gameView(v: View): GameView? = when (v) {
        is GameView -> v
        is ViewGroup -> (0 until v.childCount).firstNotNullOfOrNull { gameView(v.getChildAt(it)) }
        else -> null
    }

    @Test
    fun aPictureBecomesAScriptThatDrawsIt() {
        val p = project("P")
        openProject(p)
        find(By.desc("Arquivos"), "projeto")
        choose(picture("Herói.png", 40, 32) { x, y -> if ((x - 20) * (x - 20) + (y - 16) * (y - 16) < 200) Color.RED else Color.TRANSPARENT })
        find(By.text("20×8 caracteres · 1 KB"), "tamanho na prévia")
        find(By.desc("Prévia da imagem"), "prévia")
        shot("91-importar-imagem")
        // Before Android 8 the label comes after the text: "20, Largura em caracteres".
        fill(By.clazz(EditText::class.java).textStartsWith("20"), "largura", "10")
        find(By.text("10×4 caracteres · 1 KB"), "tamanho novo")
        fill(By.clazz(EditText::class.java).textStartsWith("Heroi"), "nome", "meu heroi")
        tap(By.res("android:id/button1"), "Criar")
        find(By.textContains("Use letras sem acento"), "nome recusado")
        fill(By.clazz(EditText::class.java).textStartsWith("meu heroi"), "nome", "heroi")
        tap(By.res("android:id/button1"), "Criar")
        find(By.textContains("var heroi = import heroi"), "como usar")
        val script = p.read("heroi.ss")
        assertTrue(script, script.contains("\n10 4 1\n"))
        assertEquals("", NativeTools.check(script))
        assertFalse(p.file("Heroi.png").exists())
    }

    @Test
    fun severalPicturesAreFramesAndOthersAreCopied() {
        val p = project("P")
        openProject(p)
        find(By.desc("Arquivos"), "projeto")
        val blue = picture("andar10.png", 4, 4) { _, _ -> Color.BLUE }
        val red = picture("andar2.png", 4, 4) { _, _ -> Color.RED }
        choose(blue, red)
        find(By.text("Imagem em caracteres (2 quadros)"), "dois quadros")
        tap(By.res("android:id/button1"), "Criar")
        find(By.textContains("andar.Draw(1, 1, time / 6)"), "como usar os quadros")
        tap(By.res("android:id/button1"), "OK")
        assertEquals(Color.RED, NativeTools.previewImage(p.read("andar.ss"))!![2])

        choose(red, picture("maior.png", 8, 8) { _, _ -> Color.RED })
        find(By.textContains("o mesmo tamanho"), "tamanhos diferentes")
        tap(By.res("android:id/button1"), "Só copiar")
        waitFor("arquivos copiados") { p.file("andar2.png").exists() && p.file("maior.png").exists() }

        choose(red)
        tap(By.res("android:id/button3"), "Só copiar")
        waitFor("cópia da imagem") { p.file("andar2_2.png").exists() }
        assertTrue(device.wait(Until.gone(By.res("android:id/button3")), TIMEOUT))

        choose(File(red.parentFile, "falsa.png").apply { writeText("não é uma imagem") })
        waitFor("arquivo que não abre é copiado") { p.file("falsa.png").exists() }
    }

    @Test
    fun aPhotoIsReducedAndTurned() {
        project("P")
        val b = Bitmap.createBitmap(4000, 3000, Bitmap.Config.RGB_565)
        Canvas(b).apply {
            drawColor(Color.BLUE)
            clipRect(0, 0, 2000, 3000)
            drawColor(Color.RED)
        }
        val file = File(context.cacheDir, "foto.jpg").apply { outputStream().use { b.compress(Bitmap.CompressFormat.JPEG, 90, it) } }
        b.recycle()
        ExifInterface(file.path).apply {
            setAttribute(ExifInterface.TAG_ORIENTATION, ExifInterface.ORIENTATION_ROTATE_90.toString())
            saveAttributes()
        }
        val photo = ImageImport.load(listOf("foto.jpg" to { file.inputStream() }))
        assertTrue("${photo.width}x${photo.height}", photo.width <= 1000 && photo.height > photo.width)
        assertEquals(40, photo.suggestedWidth)
        val (script, error) = NativeTools.convertImages(photo.frames, photo.width, photo.height, "foto", 40)
        assertEquals("", error)
        val shown = NativeTools.previewImage(script)!!
        assertEquals(80, shown[0])
        // Turned clockwise, the left side is on top.
        val top = shown[2 + 40]
        val bottom = shown[shown.size - 40]
        assertTrue(Integer.toHexString(top), Color.red(top) > 230 && Color.blue(top) < 25)
        assertTrue(Integer.toHexString(bottom), Color.blue(bottom) > 230 && Color.red(bottom) < 25)
    }

    @Test
    fun aSmallPictureKeepsEveryPixel() {
        project("P")
        val file = picture("p.png", 6, 8) { x, y -> if ((x + y) % 2 == 0) Color.RED else if (x < 2) Color.BLUE else Color.GREEN }
        val loaded = ImageImport.load(listOf("p.png" to { file.inputStream() }))
        val (script, _) = NativeTools.convertImages(loaded.frames, 6, 8, "p", 3)
        val shown = NativeTools.previewImage(script)!!
        assertArrayEquals(loaded.frames[0], shown.copyOfRange(2, shown.size))
    }
}
