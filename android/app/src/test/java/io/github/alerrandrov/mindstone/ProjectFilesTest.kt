package io.github.alerrandrov.mindstone

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertThrows
import org.junit.Assert.assertTrue
import org.junit.Assume.assumeTrue
import org.junit.Before
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import java.io.File

class ProjectFilesTest {
    @get:Rule val tmp = TemporaryFolder()
    private lateinit var p: Project

    @Before
    fun setUp() {
        p = ProjectStore(tmp.root).create("Jogo", "principal")
    }

    private fun save(name: String, text: String = name) = File(p.saves.apply { mkdirs() }, name).writeText(text)
    private fun saves() = p.saves.list().orEmpty().sorted()
    private fun refuses(what: () -> Unit) = assertThrows(ProjectException::class.java) { what() }

    @Test
    fun treeOrdersAndHidesDotFiles() {
        p.createFolder("sons")
        p.createFile("sons/b.ss", "")
        p.createFile("sons/A.ss", "")
        p.createFile("Zeta.lua", "")
        p.createFolder("mapas")
        File(p.dir, ".git").mkdirs()
        val tree = p.tree()
        assertEquals(listOf("mapas", "sons", "main.ss", "project.cfg", "Zeta.lua"), tree.map { it.name })
        assertEquals(listOf("sons/A.ss", "sons/b.ss"), tree[1].children.map { it.rel })
        assertTrue(tree[0].isDir && tree[0].children.isEmpty())
    }

    @Test
    fun renameMovesTheSaveFile() {
        p.createFolder("sons")
        p.createFile("sons/Passos.ss", "")
        save("sons_Passos.ss.txt", "7")
        save("main.ss.txt")
        assertEquals("sons/Pes.ss", p.rename("sons/Passos.ss", "Pes.ss"))
        assertEquals("7", File(p.saves, "sons_Pes.ss.txt").readText())
        assertEquals(listOf("main.ss.txt", "sons_Pes.ss.txt"), saves())
    }

    @Test
    fun movingAFolderMovesEverySaveInside() {
        p.createFolder("a")
        p.createFolder("b")
        p.createFile("a/x.ss", "")
        p.createFolder("a/c")
        p.createFile("a/c/y.ss", "")
        p.createFile("a_z.ss", "")  // its save looks like one of folder a
        for (s in listOf("a_x.ss.txt", "a_c_y.ss.txt", "a_z.ss.txt")) save(s)
        assertEquals("b/a", p.move("a", "b"))
        assertEquals(listOf("a_z.ss.txt", "b_a_c_y.ss.txt", "b_a_x.ss.txt"), saves())
        assertEquals("a", p.move("b/a", ""))
        assertEquals(listOf("a_c_y.ss.txt", "a_x.ss.txt", "a_z.ss.txt"), saves())
    }

    @Test
    fun renamingMainUpdatesProjectCfg() {
        assertEquals("jogo.ss", p.rename("main.ss", "jogo.ss"))
        assertEquals("jogo.ss", p.main())
        assertEquals("main = jogo.ss\nsave.jogo.ss = main.ss\n", File(p.dir, "project.cfg").readText())
    }

    @Test
    fun movingAFolderWithMainUpdatesProjectCfg() {
        p.createFolder("src")
        p.move("main.ss", "src")
        assertEquals("src/main.ss", p.main())
        p.rename("src", "codigo")
        assertEquals("codigo/main.ss", p.main())
    }

    @Test
    fun cannotMoveAFolderIntoItself() {
        p.createFolder("a")
        p.createFolder("a/b")
        refuses { p.move("a", "a/b") }
        refuses { p.move("a", "a") }
        assertTrue(p.file("a/b").isDirectory)
    }

    @Test
    fun cannotOverwriteAnExistingFile() {
        p.createFile("a.ss", "a")
        p.createFolder("d")
        p.createFile("d/a.ss", "outro")
        refuses { p.createFile("a.ss", "novo") }
        refuses { p.createFile("A.ss", "novo") }
        refuses { p.createFolder("a.ss") }
        refuses { p.rename("a.ss", "main.ss") }
        refuses { p.move("a.ss", "d") }
        refuses { p.createFile("sumiu/x.ss", "") }
        refuses { p.createFile("nome ruim.ss", "") }
        refuses { p.rename("a.ss", "../b.ss") }
        refuses { p.createFile("../b.ss", "") }
        assertEquals("a", p.read("a.ss"))
        assertEquals("outro", p.read("d/a.ss"))
    }

    @Test
    fun renameChangesOnlyCase() {
        p.createFile("mapa.lua", "m")
        assertEquals("Mapa.lua", p.rename("mapa.lua", "Mapa.lua"))
        assertEquals("m", p.read("Mapa.lua"))
        assertEquals("Mapa.lua", p.rename("Mapa.lua", "Mapa.lua"))
    }

    @Test
    fun duplicateNumbersTheCopy() {
        p.createFolder("sons")
        p.createFile("sons/mapa.lua", "m")
        assertEquals("sons/mapa_2.lua", p.duplicate("sons/mapa.lua"))
        assertEquals("sons/mapa_3.lua", p.duplicate("sons/mapa.lua"))
        assertEquals("m", p.read("sons/mapa_3.lua"))
        p.createFile("LICENSE", "")
        assertEquals("LICENSE_2", p.duplicate("LICENSE"))
    }

