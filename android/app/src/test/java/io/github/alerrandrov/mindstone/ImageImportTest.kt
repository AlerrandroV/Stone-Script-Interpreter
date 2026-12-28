package io.github.alerrandrov.mindstone

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class ImageImportTest {
    @Test
    fun framesGoInTheOrderOfTheirNumbers() {
        val files = listOf("andar10.png", "andar2.png", "Andar1.png", "andar002b.png")
        assertEquals(listOf("Andar1.png", "andar2.png", "andar002b.png", "andar10.png"), files.sortedBy { ImageImport.inOrder(it) })
    }

    @Test
    fun namesComeFromTheFile() {
        assertEquals("Heroi_2", ImageImport.nameFor("Herói (2).png", false))
        assertEquals("andar", ImageImport.nameFor("andar_01.png", true))
        assertEquals("imagem", ImageImport.nameFor("0001.png", true))
        assertEquals("imagem_20260102", ImageImport.nameFor("20260102.jpg", false))
        assertEquals("imagem", ImageImport.nameFor("写真.jpg", false))
        for (name in listOf("Herói (2).png", "1.png", "a.b.c", "")) {
            assertTrue(name, ImageImport.isValidName(ImageImport.nameFor(name, false)))
        }
    }

    @Test
    fun aNameIsAFileAndAVariable() {
        assertTrue(ImageImport.isValidName("heroi_2"))
        for (bad in listOf("", "2x", "meu heroi", "herói", "a-b", "../x", "a.ss")) assertFalse(bad, ImageImport.isValidName(bad))
    }

    @Test
    fun whichFilesArePictures() {
        assertTrue(ImageImport.isPicture("image/webp"))
        for (other in listOf(null, "text/plain", "image/svg+xml")) assertFalse(ImageImport.isPicture(other))
    }
}
