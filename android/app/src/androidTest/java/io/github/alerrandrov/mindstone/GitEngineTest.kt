package io.github.alerrandrov.mindstone

import androidx.test.ext.junit.runners.AndroidJUnit4
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertThrows
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith

/** The library on a phone; what it does is tested on the computer (tests/test_git.cpp). */
@RunWith(AndroidJUnit4::class)
class GitEngineTest : UiTest() {
    @Test
    fun savesAndGoesBack() {
        val p = project("P", "main.ss" to ">um\n", "sub/ação.ss" to ">🎮 oi\n")
        val dir = p.dir.path
        assertThrows(ProjectException::class.java) { GitEngine.changes(dir) }
        GitEngine.create(dir)
        val new = GitEngine.changes(dir).filter { it.path != "project.cfg" }
        assertEquals(listOf(GitChange('N', "main.ss"), GitChange('N', "sub/ação.ss")), new)
        val first = GitEngine.commit(dir, GitEngine.changes(dir).map { it.path }, "Início 🎮", "Ana", "ana@example.com")
        assertTrue(GitEngine.changes(dir).isEmpty())

        p.write("main.ss", ">dois\n")
        assertEquals(listOf(GitLine('-', 1, -1, ">um"), GitLine('+', -1, 1, ">dois")),
            GitEngine.diff(dir, null, "main.ss").lines.drop(1))
        GitEngine.commit(dir, listOf("main.ss"), "Dois", "Ana", "ana@example.com")
        assertEquals(listOf("Dois", "Início 🎮"), GitEngine.log(dir, null, 10).map { it.message })
        assertEquals(">🎮 oi", GitEngine.diff(dir, first, "sub/ação.ss").lines.last().text)

        assertEquals(">🎮 oi\n", GitEngine.fileAt(dir, first, "sub/ação.ss"))
        assertEquals(">dois\n", GitEngine.fileAt(dir, null, "main.ss"))
        assertEquals(null, GitEngine.fileAt(dir, null, "nada.ss"))
        GitEngine.goBack(dir, first, "project.cfg", "name = Ação 🎮\n", "Volta", "Ana", "ana@example.com")
        assertEquals(">um\n", p.read("main.ss"))
        assertEquals("name = Ação 🎮\n", p.read("project.cfg"))
        assertEquals("Volta", GitEngine.log(dir, null, 1).single().message)
        GitEngine.goBack(dir, first, "project.cfg", null, "Sem configuração", "Ana", "ana@example.com")
        assertFalse(p.file("project.cfg").exists())
        p.write("main.ss", ">três\n")
        GitEngine.discard(dir, "main.ss")
        assertEquals(">um\n", p.read("main.ss"))
    }
}
