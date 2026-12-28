package io.github.alerrandrov.mindstone

import android.net.Uri
import android.view.View
import android.widget.CheckBox
import androidx.test.ext.junit.runners.AndroidJUnit4
import android.widget.EditText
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
import java.util.regex.Pattern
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
        tap(action("Salvar"), "salvar autor")
        find(By.textContains("Escreva um e-mail"), "aviso do e-mail")
        fill(By.res(pkg, "author_email"), "e-mail", "ana@example.com")
        shot("81-versoes-autor")
        tap(action("Salvar"), "salvar autor")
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
        tap(By.clazz(CheckBox::class.java).desc("Incluir outro.ss"), "caixa")
        find(action("Marcar todos"), "oferta de marcar todos")
        save("Só o principal")
        find(By.text("1 arquivo mudou"), "o que ficou")
        assertEquals(listOf("outro.ss"), v.changes().map { it.path })
        assertEquals(listOf("main.ss", "project.cfg"), v.changesOf(v.history().single().id).map { it.path })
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
        write("digitado agora")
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
        ProjectStore.alone {  // the first one takes long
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
    fun aSingleFileMore() {
        val v = started("main.ss" to "0")
        v.saveAll("Primeira")
        for (i in 1..21) v.project.file("packages/p$i/main.ss").apply { parentFile!!.mkdirs() }.writeText("$i")
        open(v.project)
        find(By.text("21 arquivos mudaram"), "lista de mudanças")
        reach(By.text("Mostrar o outro arquivo"), "Mostrar o outro", "o arquivo que falta")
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
        reach(By.text("Mostrar os outros 980 arquivos"), "Mostrar os outros", "resto dos arquivos")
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
    fun showsWhatChanged() {
        val v = started("main.ss" to "um\ndois\ntrês\n", "imagem.bin" to "a\u0000b")
        v.saveAll("Primeira")
        v.project.write("main.ss", "um\nduas\ntrês\n")
        v.project.file("imagem.bin").writeText("a\u0000c")
        open(v.project)
        tap(By.text("main.ss"), "arquivo")
        find(By.text("− dois"), "linha que saiu")
        find(By.text("+ duas"), "linha que entrou")
        find(By.text("  um"), "linha igual")
        shot("85-mudanca")
        device.pressBack()
        tap(By.text("imagem.bin"), "arquivo que não é texto")
        find(By.textStartsWith("Não é texto"), "explicação")
    }

    @Test
    fun discardAsksFirst() {
        val v = started("main.ss" to "um")
        v.saveAll("Primeira")
        v.project.write("main.ss", "dois")
        v.project.createFile("novo.ss", "novo")
        open(v.project)
        tap(By.text("main.ss"), "arquivo")
        press("Desfazer mudanças")
        tap(By.text(Pattern.compile("Cancelar|Cancel", Pattern.CASE_INSENSITIVE)), "cancelar")
        assertEquals("dois", v.project.read("main.ss"))
        press("Desfazer mudanças")
        find(By.textContains("não fica no histórico"), "aviso")
        tap(action("Desfazer"), "confirmação")
        find(By.text("1 arquivo mudou"), "lista de novo")
        assertEquals("um", v.project.read("main.ss"))
        tap(By.text("novo.ss"), "arquivo novo")
        press("Apagar arquivo")
        tap(action("Apagar"), "confirmação")
        find(By.textStartsWith("Nenhuma mudança"), "nada mudou")
        assertFalse(v.project.file("novo.ss").exists())
    }

    @Test
    fun oldVersionShowsItsFiles() {
        val v = started("main.ss" to "um", "outro.ss" to "x")
        v.saveAll("Primeira")
        v.project.write("main.ss", "dois")
        v.saveAll("Segunda\n\nCom mais detalhes")
        v.project.write("main.ss", "três")
        open(v.project)
        tap(By.text("Segunda"), "versão")
        find(By.textContains("Com mais detalhes"), "texto inteiro")
        find(By.textContains("Ana"), "autor")
        assertFalse(device.hasObject(By.text("outro.ss")))
        shot("86-versao")
        tap(By.text("main.ss"), "arquivo da versão")
        find(By.text("− um"), "linha que saiu")
        find(By.text("+ dois"), "linha que entrou")
        assertFalse(device.hasObject(action("Desfazer mudanças")))
    }

    @Test
    fun goBackUpdatesTheEditor() {
        val v = started("main.ss" to "aaaa")
        v.saveAll("Primeira")
        v.project.write("main.ss", "bbbb")
        v.project.createFile("novo.ss", "novo")
        v.saveAll("Segunda")
        launch(ProjectActivity::class.java, "project" to "P", "file" to "novo.ss")
        find(By.text("novo.ss"), "aba do arquivo novo")
        tap(By.text("main.ss"), "aba do principal")
        assertEditorHas("bbbb")  // the tab has changed
        fill(By.clazz(EditText::class.java), "editor", "cccc")
        menu("Versões")
        tap(By.text("Primeira"), "versão antiga")
        press("Voltar para esta versão")
        find(By.textContains("Antes de voltar"), "aviso")
        tap(action("Voltar"), "confirmação")
        find(By.text("Volta para: Primeira"), "versão da volta")
        shot("87-voltou")
        assertEquals(listOf("Volta para: Primeira", "Antes de voltar", "Segunda", "Primeira"), v.titles())
        // The arrow: Android 16 drops a Back key that comes while the screen is still changing.
        tap(By.desc("Voltar"), "seta")
        waitFor("editor") { frontActivity() is ProjectActivity }
        assertEditorHas("aaaa")
        assertFalse("a aba do arquivo que sumiu", device.hasObject(By.text("novo.ss")))
        assertEquals("cccc", GitEngine.diff(v.project.dir.path, v.history()[1].id, "main.ss").lines.single { it.kind == '+' }.text)
    }

    /** An imported project: the app does not know who is using it yet. */
    @Test
    fun goingBackAsksForTheAuthor() {
        val v = started("main.ss" to "um")
        v.saveAll("Primeira")
        v.project.write("main.ss", "dois")
        v.saveAll("Segunda")
        assertTrue(File(context.filesDir, "git-autor").delete())
        open(v.project)
        tap(By.text("Primeira"), "versão antiga")
        press("Voltar para esta versão")
        tap(action("Voltar"), "confirmação")
        fill(By.res(pkg, "author_name"), "nome", "Ana")
        fill(By.res(pkg, "author_email"), "e-mail", "ana@example.com")
        tap(action("Salvar"), "salvar autor")
        find(By.text("Volta para: Primeira"), "versão da volta")
        assertEquals("um", v.project.read("main.ss"))
    }

    /** In the editor, what is on the screen could be saved over the files that come back. */
    @Test
    fun theScreenStaysWhileGoingBack() {
        val v = started("main.ss" to "um")
        v.saveAll("Primeira")
        v.project.write("main.ss", "dois")
        v.saveAll("Segunda")
        open(v.project)
        tap(By.text("Primeira"), "versão antiga")
        press("Voltar para esta versão")
        ProjectStore.alone {
            tap(action("Voltar"), "confirmação")
            waitFor("começo da volta") { VersionWork.running }
            device.pressBack()
            device.waitForIdle()
            assertTrue(frontActivity() is ChangeActivity)
        }
        find(By.text("Volta para: Primeira"), "versão da volta")
    }

    @Test
    fun aForeignRepositoryIsReadOnly() {
        val v = started("main.ss" to "um")
        val id = v.saveAll("Primeira")
        v.project.file(".git/HEAD").writeText("$id\n")  // as "git checkout ID" on a PC
        v.project.write("main.ss", "dois")
        open(v.project)
        find(By.text("Primeira"), "histórico")
        save("Segunda")
        find(By.textContains("fora de um ramo"), "explicação")
        tap(action("OK"), "ok")
        // Android 7 reads the field's label after its text.
        assertTrue("o texto fica", find(message, "o que você fez").text.startsWith("Segunda"))
        assertEquals("dois", v.project.read("main.ss"))
        assertEquals(listOf("Primeira"), v.titles())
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
        tap(action("Exportar"), "exportar")
        waitFor("tela do sistema") { frontActivity() == null }
        repeat(3) { if (frontActivity() == null) { device.pressBack(); device.wait(Until.hasObject(By.pkg(pkg)), 3_000) } }
        waitFor("projeto de novo") { frontActivity() is ProjectActivity }
        val names = entries()
        assertFalse("$names", names.any { ".git" in it })
        assertTrue("$names", "P/main.ss" in names)
    }
}
