package io.github.alerrandrov.mindstone

import android.net.Uri
import android.view.View
import android.widget.CheckBox
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.uiautomator.By
import androidx.test.uiautomator.UiScrollable
import androidx.test.uiautomator.UiSelector
import androidx.test.uiautomator.Until
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File
import java.util.zip.ZipFile

/** The screens with the project's versions. */
@RunWith(AndroidJUnit4::class)
class VersionsScreenTest : UiTest() {
    private val message = By.res(pkg, "version_message")

    private fun knownAuthor() = GitAuthor("Ana", "ana@example.com").save(context.filesDir)

    /** A project with versions, and its files still to be saved. */
    private fun started(vararg files: Pair<String, String>): Versions {
        knownAuthor()
        return Versions(store, project("P", *files)).apply { start() }
    }

    private fun Versions.saveAll(message: String) = save(changes().map { it.path }, message)
    private fun Versions.titles() = history().map { it.title }

    private fun open(p: Project) {
        launch(VersionsActivity::class.java, "project" to p.name)
        waitFor("tela Versões") { frontActivity() is VersionsActivity }
    }

    private fun save(text: String) {
        fill(message, "o que você fez", text)
        press("Salvar versão")
    }

    @Test
    fun startsAndSavesAVersion() {
        val p = project("P", "main.ss" to ">oi")
        openProject(p)
        menu("Versões")
        find(By.text("Versões: P"), "título")
        shot("80-versoes-comeco")
        press("Começar a guardar versões")
        fill(By.res(pkg, "author_name"), "nome", "Ana")
        fill(By.res(pkg, "author_email"), "e-mail", "ana")
        find(action("Salvar"), "salvar autor").click()
        find(By.textContains("Escreva um e-mail"), "aviso do e-mail")
        fill(By.res(pkg, "author_email"), "e-mail", "ana@example.com")
        shot("81-versoes-autor")
        find(action("Salvar"), "salvar autor").click()
        find(By.text("main.ss"), "arquivo novo")
        find(By.text("novo"), "tipo da mudança")
        find(By.text("Nenhuma versão ainda"), "histórico vazio")
        shot("82-versoes-mudancas")
        save("Primeira versão")
        find(By.text("Primeira versão"), "versão no histórico")
        find(By.textStartsWith("Nenhuma mudança"), "sem mudanças")
        shot("83-versoes-historico")
        assertEquals(listOf("Primeira versão"), Versions(store, p).titles())
    }

    @Test
    fun savesOnlyTheChecked() {
        val v = started("main.ss" to "a", "outro.ss" to "b")
        open(v.project)
        find(By.clazz(CheckBox::class.java).desc("Incluir outro.ss"), "caixa").click()
        find(action("Marcar todos"), "oferta de marcar todos")
        save("Só o principal")
        find(By.text("1 arquivo mudou"), "o que ficou")
        assertEquals(listOf("outro.ss"), v.changes().map { it.path })
        assertEquals(listOf("main.ss"), v.changesOf(v.history().single().id).map { it.path })
    }

    @Test
    fun needsAMessage() {
        val v = started("main.ss" to "a")
        open(v.project)
        press("Salvar versão")
        find(By.text("Escreva o que você fez"), "aviso")
        assertTrue(v.history().isEmpty())
    }

    @Test
    fun editorTextIsIncluded() {
        val v = started("main.ss" to "a")
        v.saveAll("Primeira")
        openProject(v.project)
        editor().text = "digitado agora"
        menu("Versões")
        find(By.text("1 arquivo mudou"), "mudança do editor")
        save("Segunda")
        find(By.textStartsWith("Nenhuma mudança"), "salva")
        assertEquals("digitado agora", v.project.read("main.ss"))
        assertEquals(listOf("Segunda", "Primeira"), v.titles())
    }

    @Test
    fun aDoubleTapSavesOnce() {
        val v = started("main.ss" to "a")
        open(v.project)
        fill(message, "o que você fez", "Uma só")
        fun tap() {
            val screen = frontActivity()
            instrumentation.runOnMainSync { screen?.findViewById<View>(R.id.save_version)?.performClick() }
        }
        synchronized(ProjectStore.WORK) {  // the first one takes long
            tap()
            tap()
            device.setOrientationLeft()
            device.waitForIdle()
            tap()
            assertTrue(VersionWork.running)
        }
        waitFor("fim da gravação") { !VersionWork.running }
        reach(By.text("Uma só").pkg(pkg), "Uma só", "versão no histórico")
        assertEquals(listOf("Uma só"), v.titles())
    }

    @Test
    fun aThousandFilesOpen() {
        val v = started("main.ss" to "0")
        v.saveAll("A mais antiga")
        for (i in 2..120) {
            v.project.write("main.ss", "$i")
            v.save(listOf("main.ss"), "Número $i")
        }
        for (i in 1..1000) v.project.file("packages/p$i/main.ss").apply { parentFile!!.mkdirs() }.writeText("$i")
        open(v.project)
        find(By.text("1000 arquivos mudaram"), "lista de mudanças")
        find(By.text("Mostrar os outros 980 arquivos"), "resto dos arquivos")
        val list = UiScrollable(UiSelector().scrollable(true))
        val oldest = By.text("A mais antiga")
        var tries = 0
        while (!device.hasObject(oldest) && tries++ < 20) {
            list.scrollToEnd(10)
            device.wait(Until.hasObject(oldest), 500)
        }
        find(oldest, "primeira versão")
    }

    @Test
    fun exportAsksAboutTheHistory() {
        val v = started("main.ss" to "a")
        v.saveAll("Primeira")
        openProject(v.project)
        waitFor("projeto") { frontActivity() is ProjectActivity }
        fun entries(): List<String> {
            val zip = File(context.cacheDir, "exportado.zip")
            val screen = frontActivity() as ProjectActivity
            instrumentation.runOnMainSync { screen.exporter.write(v.project, Uri.fromFile(zip)) }
            var names = emptyList<String>()
            waitFor("zip") { runCatching { names = ZipFile(zip).use { z -> z.entries().asSequence().map { it.name }.toList() } }.isSuccess }
            zip.delete()
            return names
        }
        assertTrue(entries().any { ".git/" in it })
        menu("Exportar projeto (.zip)")
        val include = find(By.text("Incluir o histórico"), "pergunta")
        assertTrue(include.isChecked)
        shot("84-exportar-com-historico")
        include.click()
        find(action("Exportar"), "exportar").click()
        waitFor("tela do sistema") { frontActivity() == null }
        repeat(3) { if (frontActivity() == null) { device.pressBack(); device.wait(Until.hasObject(By.pkg(pkg)), 3_000) } }
        waitFor("projeto de novo") { frontActivity() is ProjectActivity }
        val names = entries()
        assertFalse("$names", names.any { ".git" in it })
        assertTrue("$names", "P/main.ss" in names)
    }
}
