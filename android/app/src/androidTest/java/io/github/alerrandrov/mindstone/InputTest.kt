package io.github.alerrandrov.mindstone

import android.view.KeyEvent
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File
import kotlin.concurrent.thread

/** What the keyboard sends to the engine while frames run on another thread. */
@RunWith(AndroidJUnit4::class)
class InputTest {
    @Test
    fun aFrameSeesTheKeyWithItsText() {
        val dir = File(InstrumentationRegistry.getInstrumentation().targetContext.cacheDir, "teclas").apply { mkdirs() }
        val script = File(dir, "teclas.ss").apply {
            writeText("""
                var vistas = 0
                var partidas = 0
                var a
                var b
                a = keyboard.Pressed(k)
                b = string.Size(keyboard.text) > 0
                ?a & b
                  vistas++
                :?a | b
                  partidas++
                ?keyboard.Pressed(escape)
                  storage.Set("r", "vistas " + (vistas > 100) + " partidas " + partidas)
                  loc.Leave()
            """.trimIndent())
        }
        val handle = NativeEngine.create(script.path, dir.path, dir.path, null, dir.path)
        try {
            assertEquals("", NativeEngine.loadErrors(handle))
            val input = GameInput { handle }
            val frames = thread { while (!NativeEngine.quitRequested(handle)) input.step() }
            fun press(code: Int) {
                input.onKey(KeyEvent(KeyEvent.ACTION_DOWN, code), true)
                input.onKey(KeyEvent(KeyEvent.ACTION_UP, code), false)
                Thread.sleep(1)
            }
            repeat(1_000) { press(KeyEvent.KEYCODE_K) }
            press(KeyEvent.KEYCODE_ESCAPE)
            frames.join(10_000)
            assertEquals("", NativeEngine.errors(handle))
            val saved = dir.walk().filter { it.isFile && it != script }.joinToString { it.readText() }
            assertTrue(saved, "vistas true partidas 0" in saved)
        } finally {
            NativeEngine.destroy(handle)
            dir.deleteRecursively()
        }
    }
}
