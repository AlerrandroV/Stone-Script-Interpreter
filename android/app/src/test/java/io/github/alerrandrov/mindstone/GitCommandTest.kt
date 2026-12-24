package io.github.alerrandrov.mindstone

import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

class GitCommandTest {
    private fun parse(vararg args: String) = GitCommand.parse(args.toList())

    @Test
    fun theCommands() {
        assertEquals(GitCommand.Status, parse("status"))
        assertEquals(GitCommand.Diff(null), parse("diff"))
        assertEquals(GitCommand.Diff("sub/a.ss"), parse("diff", "sub/a.ss"))
        assertEquals(GitCommand.Diff("a.ss"), parse("diff", "--", "a.ss"))
        assertEquals(GitCommand.Log, parse("log"))
        assertEquals(GitCommand.Commit("Novo inimigo"), parse("commit", "-m", "Novo inimigo"))
        assertEquals(GitCommand.Commit("Novo inimigo"), parse("commit", "-am", "Novo inimigo"))
        assertEquals(GitCommand.Restore("a.ss"), parse("restore", "a.ss"))
        assertEquals(GitCommand.Restore("a.ss"), parse("restore", "--", "a.ss"))
    }

    @Test
    fun theOthersShowTheList() {
        for (args in listOf(listOf(), listOf("push"), listOf("commit"), listOf("commit", "-m"), listOf("commit", "-m", " "),
            listOf("commit", "a.ss", "-m", "Oi"), listOf("commit", "--amend", "-m", "Oi"), listOf("restore"),
            listOf("restore", "a.ss", "b.ss"), listOf("restore", "--staged"), listOf("diff", "a", "b"), listOf("diff", "--cached"),
            listOf("log", "--oneline"), listOf("status", "-s"), listOf("help"))) {
            val r = GitCommand.parse(args)
            assertTrue("$args: $r", r is GitCommand.Unknown)
            val message = (r as GitCommand.Unknown).message
            for (command in listOf("git status", "git diff", "git log", "git commit -m", "git restore")) {
                assertTrue("$args: $message", command in message)
            }
        }
    }
}
