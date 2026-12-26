package io.github.alerrandrov.mindstone

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import java.io.File

/** Who signs the versions: one person for all the projects of the phone. */
class GitAuthorTest {
    @get:Rule
    val folder = TemporaryFolder()

    @Test
    fun authorNeedsNameAndEmail() {
        assertTrue(GitAuthor("Ana", "ana@example.com").isValid)
        for ((name, email) in listOf("" to "ana@example.com", " " to "ana@example.com", "Ana" to "", "Ana" to "ana", "Ana" to "@",
            "Ana <a>" to "ana@example.com", "Ana" to "a@b>", "Ana\nBia" to "ana@example.com", "Ana" to "a b@c.d")) {
            assertFalse("$name / $email", GitAuthor(name, email).isValid)
        }
    }

    @Test
    fun isKeptOutsideTheProjects() {
        assertNull(GitAuthor.load(folder.root))
        GitAuthor("Ana Conceição", "ana@example.com").save(folder.root)
        assertEquals(GitAuthor("Ana Conceição", "ana@example.com"), GitAuthor.load(folder.root))
        assertEquals(listOf("git-autor"), folder.root.list()!!.toList())
        File(folder.root, "git-autor").writeText("estragado")
        assertNull(GitAuthor.load(folder.root))
    }
}
