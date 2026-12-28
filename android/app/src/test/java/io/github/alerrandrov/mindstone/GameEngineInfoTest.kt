package io.github.alerrandrov.mindstone

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import java.io.File
import java.util.zip.ZipEntry
import java.util.zip.ZipOutputStream

/** What `mindstone build` says it put in a game. */
class GameEngineInfoTest {
    @get:Rule val tmp = TemporaryFolder()

    private fun game(info: String?): File = tmp.newFile().also { file ->
        ZipOutputStream(file.outputStream()).use { zip ->
            zip.putNextEntry(ZipEntry("assets/game.msb"))
            if (info != null) {
                zip.putNextEntry(ZipEntry("assets/mindstone-engine.txt"))
                zip.write(info.toByteArray())
            }
        }
    }

    @Test
    fun readsWhereLuaIsUsed() {
        val info = GameEngineInfo.read(game("lua = fase: 1/mapa.ss:3\nprocessors = arm64, arm\n"))!!
        assertEquals("fase: 1/mapa.ss" to 3, info.luaAt)
        assertEquals(listOf("arm64", "arm"), info.processors)
        assertFalse(info.network)
        assertTrue(GameEngineInfo.read(game("lua =\nprocessors = arm64\nnetwork = main.ss:3\n"))!!.network)
    }

    @Test
    fun aGameWithoutLuaSaysSo() {
        val info = GameEngineInfo.read(game("lua =\nprocessors = arm64\n"))!!
        assertNull(info.luaAt)
        assertEquals(listOf("arm64"), info.processors)
    }

    @Test
    fun gamesMadeBeforeSayNothing() {
        assertNull(GameEngineInfo.read(game(null)))
        assertNull("not a zip", GameEngineInfo.read(tmp.newFile().apply { writeText("oi") }))
        assertNull(GameEngineInfo.read(File(tmp.root, "nada.apk")))
    }

    @Test
    fun knowsWhichPhonesItRunsOn() {
        val both = GameEngineInfo(null, listOf("arm64", "arm"))
        val only64 = GameEngineInfo(null, listOf("arm64"))
        assertTrue(both.runsOn(listOf("armeabi-v7a", "armeabi")))
        assertTrue(only64.runsOn(listOf("arm64-v8a", "armeabi-v7a")))
        assertFalse(only64.runsOn(listOf("armeabi-v7a", "armeabi")))
        assertFalse(both.runsOn(listOf("x86_64", "x86")))
        assertTrue(GameEngineInfo(null, listOf("arm64", "x86_64")).runsOn(listOf("x86_64")))
    }
}
