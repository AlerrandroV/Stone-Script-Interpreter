package io.github.alerrandrov.mindstone

import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import java.io.File
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Test
import org.junit.runner.RunWith

/** The access to GitHub under Android's own keys. The token is made up. */
@RunWith(AndroidJUnit4::class)
class GitHubAccessTest {
    private val files = File(InstrumentationRegistry.getInstrumentation().targetContext.cacheDir, "acesso-teste")
    private val file = File(files, "github/acesso")

    @After
    fun clean() {
        files.deleteRecursively()
    }

    @Test
    fun theAccessIsUnreadableInTheFile() {
        val one = GitHubAccess(files, KeystoreSealer())
        assertNull(one.load())
        one.save(Access(GitHubUser(42, "ana"), "segredo-inventado", "renova-inventado", 5000))
        val text = file.readBytes().toString(Charsets.ISO_8859_1)
        for (word in listOf("segredo", "renova", "ana", "token")) assertFalse(word, word in text)
        val read = GitHubAccess(files, KeystoreSealer()).load()!!
        assertEquals(listOf("ana", "segredo-inventado", "renova-inventado", 5000L), listOf(read.user.login, read.token, read.refresh, read.expires))
        file.writeBytes(file.readBytes().also { it[it.size / 2] = (it[it.size / 2] + 1).toByte() })
        assertNull("a changed file was believed", one.load())
        one.save(Access(GitHubUser(42, "ana"), "outro", null, 0))
        assertNull(one.load()!!.refresh)
        one.forget()
        assertNull(one.load())
    }
}
