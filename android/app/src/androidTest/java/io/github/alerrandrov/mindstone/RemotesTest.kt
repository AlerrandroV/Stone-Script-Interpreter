package io.github.alerrandrov.mindstone

import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import java.io.File
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Assert.fail
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith

/** Projects at GitHub: the rules of the app, over the real git and a made-up site. */
@RunWith(AndroidJUnit4::class)
class RemotesTest {
    private val files = File(InstrumentationRegistry.getInstrumentation().targetContext.cacheDir, "remotos-teste")
    private val store = ProjectStore(files)
    private val site = FakeGitHub()
    private val github = site.open(files, ReversedSealer)
    private val remotes = Remotes(store, github)
    private val quiet get() = GitProgress()

    @Before
    fun signIn() {
        files.deleteRecursively()
        files.mkdirs()
        GitAuthor("Ana", "ana@example.com").save(files)
        github.waitFor(github.startLogin()) { false }
    }

    @After
    fun clean() {
        files.deleteRecursively()
    }

    private fun problem(work: () -> Unit): String {
        try {
            work()
        } catch (e: ProjectException) {
            return e.message!!
        }
        fail("nothing was wrong")
        throw AssertionError()
    }

    private fun where(p: Project) = remotes.state(p)!!.run { Triple(repo, toSend, toReceive) }

    private fun titles(p: Project) = Versions(store, p).history().map { it.title }

    private fun saveAll(p: Project, message: String) = Versions(store, p).run { save(changes().map { it.path }, message) }

    /** A project that came from a repository with these files. */
    private fun downloaded(vararg texts: Pair<String, String>): Project {
        site.repos["ana/jogo"] = FakeGitHub.Repo(true).apply { commit("Primeira", *texts) }
        return remotes.download("ana/jogo", quiet)
    }

    private val there get() = site.repos.getValue("ana/jogo")

    @Test
    fun publishesAndSends() {
        val p = store.create("Meu jogo", "um")
        assertNull(remotes.state(p))
        assertTrue("versão" in problem { remotes.publish(p, "meu-jogo", true, quiet) })
        assertEquals("a repository was made for nothing", 0, site.repos.size)
        val v = Versions(store, p).apply { start() }
        saveAll(p, "Primeira")
        remotes.publish(p, "meu-jogo", true, quiet)
        assertTrue(site.repos.getValue("ana/meu-jogo").private)
        assertEquals(Triple("ana/meu-jogo", 0, 0), where(p))
        p.write("main.ss", "dois")
        saveAll(p, "Segunda")
        assertEquals(1, remotes.state(p)!!.toSend)
        remotes.send(p, quiet)
        assertEquals(0, remotes.state(p)!!.toSend)
        assertEquals(v.history().first().id, site.repos.getValue("ana/meu-jogo").main)
        remotes.forget(p)
        assertNull(remotes.state(p))
        assertEquals(listOf("Segunda", "Primeira"), titles(p))
    }

    @Test
    fun aFailedSendStaysConnected() {
        val p = store.create("Jogo", "um")
        Versions(store, p).start()
        saveAll(p, "Primeira")
        site.offline("git-receive-pack")
        assertTrue("internet" in problem { remotes.publish(p, "jogo", true, quiet) })
        assertEquals("ana/jogo", remotes.state(p)!!.repo)
        site.broken.clear()
        remotes.send(p, quiet)
        assertEquals(0, remotes.state(p)!!.toSend)
        assertEquals(Versions(store, p).history().first().id, there.main)
    }

    @Test
    fun aTakenNameSaysSo() {
        site.repos["ana/jogo"] = FakeGitHub.Repo(false)
        val p = store.create("Jogo", "um")
        Versions(store, p).start()
        saveAll(p, "Primeira")
        assertTrue("Já existe" in problem { remotes.publish(p, "jogo", true, quiet) })
        assertTrue("nome" in problem { remotes.publish(p, "meu jogo", true, quiet) })
        assertNull(remotes.state(p))
    }

