package io.github.alerrandrov.mindstone

import android.view.KeyEvent
import android.widget.EditText
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.uiautomator.By
import androidx.test.uiautomator.Until
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File

/** The file tree beside the editor. */
@RunWith(AndroidJUnit4::class)
class DrawerTest : UiTest() {
    private fun openDrawer() {
        tap(By.desc("Arquivos"), "botão da gaveta")
        find(By.desc("Novo arquivo"), "gaveta aberta")
    }

    private fun file(rel: String) = find(By.desc("Arquivo $rel"), "arquivo $rel na gaveta")
    private fun folder(rel: String) = find(By.desc("Pasta $rel"), "pasta $rel na gaveta")
    private fun pick(label: String) = tap(By.text(label), "opção $label")

    private fun answerName(name: String) {
        fill(By.clazz(EditText::class.java).focused(true), "campo de nome", name)
        tap(By.res("android:id/button1"), "botão OK")
        assertTrue("$name não foi aceito", device.wait(Until.gone(By.res("android:id/button1")), TIMEOUT))
    }

    @Test
    fun createsAModuleInAFolderAndRunsIt() {
        val p = project("P", "main.ss" to "var passos = import sons/Passos\nstorage.Set(\"n\", passos.Dois())\n>`1,1,oi\n")
        openProject(p)
        openDrawer()
        tap(By.desc("Nova pasta"), "nova pasta")
        answerName("sons")
        steady { folder("sons").longClick() }
        pick("Novo arquivo aqui")
        pick("Script StoneScript (.ss)")
        answerName("Passos")
        find(By.text("Passos.ss"), "aba do módulo")
        assertTrue(p.file("sons/Passos.ss").isFile)
        write("func Dois()\n  return 2\n")
        tap(By.desc("Rodar"), "rodar")
        waitFor("o jogo usou o módulo") {
            File(p.saves, "main.ss.txt").let { it.isFile && it.readText().contains("2") }
        }
        device.pressBack()
        openDrawer()
        shot("40-gaveta")
    }

    @Test
    fun createsALuaModule() {
        val p = project("P")
        openProject(p)
        openDrawer()
        tap(By.desc("Novo arquivo"), "novo arquivo")
        pick("Módulo Lua (.lua)")
        answerName("mapa")
        find(By.text("mapa.lua"), "aba do módulo Lua")
        assertTrue(p.read("mapa.lua").contains("lua.Import(\"mapa\")"))
    }

    @Test
    fun renamingAnOpenDirtyFileKeepsItsText() {
        val p = project("P", "a.ss" to "var a = 1\n")
        launch(ProjectActivity::class.java, "project" to "P", "file" to "a.ss")
        write("var a = 77\n")
        find(By.text("a.ss •"), "mudança não salva")
        openDrawer()
        steady { file("a.ss").longClick() }
        pick("Renomear")
        answerName("b.ss")
        file("b.ss")
        assertEquals("var a = 77\n", p.read("b.ss"))
        device.pressBack()
        find(By.text("b.ss"), "aba com o nome novo")
        device.pressHome()  // leaving saves again: the old name must not come back
        assertTrue(device.wait(Until.gone(By.pkg(pkg)), TIMEOUT))
        assertFalse(p.file("a.ss").exists())
    }

    @Test
    fun movingAFolderUpdatesOpenTabs() {
        val p = project("P", "sons/x.ss" to "var x = 1\n", "arte/y.ss" to "")
        launch(ProjectActivity::class.java, "project" to "P", "file" to "sons/x.ss")
        find(By.text("x.ss"), "aba x.ss")
        openDrawer()
        steady { folder("sons").longClick() }
        pick("Mover para…")
        pick("arte")
        waitFor("a pasta mudou") { p.file("arte/sons/x.ss").isFile }
        device.pressBack()
        find(By.text("x.ss"), "aba continua aberta")
        write("var x = 2\n")
        find(By.text("x.ss •"), "mudança não salva")
        menu("Salvar")
        waitFor("salvou no lugar novo") { p.read("arte/sons/x.ss") == "var x = 2\n" }
        assertFalse(p.file("sons").exists())
    }

