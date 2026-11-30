package io.github.alerrandrov.mindstone

import android.content.Context
import android.content.Intent
import android.graphics.Bitmap
import android.graphics.Color
import android.os.Build
import android.os.SystemClock
import android.widget.EditText
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import androidx.test.uiautomator.By
import androidx.test.uiautomator.BySelector
import androidx.test.uiautomator.UiDevice
import androidx.test.uiautomator.UiObject2
import androidx.test.uiautomator.Until
import org.junit.After
import org.junit.Assert.assertTrue
import org.junit.Assert.fail
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File

/**
 * Drives the real app on an emulator: lists, editor, games, rotation and
 * errors. Every step saves a screenshot to
 * /sdcard/Android/data/<package>/files/screenshots for CI to collect.
 */
@RunWith(AndroidJUnit4::class)
class AppTest {
    private val instrumentation = InstrumentationRegistry.getInstrumentation()
    private val context: Context = instrumentation.targetContext
    private val device: UiDevice = UiDevice.getInstance(instrumentation)
    private val pkg: String = context.packageName
    private val shots = File(context.getExternalFilesDir(null), "screenshots").apply { mkdirs() }
    private val prefix = "api${Build.VERSION.SDK_INT}"

    @Before
    fun resetAppData() {
        File(context.filesDir, "scripts").deleteRecursively()
        context.getSharedPreferences("mindstone", Context.MODE_PRIVATE).edit().clear().commit()
        device.setOrientationNatural()
    }

    @After
    fun restoreRotation() {
        device.unfreezeRotation()
    }

    // ------------------------------------------------------------- helpers

