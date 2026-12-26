package io.github.alerrandrov.mindstone

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertThrows
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import java.io.File
import java.util.concurrent.CountDownLatch
import kotlin.concurrent.thread

class ProjectStoreTest {
    @get:Rule val tmp = TemporaryFolder()
    private val store by lazy { ProjectStore(tmp.root) }

    private fun File.put(rel: String, text: String = "x") = File(this, rel).apply {
        parentFile!!.mkdirs()
        writeText(text)
    }

    @Test
    fun namesFollowTheRules() {
        for (ok in listOf("Ação 2", "Cripta", "a", "meu-jogo_3", "x".repeat(60))) assertTrue(ok, Names.isValidProject(ok))
        for (bad in listOf("", " a", "a ", "a/b", "..", ".x", "a.b", "x".repeat(61))) assertFalse(bad, Names.isValidProject(bad))
        for (ok in listOf("main.ss", "a_b-c.lua", "LICENSE")) assertTrue(ok, Names.isValidFile(ok))
        for (bad in listOf("", ".x", "a b", "ação.ss", "a/b", "..", "x".repeat(61))) assertFalse(bad, Names.isValidFile(bad))
    }

    @Test
    fun sanitizedNamesAreValid() {
        assertEquals("Meu jogo 1", Names.sanitizeProject("Meu jogo (1)"))
        assertEquals("Projeto", Names.sanitizeProject("///"))
        assertEquals("acao_1.ss", Names.sanitizeFile("ação 1.ss"))
        assertEquals("arquivo.ss", Names.sanitizeFile("日本.ss"))
        assertEquals("arquivo", Names.sanitizeFile("..."))
        for (raw in listOf("x".repeat(200) + ".lua", ".gitignore", "a b.c d", "🎮.ss")) {
            assertTrue(raw, Names.isValidFile(Names.sanitizeFile(raw)))
            assertTrue(raw, Names.isValidProject(Names.sanitizeProject(raw)))
        }
        assertTrue(Names.sanitizeFile("x".repeat(200) + ".lua").endsWith(".lua"))
    }

    @Test
    fun createMakesARunnableProject() {
        val p = store.create("Cripta", "// oi\n")
        assertEquals("Cripta", p.name)
        assertEquals("// oi\n", File(p.dir, "main.ss").readText())
        assertEquals("main = main.ss\n", File(p.dir, "project.cfg").readText())
        assertEquals(File(tmp.root, "projects/Cripta"), p.dir)
        assertEquals(File(tmp.root, "saves/Cripta"), p.saves)
        assertThrows(ProjectException::class.java) { store.create("cripta", "") }
        assertThrows(ProjectException::class.java) { store.create("a/b", "") }
    }

    /** A build, or going back to a version, is using the folder. */
    @Test
    fun aProjectInUseIsNotRenamed() {
        val p = store.create("P", "x")
        val held = CountDownLatch(1)
        val done = CountDownLatch(1)
        val other = thread { ProjectStore.alone { held.countDown(); done.await() } }
        held.await()
        assertThrows(ProjectException::class.java) { store.rename(p, "Q") }
        assertTrue(p.dir.isDirectory)
        done.countDown()
        other.join()
        assertEquals("Q", store.rename(p, "Q").name)
    }

    @Test
    fun anotherProjectCfgKeepsTheGame() {
        val p = store.create("P", "x")
        assertEquals("name = A\n", p.withIdentity("name = A\npackage = com.outro.jogo\nversion_code = 2\n"))
        assertEquals(null, p.withIdentity(null))
        p.saveGameInfo(p.gameInfo().copy(packageName = "com.exemplo.jogo", versionCode = 7))
        assertEquals("package = com.exemplo.jogo\n# meu\nversion_code = 7\n",
            p.withIdentity("package = com.outro.jogo\n# meu\n"))
        assertEquals("package = com.exemplo.jogo\nversion_code = 7\n", p.withIdentity(null))
        // Deleted by hand: what comes back is all there is to know.
        assertTrue(File(p.dir, "project.cfg").delete())
        assertEquals("package = com.outro.jogo\n", p.withIdentity("package = com.outro.jogo\n"))
    }