    @Test
    fun receivesOverUnsavedText() {
        val p = downloaded("main.ss" to "um\n", "outro.ss" to "a\n")
        there.commit("Do PC", "main.ss" to "um\n", "outro.ss" to "b\n")
        p.write("main.ss", "ainda não salvo\n")
        assertEquals(emptyList<GitConflict>(), remotes.receive(p, emptyMap(), quiet))
        assertEquals("ainda não salvo\n", p.read("main.ss"))
        assertEquals("b\n", p.read("outro.ss"))
        val titles = titles(p)
        assertEquals("Junta com o GitHub", titles.first())
        assertEquals(setOf("Junta com o GitHub", "Antes de receber", "Do PC", "Primeira"), titles.toSet())
        assertEquals(Triple("ana/jogo", 2, 0), where(p))
        // With nothing to receive, not even that version is made.
        p.write("main.ss", "mais\n")
        remotes.receive(p, emptyMap(), quiet)
        assertEquals(titles, titles(p))
    }

    @Test
    fun asksAboutTheSameLines() {
        val p = downloaded("main.ss" to "um\n", "b.ss" to "um\n")
        there.commit("Do PC", "main.ss" to "do pc\n", "b.ss" to "do pc\n")
        p.write("main.ss", "daqui\n")
        p.write("b.ss", "daqui\n")
        saveAll(p, "Daqui")
        val asked = remotes.receive(p, emptyMap(), quiet)
        assertEquals(setOf(GitConflict("main.ss", 'M', 'M'), GitConflict("b.ss", 'M', 'M')), asked.toSet())
        assertEquals(asked, remotes.receive(p, mapOf("main.ss" to true), quiet))
        assertEquals("daqui\n", p.read("main.ss"))
        assertEquals(listOf("daqui", "do pc"), remotes.compare(p, "main.ss").lines.filter { it.kind in "+-" }.map { it.text })
        // What was shown is what is taken, even if there is more by now, or no internet.
        site.offline()
        assertEquals(emptyList<GitConflict>(), remotes.receive(p, mapOf("main.ss" to true, "b.ss" to false), quiet))
        assertEquals("do pc\n", p.read("main.ss"))
        assertEquals("daqui\n", p.read("b.ss"))
    }

    @Test
    fun theIdentityIsAgreedOn() {
        val p = downloaded("main.ss" to "um\n", "project.cfg" to "main = main.ss\npackage = la.jogo\nversion_code = 3\n")
        p.write("project.cfg", "main = main.ss\npackage = daqui.jogo\nversion_code = 5\n")
        saveAll(p, "Daqui")
        there.commit("Do PC", "main.ss" to "um\n", "project.cfg" to "main = main.ss\nname = Novo\npackage = la.jogo\nversion_code = 9\n")
        assertEquals(emptyList<GitConflict>(), remotes.receive(p, emptyMap(), quiet))
        assertEquals("main = main.ss\nname = Novo\npackage = daqui.jogo\nversion_code = 9\n", p.read("project.cfg"))
        // Only there: the game is still the one that is installed.
        there.commit("Do PC", "main.ss" to "um\n", "project.cfg" to "main = main.ss\npackage = la.jogo\nversion_code = 4\n")
        remotes.receive(p, emptyMap(), quiet)
        assertEquals("daqui.jogo", p.gameInfo().packageName)
        assertEquals(9, p.gameInfo().versionCode)
    }

    @Test
    fun aProjectWithoutAPackageTakesTheOneThere() {
        val p = downloaded("main.ss" to "um\n")
        there.commit("Do PC", "main.ss" to "um\n", "project.cfg" to "package = la.jogo\nversion_code = 2\n")
        remotes.receive(p, emptyMap(), quiet)
        assertEquals("package = la.jogo\nversion_code = 2\n", p.read("project.cfg"))
    }

    @Test
    fun aDownloadShowsUpOnlyWhenComplete() {
        site.repos["ana/jogo"] = FakeGitHub.Repo(true).apply { commit("Primeira", "main.ss" to "um") }
        site.cut += "/git-upload-pack"
        assertTrue("caiu" in problem { remotes.download("ana/jogo", quiet) })
        site.cut.clear()
        assertTrue("Cancelado" in problem { remotes.download("ana/jogo", quiet.apply { cancel() }) })
        assertEquals(emptyList<Project>(), store.list())
        assertFalse(File(files, "tmp-clone").exists())
        val done = mutableListOf<Long>()
        val p = remotes.download("ana/jogo", GitProgress { n, _ -> done += n })
        assertTrue("no progress was told", done.isNotEmpty())
        assertEquals("jogo", p.name)
        assertEquals("um", p.read("main.ss"))
        assertEquals("jogo 2", remotes.download("ana/jogo", quiet).name)
        assertFalse(File(files, "tmp-clone").exists())
    }

