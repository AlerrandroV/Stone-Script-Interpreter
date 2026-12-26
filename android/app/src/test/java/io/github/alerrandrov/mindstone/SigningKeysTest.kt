package io.github.alerrandrov.mindstone

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertThrows
import org.junit.Assert.assertTrue
import org.junit.Assume.assumeTrue
import org.junit.Before
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import java.io.ByteArrayOutputStream
import java.io.File

/** The copy of the signing key. Every key here is made for the test, by the JDK's keytool. */
class SigningKeysTest {
    @get:Rule val tmp = TemporaryFolder()
    private val password get() = "senha-boa-1".toCharArray()
    private lateinit var keys: SigningKeys

    private fun madeByKeytool(name: String, vararg algorithm: String = arrayOf("RSA", "2048")): File {
        val file = File(tmp.root, "$name.p12")
        val p = ProcessBuilder(
            File(System.getProperty("java.home"), "bin/keytool").path, "-genkeypair", "-keystore", file.path,
            "-storetype", "PKCS12", "-alias", "chave", "-keyalg", algorithm[0], "-keysize", algorithm[1],
            "-dname", "CN=$name", "-validity", "9000", "-storepass", String(password),
        ).redirectErrorStream(true).start()
        val out = p.inputStream.bufferedReader().readText()
        assertEquals(out, 0, p.waitFor())
        return file
    }

    private fun export(from: SigningKeys, word: CharArray = password) =
        ByteArrayOutputStream().also { from.export(word, it) }.toByteArray()

    private fun refused(what: () -> Unit): String {
        val before = keys.file.takeIf { it.isFile }?.readText()
        val message = assertThrows(ProjectException::class.java) { what() }.message.orEmpty()
        assertEquals("the key must not change", before, keys.file.takeIf { it.isFile }?.readText())
        assertFalse(message, message.contains("senha-boa") || message.contains("outra-senha"))
        return message
    }

    @Before
    fun setUp() {
        keys = SigningKeys(File(tmp.root, "a"))
        keys.replace(keys.read(madeByKeytool("um").inputStream(), password))
    }

    @Test
    fun exportAndRestoreGiveTheSameKey() {
        val other = SigningKeys(File(tmp.root, "b"))
        assertFalse(other.exists)
        other.replace(other.read(export(keys).inputStream(), password))
        assertEquals(keys.fingerprint(), other.fingerprint())
        assertEquals(keys.file.readText(), other.file.readText())
        assertEquals(64, keys.fingerprint()!!.length)
        assertEquals(listOf("android-key.pem", "copia-salva"), other.file.parentFile!!.list()!!.sorted())
    }

    @Test
    fun wrongPasswordChangesNothing() {
        val copy = export(keys)
        refused { keys.read(copy.inputStream(), "outra-senha".toCharArray()) }
        refused { keys.read(copy.inputStream(), CharArray(0)) }
    }

    @Test
    fun notAKeyFileChangesNothing() {
        for (bytes in listOf(ByteArray(0), "texto".toByteArray(), ByteArray(2_000_000), export(keys).copyOf(500))) {
            refused { keys.read(bytes.inputStream(), password) }
        }
        assertTrue(refused { keys.read(madeByKeytool("curva", "EC", "256").inputStream(), password) }.contains("RSA"))
    }

    @Test
    fun shortPasswordIsRefused() {
        assertTrue(refused { export(keys, "1234567".toCharArray()) }.contains("8"))
        export(keys, "12345678".toCharArray())
    }

    @Test
    fun aNewKeyIsNotBackedUp() {
        assertTrue("it came from a copy", keys.backedUp)
        // The engine makes a key when there is none: another file in its place.
        val two = SigningKeys(File(tmp.root, "b"))
        two.replace(two.read(madeByKeytool("dois").inputStream(), password))
        keys.file.writeText(two.file.readText())
        assertFalse(keys.backedUp)
        export(keys)
        assertFalse("only when the copy is known to be saved", keys.backedUp)
        keys.markBackedUp()
        assertTrue(keys.backedUp)
    }

    @Test
    fun withoutAKeyThereIsNothingToCopy() {
        keys.file.delete()
        assertFalse(keys.exists)
        assertEquals(null, keys.fingerprint())
        assertFalse(keys.backedUp)
        refused { export(keys) }
    }

    @Test
    fun onlyTheOwnerReadsTheKey() {
        val permissions = java.nio.file.Files.getPosixFilePermissions(keys.file.toPath())
        assertEquals("rw-------", java.nio.file.attribute.PosixFilePermissions.toString(permissions))
    }

    @Test
    fun opensslOpensTheCopy() {
        assumeTrue(System.getenv("PATH").orEmpty().split(':').any { File(it, "openssl").canExecute() })
        val file = File(tmp.root, "copia.p12").apply { writeBytes(export(keys)) }
        val p = ProcessBuilder("openssl", "pkcs12", "-in", file.path, "-nodes", "-passin", "pass:" + String(password))
            .redirectErrorStream(true).start()
        val out = p.inputStream.bufferedReader().readText()
        assertEquals(0, p.waitFor())
        assertTrue(out.contains("BEGIN PRIVATE KEY") && out.contains("BEGIN CERTIFICATE"))
    }
}
