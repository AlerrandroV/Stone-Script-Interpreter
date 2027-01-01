package io.github.alerrandrov.mindstone

import java.io.ByteArrayInputStream
import java.io.ByteArrayOutputStream
import java.io.File
import java.net.HttpURLConnection
import java.net.URL
import java.security.MessageDigest
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertThrows
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder

/** The terminal's Linux: what does not need a phone. Running it is in ToolsTest. */
class LinuxTest {
    @get:Rule
    val folder = TemporaryFolder()
    private lateinit var files: File
    private lateinit var linux: Linux

    @Before
    fun setUp() {
        files = folder.newFolder("files")
        linux = Linux(files, folder.newFolder("cache"), File("/lib"))
    }

    @Test
    fun aFolderHasOneNameInsideAndAnotherOutside() {
        val alpine = "$files/linux/alpine"
        for ((outside, inside) in listOf(
            "$files/projects" to "/root/projects",
            "$files/projects/Meu jogo/a" to "/root/projects/Meu jogo/a",
            "$files/projects/P/..a" to "/root/projects/P/..a",
            "$files/builds/P" to "/root/builds/P",
            "$alpine/etc" to "/etc",
            "$alpine/root" to "/root",
            "$alpine/root/projectsx" to "/root/projectsx",
            alpine to "/",
            "/sdcard/Download" to "/sdcard/Download",
            "/storage/emulated/0" to "/storage/emulated/0",
        )) {
            assertEquals(inside, linux.inside(File(outside)))
            assertEquals(File(outside), linux.outside(inside))
        }
    }

    @Test
    fun theKeyAndTheAccountHaveNoNameInside() {
        for (name in listOf("keys", "github", "linux", "projects-velhos")) assertNull(linux.inside(File(files, name)))
        assertNull(linux.inside(files))
        assertNull(linux.inside(File("/sdcardx")))
        // Nor through a way back out of the folder.
        assertEquals(File("$files/linux/alpine/keys"), linux.outside("/root/projects/../../keys"))
        assertEquals(File("$files/linux/alpine/etc"), linux.outside("/../../../etc"))
    }

    @Test
    fun installsWhatTheHashSaysAndRemovesOnlyThat() {
        val project = File(files, "projects/P/main.ss").apply { parentFile!!.mkdirs(); writeText("meu") }
        val base = archive()
        assertFalse(linux.installed)
        linux.install(site(base), Linux.Base("https://a.example/alpine.tar.gz", sha256(base)))
        assertTrue(linux.installed && linux.on)
        assertEquals("3.25.1", linux.version)
        assertTrue(linux.has("git"))
        assertTrue("a link that only works inside", linux.has("wget"))
        assertFalse(linux.has("curl"))

        linux.on = false
        assertTrue(linux.installed)
        assertFalse(Linux(files, File("/x"), File("/lib")).on)
        linux.on = true

        linux.remove()
        assertFalse(linux.installed || linux.on)
        assertEquals("meu", project.readText())
        assertEquals("the link was followed", "meu", File(files, "projects/P/main.ss").readText())
    }

    @Test
    fun aBaseThatIsNotTheRightOneIsRefused() {
        val base = archive()
        val wrong = assertThrows(ProjectException::class.java) {
            linux.install(site(base + 0), Linux.Base("https://a.example/alpine.tar.gz", sha256(base)))
        }
        assertTrue(wrong.message, "não é o esperado" in wrong.message!!)
        val missing = assertThrows(ProjectException::class.java) {
            linux.install(site(base, 404), Linux.Base("https://a.example/alpine.tar.gz", sha256(base)))
        }
        assertTrue(missing.message, "404" in missing.message!!)
        assertFalse(linux.installed)
    }

    @Test
    fun theNamesOfThePhonesNetworkAreTheOnesInside() {
        File(files, "linux/alpine/etc").mkdirs()
        val conf = File(files, "linux/alpine/etc/resolv.conf")
        linux.useDns(listOf("10.0.2.3", "fe80::1%wlan0"))
        assertEquals("nameserver 10.0.2.3\nnameserver fe80::1%wlan0\n", conf.readText())
        linux.useDns(emptyList())  // without a network, the last ones stay
        assertEquals("nameserver 10.0.2.3\nnameserver fe80::1%wlan0\n", conf.readText())
    }

    /** A small Alpine, with a link to the projects as someone could make. */
    private fun archive(): ByteArray {
        val from = folder.newFolder()
        File(from, "etc").mkdirs()
        File(from, "etc/alpine-release").writeText("3.25.1\n")
        File(from, "usr/bin").mkdirs()
        File(from, "usr/bin/git").writeText("")
        val out = File(folder.root, "base-${System.nanoTime()}.tar.gz")
        fun run(vararg command: String) =
            assertEquals(0, ProcessBuilder(*command).directory(from).inheritIO().start().waitFor())
        run("ln", "-s", "/bin/busybox", "usr/bin/wget")
        run("ln", "-s", File(files, "projects").path, "projetos")
        run("tar", "-czf", out.path, ".")
        return out.readBytes()
    }

    private fun sha256(data: ByteArray) =
        MessageDigest.getInstance("SHA-256").digest(data).joinToString("") { "%02x".format(it) }

    private fun site(body: ByteArray, code: Int = 200) = HttpExchange({ url: URL ->
        object : HttpURLConnection(url) {
            override fun getResponseCode() = code
            override fun getHeaderField(name: String): String? = null
            override fun getHeaderFields() = emptyMap<String, List<String>>()
            override fun getInputStream() = ByteArrayInputStream(body)
            override fun getErrorStream() = ByteArrayInputStream(body)
            override fun getOutputStream() = ByteArrayOutputStream()
            override fun connect() = Unit
            override fun usingProxy() = false
            override fun disconnect() = Unit
        }
    })
}
