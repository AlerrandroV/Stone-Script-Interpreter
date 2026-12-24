package io.github.alerrandrov.mindstone

import android.os.SystemClock
import android.view.KeyEvent
import android.widget.EditText
import androidx.appcompat.app.AppCompatDelegate
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.uiautomator.By
import androidx.test.uiautomator.StaleObjectException
import androidx.test.uiautomator.Until
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import java.io.File

/** The project screen: tabs, running, errors and saving. */
@RunWith(AndroidJUnit4::class)
class ProjectTest : UiTest() {
    private fun saved(p: Project, name: String) = File(p.saves, "$name.txt")

    private fun open(p: Project, file: String) =
        launch(ProjectActivity::class.java, "project" to p.name, "file" to file)

    private fun selectTab(name: String) = find(By.text(name), "aba $name").click()

    /** Sets the visible editor's text and waits for the tab to show it is not saved. */
    private fun type(text: String, tab: String) {
        editor().text = text
        find(By.text("$tab •"), "$tab com mudança não salva")
    }

    private fun assertEditorHas(text: String) = waitFor("editor com $text") {
        try {
            device.findObject(By.clazz(EditText::class.java))?.text?.contains(text) == true
        } catch (e: StaleObjectException) {
            false  // drawn again meanwhile
        }
    }

    private fun openTwoTabs(p: Project, first: String, second: String) {
        open(p, first)
        find(By.text(first), "aba $first")
        // As `mindstone edit` in the terminal does.
        instrumentation.runOnMainSync { ProjectActivity.open(context, p.name, second) }
        find(By.text(second), "aba $second")
    }

    @Test
    fun runUsesTheMainFileWithAModuleOpen() {
        val p = project("P", "main.ss" to "storage.Set(\"quem\", \"principal\")\n>`1,1,oi\n", "util.lua" to "return {}\n")
        open(p, "util.lua")
        find(By.desc("Rodar"), "rodar").click()
        waitFor("o principal rodou") { saved(p, "main.ss").isFile }
        assertTrue(saved(p, "main.ss").readText().contains("principal"))
    }

    @Test
    fun runThisFileRunsTheOpenScript() {
        val p = project("P", "main.ss" to "storage.Set(\"x\", 1)\n", "outro.ss" to "storage.Set(\"x\", 2)\n>`1,1,oi\n")
        open(p, "outro.ss")
        find(By.text("outro.ss"), "aba outro.ss")
        menu("Rodar este arquivo")
        waitFor("o arquivo aberto rodou") { saved(p, "outro.ss").isFile }
        assertFalse(saved(p, "main.ss").exists())
    }

    @Test
    fun luaHasNoRunThisFile() {
        open(project("P", "util.lua" to "return {}\n"), "util.lua")
        find(By.text("util.lua"), "aba util.lua")
        openMenu()
        find(By.text("Salvar"), "menu aberto")
        assertFalse(device.hasObject(By.text("Rodar este arquivo")))
    }

    @Test
    fun errorInMainOpensItAtTheLine() {
        val p = project("P", "main.ss" to "var x = 1\n\n?a < b < c\n  x()\n", "util.lua" to "return {}\n")
        open(p, "util.lua")
        find(By.desc("Rodar"), "rodar").click()
        find(By.text("main.ss"), "aba do principal")
        find(By.textContains("Linha 3: comparisons cannot be chained"), "erro na barra de status")
        assertEditorHas("var x = 1")
        shot("20-erro-no-principal")
    }

    @Test
    fun firstRunAsksForTheMainFile() {
        val p = project("P", "um.ss" to "storage.Set(\"x\", 1)\n", "dois.ss" to "storage.Set(\"x\", 2)\n>`1,1,oi\n")
        p.file("main.ss").delete()
        p.file("project.cfg").delete()
        open(p, "um.ss")
        find(By.desc("Rodar"), "rodar").click()
        find(By.text("Qual é o arquivo principal?"), "pergunta do principal")
        shot("21-escolher-principal")
        find(By.text("dois.ss"), "dois.ss na lista").click()
        waitFor("o escolhido rodou") { saved(p, "dois.ss").isFile }
        assertEquals("dois.ss", p.main())
    }

    @Test
    fun tabsKeepUnsavedTextAndUndo() {
        val p = project("P", "main.ss" to "var a = 1\n", "b.ss" to "var b = 1\n")
        openTwoTabs(p, "main.ss", "b.ss")
        type("var b = 22\n", "b.ss")
        selectTab("main.ss")
        assertEditorHas("var a = 1")
        selectTab("b.ss •")
        assertEditorHas("var b = 22")
        assertEquals("switching tabs must not save", "var b = 1\n", p.read("b.ss"))
        shot("22-abas")
        find(By.desc("Desfazer"), "desfazer").click()
        assertEditorHas("var b = 1")
        menu("Salvar")
        find(By.text("b.ss"), "ponto some ao salvar")
        assertEquals("var b = 1\n", p.read("b.ss"))
    }

    @Test
    fun tabsComeBackAfterReopening() {
        val p = project("P", "b.ss" to "var b = 1\n", "c.lua" to "return 1\n")
        openTwoTabs(p, "main.ss", "c.lua")
        waitFor("saiu do projeto") {
            device.pressBack()  // the first one may only hide the keyboard
            device.wait(Until.gone(By.text("c.lua")), 2_000)
        }
        openProject(p)
        find(By.text("main.ss"), "aba main.ss de volta")
        find(By.text("c.lua"), "aba c.lua de volta")
        assertEditorHas("return 1")
        assertFalse(device.hasObject(By.text("b.ss")))
    }

