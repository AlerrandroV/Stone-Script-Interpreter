package io.github.alerrandrov.mindstone

import android.app.Activity
import android.app.Instrumentation
import android.content.ClipboardManager
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.net.Uri
import android.os.Build
import android.view.KeyEvent
import android.view.View
import android.view.ViewGroup
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.InputConnection
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.uiautomator.By
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File

/** Text fields of the ui, with the keyboard on the screen (SPEC 15.13), and copying. */
@RunWith(AndroidJUnit4::class)
class GameKeyboardTest : UiTest() {
    private val script = """
        config.width = 40
        config.height = 20
        config.orientation = vertical
        var campo
        func Mudou(c, texto)
          storage.Set("texto", texto)
        func Enviou(c, texto)
          storage.Set("enviado", texto)
        ?loc.begin
          campo = ui.AddInput()
          campo.w = 30
          campo.placeholder = "Seu nome"
          campo.SetChanged(Mudou)
          campo.SetSubmitted(Enviou)
        ?ui.typing
          storage.Set("foco", "sim")
        :
          storage.Set("foco", "nao")
    """.trimIndent() + "\n"

    private fun keyboardShown() = device.executeShellCommand("dumpsys input_method").contains("mInputShown=true")

    private fun saved(text: String): Boolean =
        store.get("Jogo")!!.saves.walkTopDown().any { it.isFile && it.readText().contains(text) }

    private fun gameView(): GameView {
        fun search(v: View): GameView? = when (v) {
            is GameView -> v
            is ViewGroup -> (0 until v.childCount).firstNotNullOfOrNull { search(v.getChildAt(it)) }
            else -> null
        }
        return search(frontActivity()!!.window.decorView)!!
    }

    /** What a keyboard on the screen does, whichever is installed. */
    private fun keyboard(use: (InputConnection) -> Unit) {
        val view = gameView()
        var connection: InputConnection? = null
        instrumentation.runOnMainSync {
            connection = view.onCreateInputConnection(EditorInfo())
            connection?.let(use)
        }
        assertNotNull("the game takes no text", connection)
    }

    @Test
    fun aTapOnAFieldOpensTheKeyboardAndItsTextArrives() {
        play(script)
        waitFor("jogo") { saved("foco\tnao") }
        assertTrue("the keyboard is up before the tap", !keyboardShown())
        val tall = gameView().height
        device.click(device.displayWidth / 2, device.displayHeight / 2)
        waitFor("campo com o teclado") { saved("foco\tsim") }
        waitFor("teclado na tela") { keyboardShown() }
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            waitFor("jogo acima do teclado") { gameView().height < tall }
        }
        keyboard { it.commitText("São Joãoo", 1) }
        waitFor("texto com acentos") { saved("texto\tSão Joãoo") }
        keyboard { it.deleteSurroundingText(1, 0) }
        waitFor("letra apagada") { saved("texto\tSão João\n") }
        shot("81-campo-de-texto")
        keyboard { it.performEditorAction(EditorInfo.IME_ACTION_DONE) }
        waitFor("texto enviado") { saved("enviado\tSão João") }

        // Back only closes the keyboard; the next one leaves the game.
        device.pressBack()
        waitFor("teclado fechado") { !keyboardShown() }
        assertTrue("Back left the game", frontActivity() is GameActivity)
    }

    @Test
    fun aGameWithoutFieldsNeverOpensTheKeyboard() {
        play("?touch.down\n  storage.Set(\"toque\", 1)\n>`1,1,oi\n")
        Thread.sleep(1500)
        device.click(device.displayWidth / 2, device.displayHeight / 2)
        Thread.sleep(1000)
        assertTrue("the keyboard opened", !keyboardShown())
        assertEquals(true, appIsRunning())
        device.pressKeyCode(KeyEvent.KEYCODE_ESCAPE)
        assertGameCloses("Esc did not leave the game")
    }

    @Test
    fun thePianoCopiesTheMusicAsCode() {
        fun copied(): String {
            var text = ""
            instrumentation.runOnMainSync {
                val manager = context.getSystemService(Context.CLIPBOARD_SERVICE) as ClipboardManager
                text = manager.primaryClip?.getItemAt(0)?.text?.toString().orEmpty()
            }
            return text
        }
        play(example("piano"))
        find(By.pkg(pkg).depth(0), "piano")
        Thread.sleep(2000)
        for (key in listOf(KeyEvent.KEYCODE_SPACE, KeyEvent.KEYCODE_Z, KeyEvent.KEYCODE_C, KeyEvent.KEYCODE_SPACE)) {
            device.pressKeyCode(key)
            Thread.sleep(300)
        }
        shot("82-piano-salvar")
        device.pressKeyCode(KeyEvent.KEYCODE_ENTER)
        val music = File(store.get("piano")!!.saves, "audio/musica-1.wav")
        waitFor("música salva") { music.length() > 44 }
        device.pressKeyCode(KeyEvent.KEYCODE_L)
        Thread.sleep(500)
        shot("83-piano-musicas")
        device.pressKeyCode(KeyEvent.KEYCODE_L)
        Thread.sleep(300)
        device.pressKeyCode(KeyEvent.KEYCODE_P)
        waitFor("música copiada") { copied().contains("var musica = audio.Notes([\"C4\"") }
        assertTrue(copied(), copied().contains("\"E4\""))
    }

    /** Runs a game that exports a sound; the system's screen answers at once with [place], or gives up. */
    private fun export(place: File?) {
        val filter = IntentFilter(Intent.ACTION_CREATE_DOCUMENT).apply {
            addCategory(Intent.CATEGORY_OPENABLE)
            addDataType("audio/x-wav")
        }
        val answer = if (place == null) Instrumentation.ActivityResult(Activity.RESULT_CANCELED, null)
        else Instrumentation.ActivityResult(Activity.RESULT_OK, Intent().setData(Uri.fromFile(place)))
        val monitor = instrumentation.addMonitor(filter, answer, true)
        try {
            play("?time = 10\n  audio.FromSamples([5, 6, 7], 8000, 8).Export(\"minha música.wav\")\n>`1,1,oi\n")
            waitFor("tela de salvar") { monitor.hits == 1 }
        } finally {
            instrumentation.removeMonitor(monitor)
        }
    }

    private val waiting get() = File(context.cacheDir, "exportar.wav")

    @Test
    fun aSoundIsExportedWhereTheUserChooses() {
        val place = File(context.cacheDir, "escolhido.wav").apply { delete() }
        export(place)
        waitFor("arquivo exportado") { place.isFile && place.length() > 44 && !waiting.exists() }
        val bytes = place.readBytes()
        assertEquals("RIFF", String(bytes, 0, 4, Charsets.US_ASCII))
        assertEquals(listOf<Byte>(5, 6, 7), bytes.slice(44..46))
        place.delete()
    }

    @Test
    fun givingUpOnExportingLeavesNothingBehind() {
        export(null)
        waitFor("nada à espera") { !waiting.exists() }
        assertTrue("the game closed", frontActivity() is GameActivity)
    }
}
