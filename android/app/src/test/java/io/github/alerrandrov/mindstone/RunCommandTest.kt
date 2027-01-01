package io.github.alerrandrov.mindstone

import org.junit.Assert.assertEquals
import org.junit.Assert.assertThrows
import org.junit.Assert.assertTrue
import org.junit.Test

class RunCommandTest {
    private fun parse(line: String) = RunCommand.parse(splitWords(line)).run { "$file $args $text $folder" }

    @Test
    fun splitsItsOptionsFromTheScripts() {
        assertEquals("a.ss [] false null", parse("a.ss"))
        assertEquals("a.ss [1, dois três] false null", parse("a.ss 1 'dois três'"))
        assertEquals("a.ss [b.txt] true notas", parse("--text --files notas a.ss b.txt"))
        assertEquals("a.ss [b.txt, -] true notas", parse("a.ss b.txt --files notas - --text"))
        assertEquals("a.ss [x, --text, --] false null", parse("a.ss x -- --text --"))
        assertEquals("-a.ss [b] false null", parse("-- -a.ss b"))
    }

    @Test
    fun saysWhatIsWrong() {
        for ((line, text) in listOf("" to "uso:", "--text" to "uso:", "--files" to "precisa de uma pasta", "a.ss -v" to "depois de --")) {
            val e = assertThrows(line, ProjectException::class.java) { parse(line) }
            assertTrue(e.message, text in e.message.orEmpty())
        }
    }
}
