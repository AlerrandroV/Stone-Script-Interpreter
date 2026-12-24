package io.github.alerrandrov.mindstone

import androidx.test.ext.junit.runners.AndroidJUnit4
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotEquals
import org.junit.Assert.assertThrows
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import java.io.ByteArrayOutputStream

/** The key's copy on each Android, whose PKCS12 is not the JDK's, with keys made by the engine. */
@RunWith(AndroidJUnit4::class)
class SigningKeysDeviceTest : UiTest() {
    private val password get() = "senha-boa-1".toCharArray()

    private fun build(p: Project): BuildOutcome.Done =
        GameBuilder(context, store).build(p, BuildTarget.APK).let {
            it as? BuildOutcome.Done ?: throw AssertionError((it as BuildOutcome.Failed).message)
        }

    @Test
    fun theCopyBringsTheKeyBack() {
        val p = project("P", "main.ss" to ">`1,1,oi\n")
        val keys = SigningKeys(context.filesDir)
        assertTrue(build(p).newKey)
        assertFalse(keys.backedUp)
        val original = keys.fingerprint()
        val pem = keys.file.readText()
        val copy = ByteArrayOutputStream().also { keys.export(password, it) }.toByteArray()

        // Another phone, where a game was already made with another key.
        assertTrue(keys.file.delete())
        assertTrue(build(p).newKey)
        assertNotEquals(original, keys.fingerprint())
        val other = keys.file.readText()
        assertThrows(ProjectException::class.java) { keys.read(copy.inputStream(), "senha-errada".toCharArray()) }
        assertEquals(other, keys.file.readText())

        val restored = keys.read(copy.inputStream(), password)
        assertEquals(original, restored.fingerprint)
        keys.replace(restored)
        assertTrue(keys.backedUp)
        assertEquals("the engine's own file, byte by byte", pem, keys.file.readText())
        assertFalse("the engine signs with it", build(p).newKey)
        assertEquals(original, keys.fingerprint())
    }
}
