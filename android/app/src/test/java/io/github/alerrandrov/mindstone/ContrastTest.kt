package io.github.alerrandrov.mindstone

import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test
import java.io.File
import kotlin.math.max
import kotlin.math.min
import kotlin.math.pow

/** The fixed text colors must stay readable whatever surface the wallpaper gives (WCAG: 4.5 to 1). */
class ContrastTest {
    private fun colors(folder: String): Map<String, Int> =
        Regex("<color name=\"((?:syn|term|diff)_\\w+|ok)\">#([0-9A-Fa-f]{6})</color>")
            .findAll(File("src/main/res/$folder/colors.xml").readText())
            .associate { it.groupValues[1] to it.groupValues[2].toInt(16) }

    private fun luminance(rgb: Int): Double {
        fun part(shift: Int): Double {
            val c = ((rgb shr shift) and 0xFF) / 255.0
            return if (c <= 0.04045) c / 12.92 else ((c + 0.055) / 1.055).pow(2.4)
        }
        return 0.2126 * part(16) + 0.7152 * part(8) + 0.0722 * part(0)
    }

    private fun contrast(a: Int, b: Int): Double {
        val (x, y) = luminance(a) to luminance(b)
        return (max(x, y) + 0.05) / (min(x, y) + 0.05)
    }

    @Test
    fun textColorsAreReadable() {
        val light = colors("values")
        val dark = colors("values-night")
        assertEquals("both themes need the same colors", light.keys, dark.keys)
        assertEquals("16 ANSI colors and the dim one", 17, light.keys.count { it.startsWith("term_") })
        val poor = light.filter { !it.key.startsWith("diff_") && contrast(it.value, 0xECECEC) < 4.5 }.keys.map { "light $it" } +
            dark.filter { !it.key.startsWith("diff_") && contrast(it.value, 0x242424) < 4.5 }.keys.map { "dark $it" }
        assertTrue("hard to read: $poor", poor.isEmpty())
    }

    /** Lines that came in and went out, on their own backgrounds. */
    @Test
    fun changedLinesAreReadable() {
        for (folder in listOf("values", "values-night")) {
            val c = colors(folder)
            for (kind in listOf("added", "removed")) {
                val contrast = contrast(c.getValue("diff_$kind"), c.getValue("diff_${kind}_background"))
                assertTrue("$folder $kind: $contrast", contrast >= 4.5)
            }
        }
    }
}
