package io.github.alerrandrov.mindstone

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertThrows
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import java.io.ByteArrayInputStream
import java.io.ByteArrayOutputStream
import java.io.File

/** What a game is called, its version and its identity, in project.cfg. */
class GameInfoTest {
    @get:Rule val tmp = TemporaryFolder()
    private lateinit var store: ProjectStore
    private lateinit var p: Project
    private val info = GameInfo("A Cripta", "1.2", 3, "io.github.mindstone.game.cripta", "icone.png")

    @Before
    fun setUp() {
        store = ProjectStore(tmp.root)
        p = store.create("Cripta", "")
        File(p.dir, "icone.png").writeText("png")
    }

    private fun config() = File(p.dir, "project.cfg").readText()

    @Test
    fun defaultsComeFromTheProject() {
        assertEquals(GameInfo("Cripta", "1.0", 0, null, null), p.gameInfo())
    }

    @Test
    fun savingKeepsMainAndUnknownLines() {
        File(p.dir, "project.cfg").writeText("# meu jogo\nmain = main.ss\nautor = Ana\nversion = 0.9\n")
        p.saveGameInfo(info)
        assertEquals(info, p.gameInfo())
        assertEquals("main.ss", p.main())
        assertTrue(config(), config().startsWith("# meu jogo\nmain = main.ss\nautor = Ana\nversion = 1.2\n"))
        p.saveGameInfo(info.copy(icon = null))
        assertNull(p.gameInfo().icon)
        assertFalse(config().contains("icon"))
    }

    @Test
    fun aNameThatWasNotChosenFollowsTheProject() {
        p.saveGameInfo(info.copy(name = "Cripta"))
        assertEquals("Masmorra", store.rename(p, "Masmorra").gameInfo().name)
    }

    @Test
    fun badValuesFallBack() {
        for (code in listOf("abc", "-4", "99999999999", "")) {
            File(p.dir, "project.cfg").writeText("version_code = $code\nversion =\nname =  \npackage = nada\nicon = ../fora.png\n")
            assertEquals(GameInfo("Cripta", "1.0", 0, null, null), p.gameInfo())
        }
    }

    @Test
    fun duplicateForgetsPackageAndCode() {
        p.saveGameInfo(info)
        val copy = store.duplicate(p).gameInfo()
        assertNull(copy.packageName)
        assertEquals(0, copy.versionCode)
        assertEquals("1.2", copy.version)
        assertEquals("icone.png", copy.icon)
        assertEquals(info, p.gameInfo())
    }

    @Test
    fun renameAndZipKeepThePackage() {
        p.saveGameInfo(info)
        val renamed = store.rename(p, "Outro")
        assertEquals(info, renamed.gameInfo())
        val zip = ByteArrayOutputStream().also { ProjectZip.export(renamed, it) }.toByteArray()
        val imported = ProjectZip.import(store, ByteArrayInputStream(zip), "x.zip")
        assertEquals(info, imported.gameInfo())
        assertEquals(setOf("Outro", "Outro 2"), store.projectsWithPackage(info.packageName!!).map { it.name }.toSet())
    }

    /** The same names as default_android_package, in src/apk.cpp. */
    @Test
    fun packageNamesMatchTheEngine() {
        val names = mapOf(
            "Cobrinha Ação" to "cobrinha_acao", "2048!" to "jogo_2048", "日本" to "jogo",
            "Ação 2" to "acao_2", "123" to "jogo_123", " A--b " to "a_b",
        )
        for ((name, part) in names) assertEquals("io.github.mindstone.game.$part", Names.defaultPackage(name))
    }

    /** A game made before keeps its place on the phones that have it. */
    @Test
    fun aNewPackageWasNeverUsed() {
        store.packageWasUsed("io.github.mindstone.game.cripta")
        assertEquals("io.github.mindstone.game.cripta_2", store.packageFor(p))
        store.delete(p)
        val again = store.create("Cripta", "")
        assertEquals("io.github.mindstone.game.cripta_3",
            store.packageFor(again) { it == "io.github.mindstone.game.cripta_2" })
    }

    private fun saves() = config().lines().filter { it.startsWith("save.") }.sorted()

    /** Players of a game must not lose their progress because a script was renamed. */
    @Test
    fun renamedScriptsKeepTheNameOfTheirSaves() {
        p.rename("main.ss", "jogo.ss")
        assertEquals(listOf("save.jogo.ss = main.ss"), saves())
        p.createFile("main.ss", "")
        p.createFolder("fases")
        p.move("jogo.ss", "fases")
        assertEquals(listOf("save.fases/jogo.ss = main.ss"), saves())
        p.rename("main.ss", "outro.ss")
        assertEquals(listOf("save.fases/jogo.ss = main.ss", "save.outro.ss = main.ss~"), saves())
        p.rename("fases", "partes")
        assertEquals("partes/jogo.ss", p.main())
        assertEquals(listOf("save.outro.ss = main.ss~", "save.partes/jogo.ss = main.ss"), saves())
        assertEquals(emptyList<String>(), store.duplicate(p).let { File(it.dir, "project.cfg").readLines().filter { l -> l.startsWith("save.") } })
        p.delete("partes")
        assertEquals(listOf("save.outro.ss = main.ss~"), saves())
        p.rename("icone.png", "arte.png")
        assertEquals(1, saves().size)
    }

    @Test
    fun aScriptBackToItsNameNeedsNoNote() {
        p.rename("main.ss", "jogo.ss")
        p.rename("jogo.ss", "main.ss")
        assertEquals(emptyList<String>(), saves())
    }

    @Test
    fun aNewPackageIsNotAnotherProjects() {
        p.saveGameInfo(info)
        val other = store.create("Cripta 2", "")
        other.saveGameInfo(other.gameInfo().copy(name = "Cripta"))
        assertEquals("io.github.mindstone.game.cripta_2", store.packageFor(other))
        assertEquals(info.packageName, store.packageFor(p))
    }

    @Test
    fun movingTheIconUpdatesTheConfig() {
        p.saveGameInfo(info)
        p.createFolder("arte")
        p.move("icone.png", "arte")
        assertEquals("arte/icone.png", p.gameInfo().icon)
        p.rename("arte", "figuras")
        assertEquals("figuras/icone.png", p.gameInfo().icon)
        p.delete("figuras")
        assertNull(p.gameInfo().icon)
    }

    @Test
    fun versionsAndNamesAreChecked() {
        for (bad in listOf("", "1.0 beta", "1/2", "ç", "1".repeat(21))) {
            assertThrows(bad, ProjectException::class.java) { p.saveGameInfo(info.copy(version = bad)) }
        }
        for (bad in listOf("", "  ", "a\nb", "x".repeat(61))) {
            assertThrows(bad, ProjectException::class.java) { p.saveGameInfo(info.copy(name = bad)) }
        }
        p.saveGameInfo(info.copy(version = "1.0-beta_2"))
        assertEquals("1.0-beta_2", p.gameInfo().version)
    }
}
