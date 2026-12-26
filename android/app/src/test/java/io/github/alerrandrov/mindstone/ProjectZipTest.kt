package io.github.alerrandrov.mindstone

import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertThrows
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import java.io.ByteArrayInputStream
import java.io.ByteArrayOutputStream
import java.io.File
import java.nio.file.Files
import java.util.zip.ZipEntry
import java.util.zip.ZipOutputStream
import kotlin.random.Random

class ProjectZipTest {
    @get:Rule val tmp = TemporaryFolder()
    private val store by lazy { ProjectStore(tmp.root) }

    private fun export(p: Project) = ByteArrayOutputStream().also { ProjectZip.export(p, it) }.toByteArray()
    private fun import(zip: ByteArray, name: String = "arquivo.zip") =
        ProjectZip.import(store, ByteArrayInputStream(zip), name)

    private fun zip(vararg entries: Pair<String, String>) = ByteArrayOutputStream().also { out ->
        ZipOutputStream(out).use { z ->
            for ((name, text) in entries) {
                z.putNextEntry(ZipEntry(name))
                z.write(text.toByteArray())
                z.closeEntry()
            }
        }
    }.toByteArray()

    private fun assertRefused(zip: ByteArray) {
        val before = store.list().map { it.name }
        assertThrows(ProjectException::class.java) { import(zip) }
        assertEquals(before, store.list().map { it.name })
        assertFalse(File(tmp.root, "tmp-import").exists())
        assertEquals(emptyList<String>(), store.root.list().orEmpty().filter { it.startsWith(".") })
    }

    @Test
    fun roundTripIsIdentical() {
        val p = store.create("Ação 2", "olá")
        val noise = Random(1).nextBytes(300_000)
        File(p.dir, "packages/caixa").mkdirs()
        File(p.dir, "packages/caixa/main.ss").writeText("pacote")
        File(p.dir, "vazia").mkdirs()
        File(p.dir, "imagem.png").writeBytes(noise)
        val zip = export(p)
        store.delete(p)
        val q = import(zip)
        assertEquals("Ação 2", q.name)
        assertEquals("olá", File(q.dir, "main.ss").readText())
        assertEquals("pacote", File(q.dir, "packages/caixa/main.ss").readText())
        assertArrayEquals(noise, File(q.dir, "imagem.png").readBytes())
        assertTrue(File(q.dir, "vazia").isDirectory)
        assertEquals("main.ss", q.main())
        assertEquals(4, q.dir.walkTopDown().count { it.isFile })
    }

    @Test
    fun savesAreNotExported() {
        val p = store.create("A", "")
        p.saves.mkdirs()
        File(p.saves, "main.ss.txt").writeText("recorde")
        assertFalse(String(export(p), Charsets.ISO_8859_1).contains("main.ss.txt"))
        assertFalse(File(import(export(p)).saves, "main.ss.txt").exists())
    }

    /** Saves of a project removed with rm in the terminal are not the new one's. */
    @Test
    fun anImportedProjectStartsWithoutSaves() {
        val old = store.create("A", "")
        old.saves.mkdirs()
        File(old.saves, "main.ss.txt").writeText("velho")
        val zip = export(old)
        old.dir.deleteRecursively()
        assertFalse(import(zip).saves.exists())
    }

    @Test
    fun importNeverOverwrites() {
        val p = store.create("Cripta", "original")
        val zip = export(p)
        assertEquals("Cripta 2", import(zip).name)
        assertEquals("original", File(p.dir, "main.ss").readText())
    }

    @Test
    fun importsAZipWithoutATopFolder() {
        val p = import(zip("jogo.ss" to "x", "sons/a.ss" to "y"), "Meu jogo.zip")
        assertEquals("Meu jogo", p.name)
        assertEquals("jogo.ss", p.main())
        assertEquals("y", File(p.dir, "sons/a.ss").readText())
    }

    @Test
    fun importsAMacZip() {
        val p = import(
            zip("Jogo/main.ss" to "x", "Jogo/.DS_Store" to "lixo", "__MACOSX/Jogo/._main.ss" to "lixo", ".DS_Store" to "lixo"),
        )
        assertEquals("Jogo", p.name)
        assertEquals(listOf("main.ss"), p.dir.list()!!.toList())
    }

    @Test
    fun importsWithoutProjectCfg() {
        val p = import(zip("jogo-main/a.ss" to "", "jogo-main/b.ss" to ""))
        assertEquals("jogo-main", p.name)
        assertEquals(null, p.main())
        assertEquals(listOf("a.ss", "b.ss"), p.mainCandidates())
    }

    @Test
    fun refusesDangerousPaths() {
        for (bad in listOf("../x", "/x", "a\\..\\x", "C:x", "a/../../x", "a/..")) {
            assertRefused(zip("main.ss" to "", bad to "mau"))
        }
        assertFalse(File(tmp.root, "x").exists())
        assertFalse(File(tmp.root.parentFile, "x").exists())
    }