    @Test
    fun aCutWhileReceivingChangesNothing() {
        val p = downloaded("main.ss" to "um")
        there.commit("Do PC", "main.ss" to "dois")
        site.cut += "/git-upload-pack"
        assertTrue("caiu" in problem { remotes.receive(p, emptyMap(), quiet) })
        assertEquals("um", p.read("main.ss"))
        site.cut.clear()
        remotes.check(p, quiet)
        assertEquals(1, remotes.state(p)!!.toReceive)
        remotes.receive(p, emptyMap(), quiet)
        assertEquals("dois", p.read("main.ss"))
    }

    /** The first look, which may take long, does not keep the projects from other work. */
    @Test
    fun knowsWhetherThereIsMore() {
        val p = downloaded("main.ss" to "um")
        assertFalse(remotes.hasNews(p, quiet))
        there.commit("Do PC", "main.ss" to "dois")
        assertTrue(remotes.hasNews(p, quiet))
        assertEquals(0, remotes.state(p)!!.toReceive)
        remotes.check(p, quiet)
        assertFalse(remotes.hasNews(p, quiet))
        site.offline()
        problem { remotes.hasNews(p, quiet) }
        remotes.forget(p)
        assertFalse(remotes.hasNews(p, quiet))
    }

    /** Java's exceptions pass through C++ here. */
    @Test
    fun anExceptionInTheConnectionIsNotACrash() {
        val p = downloaded("main.ss" to "um")
        for (thrown in listOf({ throw IllegalStateException("inventado") }, { throw OutOfMemoryError("cheia") })) {
            site.broken["info/refs"] = thrown
            assertFalse("inventado" in problem { remotes.check(p, quiet) })
        }
        site.broken.clear()
        val loud = GitProgress { _, _ -> throw IllegalStateException() }
        there.commit("Do PC", "main.ss" to "dois")
        problem { remotes.receive(p, emptyMap(), loud) }
        remotes.receive(p, emptyMap(), quiet)
        assertEquals("dois", p.read("main.ss"))
    }

    /** As git writes them on a PC, with a name or for SSH: the same place, by the only way the app has. */
    @Test
    fun addressesFromAPcWork() {
        val p = downloaded("main.ss" to "um")
        val config = File(p.dir, ".git/config")
        val text = config.readText()
        for ((i, url) in listOf("https://ana@github.com/ana/jogo.git", "git@github.com:ana/jogo.git", "ssh://git@github.com/ana/jogo").withIndex()) {
            config.writeText(text.replace("https://github.com/ana/jogo", url))
            assertEquals("ana/jogo", remotes.state(p)!!.repo)
            there.commit("Do PC $i", "main.ss" to "pc $i")
            site.asked.clear()
            assertTrue(remotes.hasNews(p, quiet))
            remotes.receive(p, emptyMap(), quiet)
            assertEquals("pc $i", p.read("main.ss"))
            p.write("main.ss", "daqui $i")
            saveAll(p, "Daqui $i")
            remotes.send(p, quiet)
            assertEquals(Versions(store, p).history().first().id, there.main)
            assertTrue(site.asked.toString(), site.asked.all { " https://github.com/ana/jogo/" in it })
            assertTrue("the project's settings changed", url in config.readText())
        }
    }

    @Test
    fun anotherSiteIsLeftAlone() {
        val p = downloaded("main.ss" to "um")
        val config = File(p.dir, ".git/config")
        config.writeText(config.readText().replace("https://github.com/", "https://senha@evil.com/"))
        assertNull(remotes.state(p)!!.repo)
        assertEquals("https://evil.com/ana/jogo", remotes.state(p)!!.shown)
        site.asked.clear()
        assertTrue("GitHub" in problem { remotes.check(p, quiet) })
        assertEquals(emptyList<String>(), site.asked)
    }
}
