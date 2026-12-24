package io.github.alerrandrov.mindstone

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import java.io.File

class LegacyMigrationTest {
    @get:Rule val tmp = TemporaryFolder()
    private val files get() = tmp.root
    private val project get() = File(files, "projects/Meus scripts")
    private val saves get() = File(files, "saves/Meus scripts")

    private fun put(rel: String, text: String = rel) = File(files, rel).apply {
        parentFile!!.mkdirs()
        writeText(text)
    }

    private fun run() = LegacyMigration.run(files, PKG)

    private fun snapshot() = files.walkTopDown().filter { it.isFile }
        .associate { it.toRelativeString(files) to it.readText() }.toSortedMap()

    @Test
    fun movesScriptsPackagesAndSaves() {
        put("scripts/jogo.ss", "codigo")
        put("scripts/packages/caixa/main.ss")
        put("scripts/packages.cfg")
        put("scripts/sub/x.ss")
        put("storage/_data_user_0_${PKG}_files_scripts_jogo.ss.txt", "recorde")
        put("storage/_data_data_${PKG}_files_scripts_sub_x.ss.txt", "sub")
        put("storage/_data_user_10_${PKG}_files_scripts_outro.ss.txt", "perfil")
        run()
        assertEquals("codigo", File(project, "jogo.ss").readText())
        assertTrue(File(project, "packages/caixa/main.ss").isFile && File(project, "packages.cfg").isFile)
        assertFalse(File(files, "scripts").exists())
        assertEquals(
            mapOf("jogo.ss.txt" to "recorde", "sub_x.ss.txt" to "sub", "outro.ss.txt" to "perfil"),
            saves.listFiles()!!.associate { it.name to it.readText() },
        )
        assertEquals(listOf("Meus scripts"), ProjectStore(files).list().map { it.name })
    }

    @Test
    fun runningTwiceChangesNothing() {
        put("scripts/jogo.ss")
        put("storage/_data_user_0_${PKG}_files_scripts_jogo.ss.txt")
        run()
        val before = snapshot()
        run()
        assertEquals(before, snapshot())
    }

    @Test
    fun finishesAfterStoppingBetweenTheTwoSteps() {
        put("projects/Meus scripts/jogo.ss")
        put("storage/_data_user_0_${PKG}_files_scripts_jogo.ss.txt", "recorde")
        run()
        assertEquals("recorde", File(saves, "jogo.ss.txt").readText())
    }

    @Test
    fun unknownSavesStay() {
        put("scripts/jogo.ss")
        val unknown = listOf("_none_.txt", "bundle__main.ss.txt", "_data_user_0_outro.app_files_scripts_jogo.ss.txt")
        unknown.forEach { put("storage/$it") }
        run()
        assertEquals(unknown.sorted(), File(files, "storage").list()!!.sorted())
    }

    @Test
    fun neverOverwritesASave() {
        put("scripts/jogo.ss")
        put("storage/_data_user_0_${PKG}_files_scripts_jogo.ss.txt", "antigo")
        put("saves/Meus scripts/jogo.ss.txt", "novo")
        run()
        assertEquals("novo", File(saves, "jogo.ss.txt").readText())
        assertEquals("antigo", File(files, "storage/_data_user_0_${PKG}_files_scripts_jogo.ss.txt").readText())
    }

    @Test
    fun emptyScriptsFolderMakesNoProject() {
        File(files, "scripts").mkdirs()
        run()
        assertEquals(emptyList<Project>(), ProjectStore(files).list())
    }

    /** Scripts that show up later (a restored backup) do not replace the project. */
    @Test
    fun aSecondSetOfScriptsGetsItsOwnProject() {
        put("projects/Meus scripts/jogo.ss", "primeiro")
        put("scripts/jogo.ss", "segundo")
        put("storage/_data_user_0_${PKG}_files_scripts_jogo.ss.txt", "s2")
        run()
        assertEquals("primeiro", File(project, "jogo.ss").readText())
        assertEquals("segundo", File(files, "projects/Meus scripts 2/jogo.ss").readText())
        assertEquals("s2", File(files, "saves/Meus scripts 2/jogo.ss.txt").readText())
    }

    private companion object {
        const val PKG = "io.github.alerrandrov.mindstone"
    }
}