    @Test
    fun rotationKeepsUnsavedText() {
        val p = project("P", "b.ss" to "")
        openTwoTabs(p, "main.ss", "b.ss")
        type("var b = 2\n", "b.ss")
        selectTab("main.ss")
        type("var a = 3\n", "main.ss")
        device.setOrientationLeft()
        waitFor("tela deitada") { device.displayWidth > device.displayHeight }
        assertEditorHas("var a = 3")
        shot("23-projeto-deitado")
        // With the keyboard open there is only room for the text; closing it brings the tabs back.
        if (!device.wait(Until.hasObject(By.textStartsWith("b.ss")), 1_000)) device.pressBack()
        find(By.textStartsWith("b.ss"), "aba b.ss").click()
        assertEditorHas("var b = 2")
    }

    @Test
    fun closedTabSavesItsText() {
        val p = project("P", "b.ss" to "")
        openTwoTabs(p, "main.ss", "b.ss")
        type("var b = 9\n", "b.ss")
        find(By.desc("Fechar b.ss"), "fechar b.ss").click()
        assertTrue(device.wait(Until.gone(By.textStartsWith("b.ss")), TIMEOUT))
        assertEquals("var b = 9\n", p.read("b.ss"))
    }

    @Test
    fun fileChangedOutsideReloads() {
        val p = project("P", "main.ss" to "var a = 1\n")
        openProject(p)
        assertEditorHas("var a = 1")
        menu("Terminal")
        find(By.text("Ferramentas"), "ferramentas")
        p.write("main.ss", "var mudou = 1\n")
        device.pressBack()
        assertComesBackTo("main.ss")
        assertEditorHas("var mudou = 1")
    }

    @Test
    fun deletedFileClosesItsTab() {
        val p = project("P", "b.ss" to "")
        openTwoTabs(p, "main.ss", "b.ss")
        menu("Terminal")
        find(By.text("Ferramentas"), "ferramentas")
        p.delete("b.ss")
        assertComesBackTo("main.ss")
        assertTrue(device.wait(Until.gone(By.text("b.ss")), TIMEOUT))
        assertFalse(p.file("b.ss").exists())
    }

    /** The first Back may only hide the keyboard. */
    private fun assertComesBackTo(tab: String) = waitFor("projeto de volta") {
        if (device.hasObject(By.text(tab))) {
            true
        } else {
            device.pressBack()
            device.wait(Until.hasObject(By.text(tab)), 2_000)
        }
    }

    @Test
    fun gameSavesInTheProjectFolder() {
        val p = project("Ação 2", "main.ss" to "storage.Set(\"x\", 1)\n>`1,1,oi\n")
        openProject(p)
        find(By.text("Ação 2"), "nome do projeto")
        find(By.desc("Rodar"), "rodar").click()
        waitFor("o jogo salvou") { File(context.filesDir, "saves/Ação 2/main.ss.txt").isFile }
    }

    @Test
    fun packageFilesAreReadOnly() {
        val p = project("P", "packages/caixa/main.ss" to "var x = 1\n")
        open(p, "packages/caixa/main.ss")
        find(By.textContains("só para leitura"), "aviso de só leitura")
        find(By.textContains("var x = 1"), "texto do pacote").click()
        SystemClock.sleep(300)
        device.pressKeyCode(KeyEvent.KEYCODE_A)
        device.pressKeyCode(KeyEvent.KEYCODE_TAB)
        SystemClock.sleep(300)
        assertTrue(device.hasObject(By.text("main.ss")))
        assertFalse(device.hasObject(By.text("main.ss •")))
    }

    /** Nothing can be written in the folder, as when the phone is full. */
    private fun whileFull(p: Project, work: () -> Unit) {
        assertTrue(p.dir.setWritable(false))
        try {
            work()
        } finally {
            p.dir.setWritable(true)
        }
    }

    @Test
    fun leavingWithTextThatCannotBeSavedAsksFirst() {
        val p = project("P", "main.ss" to "var a = 1\n")
        open(p, "main.ss")
        type("var a = 22\n", "main.ss")
        whileFull(p) {
            waitFor("pergunta antes de sair") {
                device.pressBack()  // the first one may only hide the keyboard
                device.wait(Until.hasObject(By.textContains("perder as mudanças")), 2_000)
            }
            shot("24-sair-sem-salvar")
            find(By.res("android:id/button2"), "Cancelar").click()
            assertEditorHas("var a = 22")
        }
        menu("Salvar")
        waitFor("salvou") { p.read("main.ss") == "var a = 22\n" }
    }

    @Test
    fun changingTheThemeKeepsTextThatCannotBeSaved() {
        val p = project("P", "main.ss" to "var a = 1\n", "b.ss" to "var b = 1\n")
        openTwoTabs(p, "main.ss", "b.ss")
        type("var b = 22\n", "b.ss")
        try {
            whileFull(p) {
                instrumentation.runOnMainSync { AppCompatDelegate.setDefaultNightMode(AppCompatDelegate.MODE_NIGHT_YES) }
                SystemClock.sleep(1500)
                find(By.text("b.ss •"), "aba ainda por salvar")
                assertEditorHas("var b = 22")
                assertEquals("var b = 1\n", p.read("b.ss"))
            }
        } finally {
            instrumentation.runOnMainSync { AppCompatDelegate.setDefaultNightMode(AppCompatDelegate.MODE_NIGHT_FOLLOW_SYSTEM) }
        }
        // There is room again: the next change of theme saves it.
        waitFor("salvou") { p.read("b.ss") == "var b = 22\n" }
    }
}