    @Test
    fun mainFollowsProjectCfgThenMainThenOnlyScript() {
        val p = store.create("P", "")
        p.dir.put("jogo.ss")
        File(p.dir, "project.cfg").writeText("# nota\n main =  jogo.ss \n")
        assertEquals("jogo.ss", p.main())
        File(p.dir, "project.cfg").writeText("main = sumiu.ss\n")
        assertEquals("main.ss", p.main())
        File(p.dir, "project.cfg").writeText("main = ../../fora.ss\n")
        assertEquals("main.ss", p.main())
        File(p.dir, "main.ss").delete()
        p.dir.put("sons/Passos.ss")
        p.dir.put("util.lua")
        assertEquals("jogo.ss", p.main())
        p.dir.put("outro.ss")
        assertNull(p.main())
        p.dir.put("packages/caixa/main.ss")
        assertEquals(listOf("jogo.ss", "outro.ss", "sons/Passos.ss"), p.mainCandidates())
    }

    @Test
    fun setMainKeepsOtherLines() {
        val p = store.create("P", "")
        p.dir.put("sons/x.ss")
        File(p.dir, "project.cfg").writeText("# nota\nnome = Jogo\nmain = main.ss\nfim = 1\n")
        p.setMain("sons/x.ss")
        assertEquals("# nota\nnome = Jogo\nmain = sons/x.ss\nfim = 1\n", File(p.dir, "project.cfg").readText())
        assertEquals("sons/x.ss", p.main())
        File(p.dir, "project.cfg").delete()
        p.setMain("main.ss")
        assertEquals("main = main.ss\n", File(p.dir, "project.cfg").readText())
    }

    @Test
    fun uniqueNameIgnoresCase() {
        assertEquals("Cripta", store.uniqueName("Cripta"))
        store.create("cripta", "")
        assertEquals("Cripta 2", store.uniqueName("Cripta"))
        store.create("Cripta 2", "")
        assertEquals("Cripta 3", store.uniqueName("Cripta"))
        store.create("x".repeat(60), "")
        assertTrue(Names.isValidProject(store.uniqueName("x".repeat(60))))
    }

    @Test
    fun renameMovesSaves() {
        val p = store.create("A", "")
        p.saves.put("main.ss.txt", "recorde")
        val q = store.rename(p, "Ação 2")
        assertEquals("recorde", File(tmp.root, "saves/Ação 2/main.ss.txt").readText())
        assertFalse(p.dir.exists())
        assertFalse(p.saves.exists())
        assertEquals("Ação 2", q.name)
    }

    @Test
    fun renameChangesOnlyCase() {
        val p = store.create("cripta", "")
        p.saves.put("main.ss.txt")
        store.rename(p, "Cripta")
        assertEquals(listOf("Cripta"), store.list().map { it.name })
        assertTrue(File(tmp.root, "saves/Cripta/main.ss.txt").exists())
    }

    @Test
    fun renameToExistingFails() {
        val p = store.create("A", "a")
        store.create("B", "b")
        assertThrows(ProjectException::class.java) { store.rename(p, "b") }
        assertThrows(ProjectException::class.java) { store.rename(p, "") }
        assertEquals("a", File(tmp.root, "projects/A/main.ss").readText())
        assertEquals("b", File(tmp.root, "projects/B/main.ss").readText())
    }

    /** A folder left in saves/ must not become another game's progress. */
    @Test
    fun oldSavesAreNotInherited() {
        File(tmp.root, "saves/Novo").put("main.ss.txt", "de outro")
        assertFalse(File(store.create("Novo", "").saves, "main.ss.txt").exists())
    }

    @Test
    fun deleteRemovesSaves() {
        val p = store.create("A", "")
        p.saves.put("main.ss.txt")
        store.delete(p)
        assertFalse(p.dir.exists())
        assertFalse(p.saves.exists())
        assertNull(store.get("A"))
    }

    /** The games already made go along with the project, and not to another one of the same name. */
    @Test
    fun builtGamesFollowTheProject() {
        val a = store.create("A", "")
        store.builds(a).put("A-1.0.apk")
        val b = store.rename(a, "B")
        assertFalse(store.builds(a).exists())
        assertTrue(File(store.builds(b), "A-1.0.apk").isFile)
        val lower = store.rename(b, "b")
        assertEquals(listOf("b"), File(tmp.root, "builds").list()!!.toList())
        store.delete(lower)
        assertFalse(store.builds(lower).exists())
        File(tmp.root, "builds/C").put("C-1.0.apk")
        assertFalse(store.builds(store.create("C", "")).exists())
    }

