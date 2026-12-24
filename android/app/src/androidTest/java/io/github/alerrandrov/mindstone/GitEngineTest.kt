package io.github.alerrandrov.mindstone

import androidx.test.ext.junit.runners.AndroidJUnit4
import org.junit.Assert.assertEquals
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

        GitEngine.checkout(dir, first)
        assertEquals(">um\n", p.read("main.ss"))
        GitEngine.discard(dir, "main.ss")
        assertEquals(">dois\n", p.read("main.ss"))
    }
}
