package io.github.alerrandrov.mindstone

import org.junit.Assert.assertEquals
import org.junit.Test

class CommandLineTest {
    @Test
    fun splitsLikeTheShell() {
        val run = listOf("run", "a b/x.ss")
        assertEquals(run, splitWords("run \"a b/x.ss\""))
        assertEquals(run, splitWords("  run a\\ b/x.ss  "))
        assertEquals(run, splitWords("run 'a b/x.ss'"))
        assertEquals(run, splitWords("run a' 'b/x.ss"))
        assertEquals(listOf("run", "a b"), splitWords("run 'a b"))
        assertEquals(listOf("run", ""), splitWords("run ''"))
        assertEquals(listOf("a\"b", "c\\d"), splitWords("\"a\\\"b\" 'c\\d'"))
        assertEquals(emptyList<String>(), splitWords("   "))
    }

    @Test
    fun quotedWordsComeBackTheSame() {
        for (s in listOf("Ação 2", "it's", "a\"b\\c", "", "\$HOME")) {
            assertEquals(listOf("cd", s), splitWords("cd " + shellQuote(s)))
        }
        assertEquals("'it'\\''s'", shellQuote("it's"))
    }
}