    @Test
    fun refusesTooManyFiles() {
        assertRefused(zip(*Array(ProjectZip.MAX_FILES + 1) { "f$it.ss" to "" }))
        assertEquals(ProjectZip.MAX_FILES, import(zip(*Array(ProjectZip.MAX_FILES) { "f$it.ss" to "" })).fileCount())
    }

    @Test
    fun zipWithAndWithoutHistory() {
        val p = store.create("P", ">oi")
        File(p.dir, ".git/refs").mkdirs()
        File(p.dir, ".git/HEAD").writeText("ref: refs/heads/main\n")
        File(p.dir, "sub").mkdirs()
        File(p.dir, "sub/.gitignore").writeText("*.log\n")
        val whole = import(export(p))
        assertEquals("ref: refs/heads/main\n", File(whole.dir, ".git/HEAD").readText())
        assertTrue(File(whole.dir, ".git/refs").isDirectory)
        val without = ByteArrayOutputStream().also { ProjectZip.export(p, it, history = false) }.toByteArray()
        val plain = import(without)
        assertFalse(File(plain.dir, ".git").exists())
        assertTrue(File(plain.dir, "sub/.gitignore").isFile)
        assertTrue(File(plain.dir, "main.ss").isFile)
    }

    /** The history is many small files; they have a limit of their own. */
    @Test
    fun aLongHistoryCanBeImported() {
        fun many(prefix: String, n: Int) = Array(n) { "$prefix$it" to "" }
        val p = import(zip("P/main.ss" to "", *many("P/.git/objects/", 6_000)))
        assertEquals(6_000, File(p.dir, ".git/objects").list()!!.size)
        assertRefused(zip("main.ss" to "", *many("P/.git/objects/", 50_001)))
        assertRefused(zip("P/main.ss" to "", *many("P/a", 5_001), *many("P/.git/objects/", 10)))
        assertRefused(zip("P/main.ss" to "", *many("P/sub/.git/a", 5_001)))
    }

    @Test
    fun refusesTooManyBytes() {
        val bomb = ByteArrayOutputStream().also { out ->
            ZipOutputStream(out).use { z ->
                z.putNextEntry(ZipEntry("a.txt"))
                val block = ByteArray(1024 * 1024)
                repeat(201) { z.write(block) }
                z.closeEntry()
            }
        }.toByteArray()
        assertRefused(bomb)
    }

    @Test
    fun aFailedImportLeavesNothing() {
        val good = zip("Jogo/main.ss" to "x".repeat(5000), "Jogo/b.ss" to Random(2).nextBytes(5000).contentToString())
        assertRefused(good.copyOf().also { for (i in 60..200) it[i] = 0x55 })
        // "a" is a file and also a folder.
        assertRefused(zip("a" to "x", "a/b.ss" to "y"))
    }

    @Test
    fun refusesAFileThatIsNotAZip() {
        assertRefused("isto não é um zip".toByteArray())
        assertRefused(ByteArray(0))
        assertRefused(zip("__MACOSX/x" to ""))
    }

    /** `ln -s` in the terminal: links are neither followed nor exported, and never deleted through. */
    @Test
    fun linksAreNotFollowed() {
        val other = store.create("Outro", "precioso")
        val p = store.create("A", "")
        Files.createSymbolicLink(File(p.dir, "atalho").toPath(), other.dir.toPath())
        Files.createSymbolicLink(File(p.dir, "volta").toPath(), p.dir.toPath())
        assertEquals(2, p.fileCount())
        assertEquals(listOf("main.ss", "project.cfg"), p.tree().map { it.name })
        assertFalse(String(export(p), Charsets.ISO_8859_1).contains("atalho"))
        store.delete(store.duplicate(p))
        p.delete("atalho")
        store.delete(p)
        assertFalse(p.dir.exists())
        assertEquals("precioso", File(other.dir, "main.ss").readText())
    }

    @Test
    fun importedNamesOutsideTheRulesCanStillMove() {
        val p = import(zip("main.ss" to "", "fundo 1.png" to "z", "arte/x.ss" to ""))
        assertEquals("arte/fundo 1.png", p.move("fundo 1.png", "arte"))
    }

    /** "Compactar" on a Brazilian Windows writes accents in code page 850, without saying so. */
    @Test
    fun importsAccentsFromWindows() {
        val zip = ByteArrayOutputStream().also { out ->
            ZipOutputStream(out, java.nio.charset.Charset.forName("IBM850")).use { z ->
                for ((name, text) in listOf("main.ss" to "um", "sons/canção.ss" to "dois")) {
                    z.putNextEntry(ZipEntry("Ação 2/$name"))
                    z.write(text.toByteArray())
                    z.closeEntry()
                }
            }
        }.toByteArray()
        val p = import(zip)
        assertEquals("Ação 2", p.name)
        assertEquals("um", p.read("main.ss"))
        assertEquals("dois", p.read("sons/canção.ss"))
    }
}