    private fun launch(activity: Class<*>, script: String? = null) {
        val intent = Intent(context, activity)
            .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_CLEAR_TASK)
        if (script != null) intent.putExtra("name", script)
        context.startActivity(intent)
        assertTrue("the app did not come to the front", device.wait(Until.hasObject(By.pkg(pkg).depth(0)), TIMEOUT))
    }

    private fun find(selector: BySelector, what: String): UiObject2 =
        device.wait(Until.findObject(selector), TIMEOUT) ?: run {
            shot("FALHA-$what")
            fail("not found on screen: $what")
            throw AssertionError()
        }

    private fun shot(name: String) {
        device.waitForIdle()
        device.takeScreenshot(File(shots, "$prefix-$name.png"))
    }

    private fun writeScript(name: String, text: String) {
        ScriptStore(context).write("$name.ss", text)
    }

    private fun waitFor(what: String, condition: () -> Boolean) {
        val end = SystemClock.uptimeMillis() + TIMEOUT
        while (!condition()) {
            if (SystemClock.uptimeMillis() > end) {
                shot("FALHA-$what")
                fail("timed out waiting for: $what")
            }
            SystemClock.sleep(200)
        }
    }

    private fun appIsRunning() = device.hasObject(By.pkg(pkg))

    /** Counts screen pixels matching [test]; proves the game really drew. */
    private fun countPixels(test: (r: Int, g: Int, b: Int) -> Boolean): Int {
        val bitmap: Bitmap = instrumentation.uiAutomation.takeScreenshot() ?: return 0
        var count = 0
        for (y in 0 until bitmap.height step 2) {
            for (x in 0 until bitmap.width step 2) {
                val c = bitmap.getPixel(x, y)
                if (test(Color.red(c), Color.green(c), Color.blue(c))) count++
            }
        }
        return count
    }

    private val yellow = { r: Int, g: Int, b: Int -> r > 200 && g > 200 && b < 90 }

    // --------------------------------------------------------------- tests

    @Test
    fun listShowsExamplesAndCreatesAScript() {
        launch(MainActivity::class.java)
        find(By.text("hello.ss"), "exemplo hello.ss")
        find(By.text("snake.ss"), "exemplo snake.ss")
        shot("01-lista")

        find(By.text("Novo"), "botão Novo").click()
        find(By.text("Novo script"), "diálogo de novo script")
        shot("02-novo-script")
        find(By.res("android:id/button1"), "botão OK").click()

        find(By.textStartsWith("✓"), "editor sem erros")
        val editor = find(By.clazz(EditText::class.java), "editor")
        assertTrue("template missing: ${editor.text}", editor.text.contains("Olá, mundo"))
        shot("03-editor-novo")
    }

    @Test
    fun editorReportsErrorsAndUndoes() {
        writeScript("teste", "var x = 1\n>`0,0,@x@\n")
        launch(EditorActivity::class.java, "teste.ss")
        find(By.textStartsWith("✓"), "editor sem erros")

        find(By.clazz(EditText::class.java), "editor").text = "?a < b < c\n  x()\n"
        find(By.textContains("comparisons cannot be chained"), "erro na barra de status")
        shot("04-editor-erro")

        find(By.text("↶"), "desfazer").click()
        find(By.textStartsWith("✓"), "sem erros depois de desfazer")
        val editor = find(By.clazz(EditText::class.java), "editor")
        assertTrue("undo did not restore the text: ${editor.text}", editor.text.contains("var x = 1"))

        find(By.text("?"), "símbolo ? na barra").click()
        waitFor("símbolo inserido") { find(By.clazz(EditText::class.java), "editor").text.contains("?") }
        shot("05-editor-simbolo")
    }

    @Test
    fun snakeRunsInLandscapeAndAnswersTheButtons() {
        ScriptStore(context).installExamples()
        launch(GameActivity::class.java, "snake.ss")
        waitFor("tela em paisagem") { device.displayWidth > device.displayHeight }
        SystemClock.sleep(1500)
        val drawn = countPixels(yellow)
        assertTrue("the score text is not on screen ($drawn yellow pixels)", drawn > 5)
        shot("06-cobrinha")

        find(By.desc("▼"), "botão ▼").click()
        SystemClock.sleep(800)
        assertTrue("the game closed after a button press", appIsRunning())
        shot("07-cobrinha-depois-do-botao")
    }

    @Test
    fun verticalGameRotatesToPortrait() {
        writeScript(
            "vertical",
            "config.orientation = vertical\nconfig.width = 20\nconfig.height = 30\n" +
                "config.background = #203040\n>`2,2,#ffff00,EM PE\n",
        )
        launch(GameActivity::class.java, "vertical.ss")
        waitFor("tela em retrato") { device.displayHeight > device.displayWidth }
        SystemClock.sleep(1000)
        assertTrue("nothing drawn in portrait", countPixels(yellow) > 5)
        shot("08-jogo-vertical")
    }

    @Test
    fun runtimeErrorIsShownWhileTheGameKeepsRunning() {
        writeScript("erro", ">`1,1,#ffff00,antes do erro\nBoom()\n")
        launch(GameActivity::class.java, "erro.ss")
        SystemClock.sleep(2000)
        assertTrue("the app closed on a script error", appIsRunning())
        val red = countPixels { r, g, b -> r > 200 && g in 60..150 && b in 60..150 }
        assertTrue("the error message is not on screen ($red red pixels)", red > 5)
        shot("09-erro-de-execucao")
    }

    @Test
    fun syntaxErrorShowsADialogInsteadOfRunning() {
        writeScript("sintaxe", "?a < b < c\n  x()\n")
        launch(GameActivity::class.java, "sintaxe.ss")
        find(By.text("Não foi possível rodar"), "diálogo de erro de sintaxe")
        shot("10-erro-de-sintaxe")
        find(By.res("android:id/button1"), "botão OK").click()
    }

    @Test
    fun locLeaveClosesTheGame() {
        writeScript("sair", ">`1,1,saindo\n?time = 15\n  loc.Leave()\n")
        launch(GameActivity::class.java, "sair.ss")
        assertTrue("loc.Leave() did not close the game", device.wait(Until.gone(By.pkg(pkg)), TIMEOUT))
    }

    companion object {
        private const val TIMEOUT = 10_000L
    }
}