    @Test
    fun deleteRemovesFoldersAndSaves() {
        p.createFolder("sons")
        p.createFile("sons/x.ss", "")
        save("sons_x.ss.txt")
        save("main.ss.txt")
        p.delete("sons")
        assertFalse(p.file("sons").exists())
        assertEquals(listOf("main.ss.txt"), saves())
        refuses { p.delete("") }
        assertTrue(p.dir.isDirectory)
    }

    @Test
    fun packagesAreReadOnly() {
        File(p.dir, "packages/caixa").mkdirs()
        File(p.dir, "packages/caixa/main.ss").writeText("x")
        assertTrue(p.isReadOnly("packages") && p.isReadOnly("packages/caixa/main.ss"))
        assertFalse(p.isReadOnly("main.ss") || p.isReadOnly("packages2/x.ss"))
        refuses { p.write("packages/caixa/main.ss", "y") }
        refuses { p.createFile("packages/x.ss", "") }
        refuses { p.createFolder("packages/x") }
        refuses { p.rename("packages/caixa", "outra") }
        refuses { p.rename("packages", "outra") }
        refuses { p.move("main.ss", "packages") }
        refuses { p.move("packages/caixa", "") }
        refuses { p.duplicate("packages/caixa/main.ss") }
        refuses { p.delete("packages/caixa") }
        assertEquals("x", p.read("packages/caixa/main.ss"))
    }

    @Test
    fun kindRejectsBinaryAndLarge() {
        fun put(name: String, bytes: ByteArray) = File(p.dir, name).writeBytes(bytes)
        put("ok.txt", ByteArray(1_048_576) { 'a'.code.toByte() })
        put("grande.txt", ByteArray(1_048_577) { 'a'.code.toByte() })
        put("foto.png", byteArrayOf(0x89.toByte(), 'P'.code.toByte(), 0, 1))
        put("latin.ss", byteArrayOf('a'.code.toByte(), 0xE7.toByte(), 'b'.code.toByte()))
        put("nota.md", "ação 🎮".toByteArray())
        put("util.lua", "return 1".toByteArray())
        assertEquals(Project.Kind.STONE, p.kind("ok.txt"))
        assertEquals(Project.Kind.OTHER, p.kind("grande.txt"))
        assertEquals(Project.Kind.OTHER, p.kind("foto.png"))
        assertEquals(Project.Kind.OTHER, p.kind("latin.ss"))
        assertEquals(Project.Kind.TEXT, p.kind("nota.md"))
        assertEquals(Project.Kind.LUA, p.kind("util.lua"))
        assertEquals(Project.Kind.STONE, p.kind("main.ss"))
    }

    @Test
    fun writeReplacesTheTextAndLeavesNoTemporaryFile() {
        p.write("main.ss", "novo")
        assertEquals("novo", p.read("main.ss"))
        assertEquals(listOf("main.ss", "project.cfg"), p.dir.list()!!.sorted())
        // A deleted file is not brought back by a late save.
        p.delete("main.ss")
        refuses { p.write("main.ss", "x") }
        assertNull(p.main())
    }

    @Test
    fun failedWriteKeepsTheOldText() {
        p.createFolder("fixa")
        p.createFile("fixa/x.ss", "antigo")
        val dir = p.file("fixa")
        dir.setWritable(false)
        try {
            assumeTrue("root ignores permissions", !dir.canWrite())
            refuses { p.write("fixa/x.ss", "novo") }
            assertEquals("antigo", p.read("fixa/x.ss"))
        } finally {
            dir.setWritable(true)
        }
    }

    @Test
    fun importedFilesNeverReplaceOthers() {
        val p = ProjectStore(tmp.root).create("Import", "meu")
        assertEquals("main_2.ss", p.importFile("", "main.ss", "novo".byteInputStream()))
        assertEquals("meu", p.read("main.ss"))
        assertEquals("novo", p.read("main_2.ss"))
        p.createFolder("arte")
        assertEquals("arte/fundo_1.png", p.importFile("arte", "fundo 1.png", ByteArray(3).inputStream()))
        assertEquals(3L, p.file("arte/fundo_1.png").length())
    }

    @Test
    fun listsTheFoldersThatTakeFiles() {
        val p = ProjectStore(tmp.root).create("Pastas", "")
        p.createFolder("b")
        p.createFolder("b/c")
        p.createFolder("a")
        p.file("packages/x").mkdirs()
        assertEquals(listOf("a", "b", "b/c"), p.folders())
    }

    @Test
    fun oddPathsAreExplained() {
        for (rel in listOf("/x.ss", "/sons/x.ss", "./y.ss", "", "a//b.ss", "../z.ss", ".", "..")) {
            refuses { p.createFile(rel, "") }
            refuses { p.createFolder(rel) }
        }
        assertEquals(listOf("main.ss", "project.cfg"), p.dir.list()!!.sorted())
    }
}
