package io.github.alerrandrov.mindstone

import android.content.Context
import android.media.AudioManager
import android.os.SystemClock
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File

/** Games with sound (SPEC 14.3). */
@RunWith(AndroidJUnit4::class)
class SoundTest : UiTest() {
    private val loop = "var s = audio.Tone(\"saw\", 220, 0.3)\ns.loop = true\n?loc.begin\n  s.Play()\n" +
        ">`0,0,@audio.available@ @s.playing@\n"

    private fun soundThreads() = Thread.getAllStackTraces().keys.count { it.name == GameSound.THREAD && it.isAlive }

    @Test
    fun theEngineMixesWhatTheGamePlays() {
        val dir = File(InstrumentationRegistry.getInstrumentation().targetContext.cacheDir, "som").apply { mkdirs() }
        val script = File(dir, "som.ss").apply {
            writeText("var s = audio.Tone(\"square\", 440, 1)\n?time = 2\n  s.Play()\n")
        }
        val handle = NativeEngine.create(script.path, dir.path, dir.path, null, dir.path)
        try {
            assertEquals("", NativeEngine.loadErrors(handle))
            NativeEngine.setAudioOutput(handle, NativeEngine.AUDIO_ON)
            NativeEngine.step(handle)
            assertFalse("nothing played yet", NativeEngine.audioUsed(handle))
            repeat(3) { NativeEngine.step(handle) }
            assertEquals("", NativeEngine.errors(handle))
            assertTrue("the sound did not start", NativeEngine.audioUsed(handle))
            val samples = ShortArray(2048)
            NativeEngine.mix(handle, samples, 44_100)
            assertTrue("only silence", samples.any { it.toInt() != 0 })
        } finally {
            NativeEngine.destroy(handle)
            dir.deleteRecursively()
        }
    }

    @Test
    fun theSoundStopsWithTheGame() {
        val game = project("Jogo", "main.ss" to loop).file("main.ss")
        play(game)
        waitFor("thread do som") { soundThreads() == 1 }
        SystemClock.sleep(500)
        assertEquals("the output closed by itself", 1, soundThreads())
        shot("80-som")
        device.pressHome()
        waitFor("silêncio em segundo plano") { soundThreads() == 0 }
        play(game)
        waitFor("thread do som de novo") { soundThreads() == 1 }
        device.pressBack()
        waitFor("silêncio ao sair") { soundThreads() == 0 }
        waitFor("o atraso no console") { ConsoleSession.transcript.text.toString().contains(" ms na fila") }
    }

    /** With music on, the output is never empty: whatever waits in it comes before a new sound. */
    @Test
    fun aNewSoundIsHeardAtOnce() {
        val context = InstrumentationRegistry.getInstrumentation().targetContext
        val dir = File(context.cacheDir, "atraso").apply { mkdirs() }
        val script = File(dir, "som.ss").apply { writeText(loop) }
        val handle = NativeEngine.create(script.path, dir.path, dir.path, null, dir.path)
        val sound = GameSound(handle, context.getSystemService(Context.AUDIO_SERVICE) as AudioManager)
        try {
            NativeEngine.step(handle)
            sound.update()
            waitFor("som tocando") { sound.delay > 0 }
            SystemClock.sleep(3000)
            assertTrue("a new sound waits ${sound.delay} ms", sound.delay <= 80)
            assertTrue("the queue is ${sound.ahead} ms at ${sound.rate} Hz", sound.ahead in 1..80 && sound.rate > 0)
        } finally {
            if (sound.close()) NativeEngine.destroy(handle)
            dir.deleteRecursively()
        }
    }

    @Test
    fun aSilentGameOpensNoOutput() {
        play(">`0,0,quieto\n")
        SystemClock.sleep(1500)
        assertTrue("the game is not running", appIsRunning())
        assertEquals(0, soundThreads())
    }
}