    @Test
    fun duplicateDoesNotCopySaves() {
        val p = store.create("A", "texto")
        p.dir.put("sons/x.ss", "som")
        p.saves.put("main.ss.txt")
        val q = store.duplicate(p)
        assertEquals("A 2", q.name)
        assertEquals("som", File(q.dir, "sons/x.ss").readText())
        assertFalse(File(q.saves, "main.ss.txt").exists())
        assertTrue(File(p.saves, "main.ss.txt").exists())
    }

    @Test
    fun fileRefusesPathsOutside() {
        val p = store.create("A", "")
        assertEquals(File(p.dir, "sons/x.ss"), p.file("sons/x.ss"))
        assertEquals(p.dir, p.file(""))
        for (bad in listOf("../x", "/etc/x", "a/../../x")) {
            assertThrows(bad, IllegalArgumentException::class.java) { p.file(bad) }
        }
    }

    @Test
    fun findsTheProjectOfAFile() {
        val p = store.create("A", "")
        p.dir.put("sons/x.ss")
        assertEquals("sons/x.ss", p.relative(File(p.dir, "sons/x.ss")))
        assertEquals("sons/x.ss", p.relative(File(p.dir, "sons/../sons/x.ss")))
        assertNull(p.relative(File(tmp.root, "projects/A2/x.ss")))
        assertEquals("A", store.projectOf(File(p.dir, "sons/x.ss"))?.name)
        assertEquals("A", store.projectOf(p.dir)?.name)
        assertNull(store.projectOf(store.root))
        assertNull(store.projectOf(File(tmp.root, "packages/x.ss")))
        assertNotNull(store.get("A"))
        assertNull(store.get("../packages"))
        // The same folder through a link, as /data/data is on Android.
        val link = File(tmp.root.parentFile, tmp.root.name + "-link")
        java.nio.file.Files.createSymbolicLink(link.toPath(), tmp.root.toPath())
        try {
            assertEquals("A", store.projectOf(File(link, "projects/A/sons/x.ss"))?.name)
        } finally {
            link.delete()
        }
    }

    @Test
    fun countsAndDatesIgnorePackages() {
        val p = store.create("A", "")
        p.dir.put("sons/x.ss")
        p.dir.put(".oculto")
        p.dir.put("packages/caixa/main.ss").setLastModified(9_000_000_000_000)
        assertEquals(3, p.fileCount())  // main.ss, project.cfg, sons/x.ss
        File(p.dir, "main.ss").setLastModified(1_000_000)
        File(p.dir, "project.cfg").setLastModified(1_000_000)
        File(p.dir, "sons/x.ss").setLastModified(5_000_000)
        assertEquals(5_000_000L, p.lastModified())
    }

    @Test
    fun listIsNewestFirst() {
        for ((i, name) in listOf("a", "b", "c").withIndex()) {
            val p = store.create(name, "")
            p.dir.listFiles()!!.forEach { it.setLastModified(listOf(2000L, 3000L, 1000L)[i] * 1000) }
        }
        assertEquals(listOf("b", "a", "c"), store.list().map { it.name })
    }

    @Test
    fun aLooseScriptBecomesAProject() {
        val store = ProjectStore(tmp.root)
        val p = store.importScript("Ação legal.ss", ">olá".byteInputStream())
        assertEquals("Ação legal", p.name)
        assertEquals("main.ss", p.main())
        assertEquals(">olá", p.read("main.ss"))
        assertEquals("Ação legal 2", store.importScript("Ação legal.txt", "".byteInputStream()).name)
        for ((name, bytes) in listOf("a.png" to byteArrayOf(-1, 0, 5), "m.lua" to byteArrayOf(), "g.ss" to ByteArray(1_048_577) { 65 })) {
            assertThrows(ProjectException::class.java) { store.importScript(name, bytes.inputStream()) }
        }
        assertEquals(2, store.list().size)
    }

    @Test
    fun aProjectThatCannotBeWrittenLeavesNothing() {
        // A name this long fits as a folder, but main.ss cannot be made in a path over the limit.
        var deep = tmp.root
        while (deep.path.length < 4096 - 255) deep = File(deep, "d".repeat(200))
        while (deep.path.length < 4096 - 20) deep = File(deep, "e".repeat(minOf(5, 4096 - 20 - deep.path.length).coerceAtLeast(1)))
        val store = ProjectStore(deep)
        assertThrows(ProjectException::class.java) { store.create("Jogo", "x") }
        assertEquals(0, store.list().size)
    }
}
