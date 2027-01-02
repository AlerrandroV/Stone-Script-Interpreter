package io.github.alerrandrov.mindstone

import java.io.File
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
    fun itIsUnpackedOnceAndStartsOverWithoutTouchingTheProjects() {
        val project = File(files, "projects/P/main.ss").apply { parentFile!!.mkdirs(); writeText("meu") }
        val base = archive()
        assertFalse(linux.installed)
        linux.install { base.inputStream() }
        assertTrue(linux.installed)
        // What proot puts the app's own commands over.
        for (name in listOf("mindstone", "git")) assertTrue(name, File(files, "linux/alpine/usr/local/bin/$name").isFile)

        val mine = File(files, "linux/alpine/root/nota").apply { writeText("fica") }
        linux.install { throw AssertionError("unpacked again") }
        assertEquals("fica", mine.readText())

        linux.on = false
        linux.remove()
        assertFalse(linux.installed)
        assertFalse("the choice of the simple terminal", linux.on)
        assertEquals("the link was followed", "meu", project.readText())
    }

    @Test
    fun aBaseThatIsNotWholeLeavesNothing() {
        val base = archive()
        for (bad in listOf(base.copyOf(base.size / 2), "nada".toByteArray())) {
            val wrong = assertThrows(ProjectException::class.java) { linux.install { bad.inputStream() } }
            assertTrue(wrong.message, "não foi possível preparar o Linux" in wrong.message!!)
            assertFalse(linux.installed)
            assertFalse(File(files, "linux/novo").exists())
        }
        linux.install { base.inputStream() }
        assertTrue(linux.installed)
    }

    @Test
    fun theTerminalOpensInItUnlessTheSimpleOneWasChosen() {
        assertTrue(linux.on)
        linux.on = false
        assertFalse(Linux(files, File("/x"), File("/lib")).on)
        linux.on = true
        assertTrue(linux.on)
    }

    @Test
    fun theShellOpensInTheProjectWithTheAppsCommands() {
        linux.install { archive().inputStream() }
        val command = linux.shell(File(files, "projects/Meu jogo")).toList()
        assertEquals("/lib/libproot.so", command[0])
        assertEquals("/root/projects/Meu jogo", command[command.indexOf("-w") + 1])
        assertEquals(listOf("/bin/sh", "-l"), command.takeLast(2))
        assertTrue("/lib/libmindstone_command.so:/usr/local/bin/mindstone" in command)
        assertTrue("$files/projects:/root/projects" in command)
        assertFalse("the key and the account", command.any { "/keys" in it || "/github" in it })
        val env = linux.environment(File(files, "projects/Meu jogo"), "x.terminal")
        assertTrue("MINDSTONE_PROJECT=/root/projects/Meu jogo" in env)
        assertTrue("MINDSTONE_SOCKET=x.terminal" in env)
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
        File(from, "etc/profile.d").mkdirs()
        val out = File(folder.root, "base-${System.nanoTime()}.tar.gz")
        fun run(vararg command: String) =
            assertEquals(0, ProcessBuilder(*command).directory(from).inheritIO().start().waitFor())
        run("ln", "-s", File(files, "projects").path, "projetos")
        run("tar", "-czf", out.path, ".")
        return out.readBytes()
    }
}
