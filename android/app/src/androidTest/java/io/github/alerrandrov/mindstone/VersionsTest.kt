package io.github.alerrandrov.mindstone

import androidx.test.ext.junit.runners.AndroidJUnit4
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertThrows
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File

/** What the app adds to git: the author, going back, and the identity of the game. */
@RunWith(AndroidJUnit4::class)
class VersionsTest : UiTest() {
    @Before
    fun author() = GitAuthor("Ana", "ana@example.com").save(store.files)

    private fun started(vararg files: Pair<String, String>): Versions =
        Versions(store, project("P", *files)).apply { start() }

    private fun Versions.saveAll(message: String) = save(changes().map { it.path }, message)
    private fun Versions.titles() = history().map { it.title }

    @Test
    fun goingBackKeepsTheUnsaved() {
        val v = started("main.ss" to "um")
        v.saveAll("Primeira")
        v.project.write("main.ss", "dois")
        v.saveAll("Segunda")
        v.project.write("main.ss", "três")
        v.project.createFile("novo.ss", "novo")
        v.goBack(v.history().last())
        assertEquals("um", v.project.read("main.ss"))
        assertFalse(v.project.file("novo.ss").exists())
        assertEquals(listOf("Volta para: Primeira", "Antes de voltar", "Segunda", "Primeira"), v.titles())
        assertTrue(v.changes().isEmpty())
        v.goBack(v.history()[1])
        assertEquals("três", v.project.read("main.ss"))
        assertEquals("novo", v.project.read("novo.ss"))
    }

    @Test
    fun goingBackToTheSameFilesAddsNothing() {
        val v = started("main.ss" to "um")
        v.saveAll("Primeira")
        v.goBack(v.history().first())
        assertEquals(listOf("Primeira"), v.titles())
    }

    /** Its files cannot be in a version, so they are left alone. */
    @Test
    fun aRepositoryInsideStaysWhenGoingBack() {
        val v = started("main.ss" to "um")
        v.saveAll("Primeira")
        v.project.write("main.ss", "dois")
        GitEngine.create(v.project.file(v.project.createFolder("sub")).path)
        v.project.createFile("sub/a.ss", "fica")
        GitEngine.commit(v.project.file("sub").path, listOf("a.ss"), "De outro", "Ana", "ana@example.com")
        v.goBack(v.history().last())
        assertEquals("um", v.project.read("main.ss"))
        assertEquals("fica", v.project.read("sub/a.ss"))
        assertEquals(listOf("sub/"), v.changes().map { it.path })
    }

    /** An imported project has versions before the app knows who is using it. */
    @Test
    fun goingBackWithoutAnAuthorChangesNothing() {
        val v = started("main.ss" to "um")
        v.saveAll("Primeira")
        v.project.write("main.ss", "dois")
        v.saveAll("Segunda")
        assertTrue(File(store.files, "git-autor").delete())
        assertThrows(ProjectException::class.java) { v.goBack(v.history().last()) }
        assertEquals("dois", v.project.read("main.ss"))
        assertEquals(listOf("Segunda", "Primeira"), v.titles())
    }

    @Test
    fun aDeletedProjectCfgComesBackWhole() {
        val v = started("main.ss" to "um")
        val p = v.project
        p.saveGameInfo(p.gameInfo().copy(packageName = "com.exemplo.jogo", versionCode = 7))
        v.saveAll("Primeira")
        assertTrue(p.file("project.cfg").delete())
        v.discard("project.cfg")
        assertEquals("com.exemplo.jogo", p.gameInfo().packageName)
        assertEquals(7, p.gameInfo().versionCode)
    }

    @Test
    fun theGameKeepsItsIdentity() {
        val v = started("main.ss" to "um")
        val p = v.project
        p.saveGameInfo(p.gameInfo().copy(name = "Antigo"))
        v.saveAll("Primeira")
        p.saveGameInfo(p.gameInfo().copy(name = "Novo", packageName = "com.exemplo.jogo", versionCode = 7))
        v.goBack(v.history().last())
        assertEquals("Antigo", p.gameInfo().name)
        assertEquals("com.exemplo.jogo", p.gameInfo().packageName)
        assertEquals(7, p.gameInfo().versionCode)

        p.saveGameInfo(p.gameInfo().copy(name = "Outro", versionCode = 8))
        v.discard("project.cfg")
        assertEquals("Antigo", p.gameInfo().name)
        assertEquals(8, p.gameInfo().versionCode)
    }

    /** The names under which scripts store follow the version (Project.relocate). */
    @Test
    fun renamedScriptAfterGoingBack() {
        val v = started("main.ss" to "um")
        v.saveAll("Primeira")
        v.project.rename("main.ss", "jogo.ss")
        val renamed = v.project.read("project.cfg")
        assertTrue(renamed, "save.jogo.ss = main.ss" in renamed)
        v.saveAll("Outro nome")
        v.goBack(v.history().last())
        assertEquals("main.ss", v.project.main())
        assertFalse("save." in File(v.project.dir, "project.cfg").run { if (isFile) readText() else "" })
        v.goBack(v.history()[1])
        assertEquals("jogo.ss", v.project.main())
        assertEquals(renamed, v.project.read("project.cfg"))
    }

    @Test
    fun duplicateKeepsTheHistory() {
        val v = started("main.ss" to "um")
        val p = v.project
        p.saveGameInfo(p.gameInfo().copy(packageName = "com.exemplo.jogo", versionCode = 7))
        v.saveAll("Primeira")
        val copy = Versions(store, store.duplicate(p))
        assertTrue(copy.started)
        assertEquals(listOf("Primeira"), copy.titles())
        // Another game, also after going back to when it was the first one.
        copy.goBack(copy.history().last())
        assertNull(copy.project.gameInfo().packageName)
        assertEquals(0, copy.project.gameInfo().versionCode)
        store.delete(p)
        assertEquals("Primeira", copy.titles().last())
    }

    @Test
    fun withoutAnAuthorNothingIsSaved() {
        val v = started("main.ss" to "um")
        assertTrue(File(store.files, "git-autor").delete())
        assertThrows(ProjectException::class.java) { v.saveAll("Primeira") }
        assertEquals(emptyList<String>(), v.titles())
    }
}