    @Test
    fun deletingAsksFirst() {
        val p = project("P", "a.ss" to "")
        launch(ProjectActivity::class.java, "project" to "P", "file" to "a.ss")
        openDrawer()
        steady { file("a.ss").longClick() }
        pick("Apagar")
        find(By.textContains("Apagar a.ss?"), "confirmação")
        tap(By.res("android:id/button2"), "Cancelar")
        assertTrue(p.file("a.ss").isFile)
        steady { file("a.ss").longClick() }
        pick("Apagar")
        find(By.textContains("Apagar a.ss?"), "confirmação")
        tap(By.res("android:id/button1"), "Apagar")
        // The question hides the drawer, so a missing row alone does not mean deleted.
        waitFor("arquivo apagado") { !p.file("a.ss").exists() }
        assertTrue(device.wait(Until.gone(By.res("android:id/button1")), TIMEOUT))
        assertTrue(device.wait(Until.gone(By.desc("Arquivo a.ss")), TIMEOUT))
        assertTrue("the tab must close", device.wait(Until.gone(By.text("a.ss")), TIMEOUT))
    }

    @Test
    fun mainShowsTheMarkAndCanChange() {
        val p = project("P", "outro.ss" to "")
        openProject(p)
        openDrawer()
        find(By.desc("Arquivo principal main.ss"), "marca do principal")
        steady { file("outro.ss").longClick() }
        pick("Usar como principal")
        find(By.desc("Arquivo principal outro.ss"), "marca no novo principal")
        assertEquals("outro.ss", p.main())
    }

    @Test
    fun packagesOfferNoChanges() {
        openProject(project("P", "packages/caixa/main.ss" to "var x = 1\n"))
        openDrawer()
        steady { folder("packages").click() }
        steady { folder("packages/caixa").click() }
        steady { file("packages/caixa/main.ss").longClick() }
        find(By.text("Salvar cópia em…"), "opções do arquivo do pacote")
        for (label in listOf("Renomear", "Mover para…", "Duplicar", "Apagar", "Usar como principal")) {
            assertFalse(label, device.hasObject(By.text(label)))
        }
    }

    @Test
    fun installedPackageAppearsAfterTheTerminal() {
        val p = project("P")
        openProject(p)
        openDrawer()
        assertFalse(device.hasObject(By.desc("Pasta packages")))
        device.pressBack()
        menu("Terminal")
        find(By.text("Ferramentas"), "ferramentas")
        p.file("packages/caixa").mkdirs()
        waitFor("projeto de volta") {
            device.hasObject(By.desc("Arquivos")) || run {
                device.pressBack()
                device.wait(Until.hasObject(By.desc("Arquivos")), 2_000)
            }
        }
        openDrawer()
        folder("packages")
    }

    @Test
    fun backClosesTheDrawerFirst() {
        openProject(project("P"))
        openDrawer()
        device.pressBack()
        assertTrue(device.wait(Until.gone(By.desc("Novo arquivo")), TIMEOUT))
        find(By.desc("Rodar"), "ainda no projeto")
    }

    @Test
    fun binaryFileOffersSharing() {
        val p = project("P")
        p.file("imagem.png").writeBytes(ByteArray(100))
        openProject(p)
        openDrawer()
        steady { file("imagem.png").click() }
        find(By.textContains("não é um texto"), "aviso")
        pick("Compartilhar")
        // The chooser belongs to the system.
        assertTrue(device.wait(Until.gone(By.textContains("não é um texto")), TIMEOUT))
        waitFor("tela de compartilhar") { device.currentPackageName != pkg }
        device.pressKeyCode(KeyEvent.KEYCODE_BACK)
    }
}
